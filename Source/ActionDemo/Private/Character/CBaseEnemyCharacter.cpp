// make by linshao



#include "Character/CBaseEnemyCharacter.h"

#include "AbilitySystem/CAbilitySystemComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/CBaseAttributeSet.h"
#include "AIController.h"
#include "BrainComponent.h"
#include "Components/CCombatComponent.h"
#include "Components/CThreatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "Enemy/CBaseEnemyController.h"
#include "GameplayTags/Tags.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "UI/CEnemyHealthBarWidget.h"
#include "Utils/UCustomDefinition.h"


// Sets default values
ACBaseEnemyCharacter::ACBaseEnemyCharacter()
{
	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.

	bReplicates = true;

	Tags.Add(EnemyTag);

	// 血条距离淡出与遮挡判定需要 Tick 驱动（遮挡射线有 0.15s 节流，开销可忽略）
	PrimaryActorTick.bCanEverTick = true;

	// 击飞表现路由：敌人类型用 Enemy cue（每角色类型一张 cue 资产）
	KnockupCueTag = CTags::GameplayCue::Combat::KnockupEnemy;

	// 受击表现路由：敌人类型用 Enemy cue（敌人不再误播玩家受击蒙太奇）
	HitReactCueTag = CTags::GameplayCue::Combat::HitReactEnemy;

	// 破韧倒地表路由：敌人类型用 Enemy cue（每角色类型一张 cue 资产）
	KnockdownCueTag = CTags::GameplayCue::Combat::KnockdownEnemy;

	// 死亡表现路由：敌人类型用 Enemy cue（不再误播玩家死亡蒙太奇；无蒙太奇时由 CGC_Death 直接进布娃娃）
	DeathCueTag = CTags::GameplayCue::Combat::DeadEnemy;

	// 旋转朝向配置：不跟随控制器旋转，跟随移动方向旋转
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	if (GetCharacterMovement())
	{
		GetCharacterMovement()->bOrientRotationToMovement = true;
		GetCharacterMovement()->RotationRate = FRotator(0.f, 600.f, 0.f);
	}

	AbilitySystemComponent = CreateDefaultSubobject<UCAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	// Full：AI 敌人不属于任何客户端（无 Owner 连接），Minimal/Mixed 只会把 GE/属性同步给 owning client，
	// 远端客户端将拿不到敌人血量与 Dead 标签（HUD 血条、锁定死亡判定失效）；Full 对全端复制完整信息
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Full);

	AttributeSet = CreateDefaultSubobject<UCBaseAttributeSet>("AttributeSet");//这里后面换成敌人的attributeset

	CombatComp = CreateDefaultSubobject<UCCombatComponent>(TEXT("CombatComponent"));

	// 威胁组件（伤害仇恨，指数衰减）：全敌人默认创建恒记录，是否参与目标选择由组件开关决定
	// （CBossEnemy ctor 开 bThreatTargetingEnabled；普通敌人仅记录不消费，零成本）
	ThreatComp = CreateDefaultSubobject<UCThreatComponent>(TEXT("ThreatComponent"));

	// 头顶血条组件（屏幕空间跟随头顶；血条绑定逻辑见 UCEnemyHealthBarWidget，由 BeginPlay 推送初始化）
	HealthBarWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthBarWidget"));
	HealthBarWidget->SetupAttachment(GetCapsuleComponent());
	HealthBarWidget->SetRelativeLocation(FVector(0.0f, 0.0f, 130.0f));
	HealthBarWidget->SetWidgetSpace(EWidgetSpace::Screen);
	HealthBarWidget->SetDrawSize(FVector2D(120.0f, 12.0f));

	// 敌人胶囊与网格体忽略相机探针通道，防止近身打大型 Boss 时弹簧臂被敌人身体挤进脚底
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}
	if (USkeletalMeshComponent* MeshComp = GetMesh())
	{
		MeshComp->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}
}

UAbilitySystemComponent* ACBaseEnemyCharacter::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void ACBaseEnemyCharacter::SetAwaitBattle(const bool bNewAwaitBattle)
{
	if (!HasAuthority() || bAwaitBattle == bNewAwaitBattle)
	{
		return;
	}

	bAwaitBattle = bNewAwaitBattle;

	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		if (bAwaitBattle)
		{
			ASC->AddLooseGameplayTag(CTags::Status::AwaitBattle, 1, EGameplayTagReplicationState::TagAndCountToAll);
		}
		else
		{
			ASC->RemoveLooseGameplayTag(CTags::Status::AwaitBattle, 1, EGameplayTagReplicationState::TagAndCountToAll);
		}
	}

	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
		if (UBrainComponent* Brain = AI->GetBrainComponent())
		{
			if (bAwaitBattle)
			{
				Brain->StopLogic(TEXT("AwaitBattle"));
			}
			else if (GetAlive())
			{
				Brain->StartLogic();
			}
		}
	}

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		if (bAwaitBattle)
		{
			PreAwaitMovementMode = Movement->MovementMode;
			Movement->StopMovementImmediately();
			Movement->SetMovementMode(MOVE_None);
		}
		else if (GetAlive())
		{
			const EMovementMode RestoreMode = PreAwaitMovementMode == MOVE_None ? MOVE_Walking : PreAwaitMovementMode.GetValue();
			Movement->SetMovementMode(RestoreMode);
		}
	}
}

void ACBaseEnemyCharacter::SetBrainPaused(const bool bNewPaused)
{
	if (!HasAuthority() || bBrainPaused == bNewPaused)
	{
		return;
	}

	bBrainPaused = bNewPaused;
	UE_LOG(LogTemp, Warning, TEXT("[POISE-DBG] [%s] SetBrainPaused(%d)"), *GetName(), bNewPaused);

	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
		if (UBrainComponent* Brain = AI->GetBrainComponent())
		{
			if (bBrainPaused)
			{
				Brain->StopLogic(TEXT("Knockdown"));
			}
			// 恢复守卫：存活且不处于待战才重启（待战冻结优先级更高，死亡边沿不复活 Brain）
			else if (GetAlive() && !bAwaitBattle)
			{
				Brain->StartLogic();
			}
		}
	}

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		if (bBrainPaused)
		{
			PreBrainPauseMovementMode = Movement->MovementMode;
			Movement->StopMovementImmediately();
			Movement->SetMovementMode(MOVE_None);
		}
		// 恢复守卫：待战冻结中不动 MovementMode（待战解锁时统一恢复），避免两个冻结源互相踩
		else if (GetAlive() && !bAwaitBattle)
		{
			const EMovementMode RestoreMode = PreBrainPauseMovementMode == MOVE_None ? MOVE_Walking : PreBrainPauseMovementMode.GetValue();
			Movement->SetMovementMode(RestoreMode);
		}
	}
}

UAttributeSet* ACBaseEnemyCharacter::GetAttributeSet() const
{
	return AttributeSet;
}

void ACBaseEnemyCharacter::OnDied()
{
	Super::OnDied();

	// 尸体定时销毁（服务端权威，Destroy 复制到各端），防止布娃娃尸体无限堆积
	if (HasAuthority() && CorpseLifeSpan > 0.0f)
	{
		SetLifeSpan(CorpseLifeSpan);
	}
}

void ACBaseEnemyCharacter::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	
}


void ACBaseEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();

	// 兜底覆盖蓝图资产里对胶囊/网格体/武器挂载件的碰撞预设，确保所有敌人组件均不阻挡弹簧臂相机探针
	TInlineComponentArray<UPrimitiveComponent*> PrimitiveComponents;
	GetComponents<UPrimitiveComponent>(PrimitiveComponents);
	for (UPrimitiveComponent* PrimComp : PrimitiveComponents)
	{
		if (PrimComp)
		{
			PrimComp->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		}
	}

	if (IsValid(AbilitySystemComponent))
	{
		// 1. 绑定 ActorInfo（AI 敌人 OwnerActor 和 AvatarActor 均为 this）
		AbilitySystemComponent->InitAbilityActorInfo(this, this);

		// 监听生命值变化以维护存活标记
		BindHealthChangeListener();

		// 2. 广播初始化委托供 UI / 蓝图绑定
		OnASCInitialized.Broadcast(AbilitySystemComponent, AttributeSet);

		// 3. 仅在服务端初始化属性与初始技能
		if (HasAuthority())
		{
			InitializeAttributes();
			GiveStartupAbilities();
		}
	}

	// 头顶血条：UMG 无 WidgetComponent→Owner 反查 API，由宿主缓存引用并推送初始化；
	// 初始血量为 0/未同步时显示靠属性委托刷新自愈（服务端 InitializeAttributes / 客户端 OnRep 均会触发）。
	// Boss 默认关闭头顶组件：血条走 HUD 底部的 UCBossHealthBarWidget（此刻尚未 InitFromEnemy，
	// 组件 SetVisibility 销毁 Slate 包装无委托可丢）
	if (HealthBarWidget)
	{
		if (!bShowOverheadHealthBar)
		{
			HealthBarWidget->SetVisibility(false);
		}
		else
		{
			CachedHealthBarWidget = Cast<UCEnemyHealthBarWidget>(HealthBarWidget->GetWidget());
			if (CachedHealthBarWidget)
			{
				CachedHealthBarWidget->InitFromEnemy(this);
			}
		}
	}
}


void ACBaseEnemyCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdateHealthBarVisibility(DeltaTime);
}

void ACBaseEnemyCharacter::UpdateHealthBarVisibility(const float DeltaTime)
{
	// 头顶血条整体关闭（Boss）：跳过距离淡出与遮挡射线，不做任何无谓开销
	if (!bShowOverheadHealthBar || !HealthBarWidget)
	{
		return;
	}

	// 本端本地视角：联机各端的组件副本各自按自己的相机计算，互不影响
	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const float Distance = FVector::Dist(ViewLocation, HealthBarWidget->GetComponentLocation());

	// 距离淡出：进入 VisibleDistance 前最后 FadeDistance 段透明度线性降到 0。
	// 隐藏一律用 SetRenderOpacity（连续值，无状态翻转）——屏幕空间控件组件每帧按组件可见性
	// 增删屏幕层条目，组件 SetVisibility(false) 会销毁 Slate 包装并触发控件 NativeDestruct，
	// 血条的 ASC 属性委托随之丢失且不会自动重绑（表现为血条冻结、死亡不归零）
	float TargetOpacity = 1.0f;
	if (HealthBarVisibleDistance > 0.0f)
	{
		TargetOpacity = FMath::Clamp(
			(HealthBarVisibleDistance - Distance) / FMath::Max(HealthBarFadeDistance, 1.0f), 0.0f, 1.0f);
	}

	// 遮挡判定（0.15s 节流）：相机 → 血条位置的可见性射线；忽略自身：血条在自己头顶，不忽略必命中自己的胶囊/网格
	OcclusionTraceElapsed += DeltaTime;
	if (OcclusionTraceElapsed >= 0.15f)
	{
		OcclusionTraceElapsed = 0.0f;

		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemyHealthBarOcclusion), /*bTraceComplex*/ false, /*InIgnoreActor*/ this);
		const bool bBlocked = World->LineTraceSingleByChannel(Hit, ViewLocation, HealthBarWidget->GetComponentLocation(), ECC_Visibility, Params);
		bBarOccluded = bBlocked;
	}

	if (bBarOccluded)
	{
		TargetOpacity = 0.0f;
	}

	// SetRenderOpacity 只失效绘制不失效布局，连续更新无重排版开销
	if (CachedHealthBarWidget)
	{
		CachedHealthBarWidget->SetRenderOpacity(TargetOpacity);
	}
}


void ACBaseEnemyCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
}


