// Fill out your copyright notice in the Description page of Project Settings.


#include "ActionDemo/Public/Character/CBaseCharacter.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/CBaseAttributeSet.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "GameplayAbilitySpec.h"
#include "MaterialStatsCommon.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"


/*// Sets default values
ACBaseCharacter::ACBaseCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	
	
}*/

ACBaseCharacter::ACBaseCharacter(const FObjectInitializer& ObjectInitializer): Super(ObjectInitializer)
{

	PrimaryActorTick.bCanEverTick = false;

	//更新和刷新骨骼变化
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	// 锁定标记：Screen 空间挂在头顶，默认隐藏，由锁定者本地控制显隐
	//（放基类：敌人与 PvP 玩家目标都能显示；标记的显示内容（WidgetClass）与显隐路径均由各角色蓝图配置）
	LockOnWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("LockOnWidget"));
	LockOnWidget->SetupAttachment(GetCapsuleComponent());
	LockOnWidget->SetRelativeLocation(FVector(0.0f, 0.0f, 110.0f));
	LockOnWidget->SetWidgetSpace(EWidgetSpace::Screen);
	LockOnWidget->SetDrawAtDesiredSize(true);
	LockOnWidget->SetVisibility(false);
}


void ACBaseCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// 捕获 Mesh 的 authored 相对姿态：复活恢复（RecoverFromRagdoll）统一还原到这个标准姿态。
	// 不能放构造函数——那时 BP 授权的网格体偏移/旋转还未应用，会捕获到零变换（恢复后角色错位/躺平）
	if (USkeletalMeshComponent* MeshComp = GetMesh())
	{
		MeshCanonicalRelativeTransform = MeshComp->GetRelativeTransform();
		UE_LOG(LogTemp, Display, TEXT("[REV-DBG][%s] canonical mesh transform captured: %s"),
			GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"),
			*MeshCanonicalRelativeTransform.ToString());
	}
}


void ACBaseCharacter::BeginPlay()
{
	Super::BeginPlay();


}

void ACBaseCharacter::SetLockOnWidgetVisible(bool bVisible)
{
	if (IsValid(LockOnWidget))
	{
		LockOnWidget->SetVisibility(bVisible);
	}
}

bool ACBaseCharacter::IsLockOnWidgetVisible() const
{
	return LockOnWidget && LockOnWidget->IsVisible();
}

void ACBaseCharacter::GiveStartupAbilities()
{
	if (!IsValid(GetAbilitySystemComponent())) return;

	for (const auto& Ability : StartupAbilities)
	{
		if (Ability)
		{
			// 联机重生场景：玩家 ASC 挂在 PlayerState 上跨 pawn 存活，
			// 二次 Possess（重生）时跳过已授予的技能，防止重复授予
			if (GetAbilitySystemComponent()->FindAbilitySpecFromClass(Ability))
			{
				continue;
			}

			FGameplayAbilitySpec AbilitySpec = FGameplayAbilitySpec(Ability);
			GetAbilitySystemComponent()->GiveAbility(AbilitySpec);
			// UE_LOG(LogTemp, Display, TEXT("[%s] Granted Startup Ability: %s"), *GetName(), *Ability->GetName());
		}
	}
	// UE_LOG(LogTemp, Display, TEXT("[%s] GiveStartupAbilities completed (Total: %d)"), *GetName(), StartupAbilities.Num());
}

void ACBaseCharacter::InitializeAttributes() const
{
	if (!IsValid(GetAbilitySystemComponent())) return;
	
	if (!IsValid(InitializeAttributesEffect))
	{
		// UE_LOG(LogTemp, Warning, TEXT("[%s] InitializeAttributesEffect 未配置，跳过属性初始化！"), *GetName());
		return;
	}
	
	FGameplayEffectContextHandle ContextHandle = GetAbilitySystemComponent()->MakeEffectContext();
	FGameplayEffectSpecHandle SpecHandle = GetAbilitySystemComponent()->MakeOutgoingSpec(InitializeAttributesEffect,1.0f,ContextHandle);
	GetAbilitySystemComponent()->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

void ACBaseCharacter::BindHealthChangeListener()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	UCBaseAttributeSet* BaseAS = Cast<UCBaseAttributeSet>(GetAttributeSet());
	if (!ASC || !BaseAS) return;

	// 先移除旧监听再重新绑定，防止重复 Possess / OnRep 时叠加注册
	FOnGameplayAttributeValueChange& HealthDelegate = ASC->GetGameplayAttributeValueChangeDelegate(BaseAS->GetHealthAttribute());
	HealthDelegate.RemoveAll(this);
	HealthDelegate.AddUObject(this, &ACBaseCharacter::OnHealthChanged);
}

void ACBaseCharacter::ApplyInitializeAttributesEffect()
{
	if (!HasAuthority() || !InitializeAttributesEffect || !GetAbilitySystemComponent())
	{
		return;
	}

	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	const UCBaseAttributeSet* BaseASBefore = Cast<UCBaseAttributeSet>(GetAttributeSet());
	const float HealthBefore = BaseASBefore ? BaseASBefore->GetHealth() : -1.0f;
	ASC->ApplyGameplayEffectToSelf(InitializeAttributesEffect.GetDefaultObject(), 1.0f, ASC->MakeEffectContext());
	const UCBaseAttributeSet* BaseASAfter = Cast<UCBaseAttributeSet>(GetAttributeSet());
	UE_LOG(LogTemp, Display, TEXT("[REV-DBG][Server] applied InitAttributes GE, char=%s HP %.1f -> %.1f"),
		*GetNameSafe(this), HealthBefore, BaseASAfter ? BaseASAfter->GetHealth() : -1.0f);
}

void ACBaseCharacter::OnHealthChanged(const FOnAttributeChangeData& AttributeChangeData)
{
	// 死亡技能(GA_Dead)的激活由 UCBaseAttributeSet::PostGameplayEffectExecute 在服务端统一派发，
	// 这里只负责在各端维护本地存活标记，供表现层(GetAlive/OnRep_Alive)使用
	if (AttributeChangeData.NewValue <= 0.0f)
	{
		// 仅在存活→死亡的边沿触发一次
		if (bAlive)
		{
			UE_LOG(LogTemp, Display, TEXT("[REV-DBG][%s] HP->0 death edge, char=%s"),
				GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"),
				*GetNameSafe(this));
			SetAlive(false);
			// 死亡即解除击飞状态：浮空中被打死时状态可能永远等不到落地，
			// 残留的 true 会让复活后的受击蒙太奇被误静默
			SetBeingLaunched(false);
			OnDied();
		}
	}
	else if (AttributeChangeData.OldValue <= 0.0f)
	{
		UE_LOG(LogTemp, Display, TEXT("[REV-DBG][%s] HP refill revive edge, char=%s"),
			GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"),
			*GetNameSafe(this));
		SetAlive(true);
		SetBeingLaunched(false);
	}
}


void ACBaseCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}


void ACBaseCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
}

void ACBaseCharacter::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ACBaseCharacter, bAlive);
	DOREPLIFETIME(ACBaseCharacter, bIsBeingLaunched);
}

UAbilitySystemComponent* ACBaseCharacter::GetAbilitySystemComponent() const
{
	return nullptr;
}

void ACBaseCharacter::EnableRagdollPhysics()
{
	// 迟到守卫：死亡表现（CGC_Death）在蒙太奇结束前 0.4s 定时进布娃娃。若角色在此之前已被
	// 复活（区域重置的检查点复活早于该定时器），不能再关胶囊碰撞/进布娃娃——否则复活后
	// 无法操作且一跳就穿模坠落。Mesh 恢复姿态改用构造时捕获的标准姿态（MeshCanonicalRelativeTransform），
	// 不再在死亡时保存：重复死亡/复活早于布娃娃定时器等竞态会把旧值或世界坐标带进恢复
	if (bAlive)
	{
		UE_LOG(LogTemp, Display, TEXT("[REV-DBG][%s] late ragdoll timer SKIPPED (alive), char=%s"),
			GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"),
			*GetNameSafe(this));
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("[REV-DBG][%s] EnableRagdollPhysics, char=%s"),
		GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"),
		*GetNameSafe(this));

	// 关闭胶囊体碰撞
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Capsule->SetCollisionResponseToAllChannels(ECR_Ignore);
	}

	// 开启 Mesh 的 Ragdoll 物理模拟
	if (USkeletalMeshComponent* MeshComp = GetMesh())
	{
		MeshComp->SetCollisionProfileName(TEXT("Ragdoll"));
		MeshComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		MeshComp->SetSimulatePhysics(true);
		MeshComp->WakeAllRigidBodies();
		MeshComp->bBlendPhysics = true;
	}
}

void ACBaseCharacter::RecoverFromRagdoll()
{
	UE_LOG(LogTemp, Display, TEXT("[REV-DBG][%s] RecoverFromRagdoll, char=%s"),
		GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"),
		*GetNameSafe(this));

	// 胶囊体恢复默认 Pawn Profile（还原死亡时被改成 Ignore 的所有通道）
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionProfileName(TEXT("Pawn"));
		Capsule->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}

	if (USkeletalMeshComponent* MeshComp = GetMesh())
	{
		// 关物理后 Mesh 会僵在物理姿态，重新挂回胶囊体并还原标准姿态
		//（不用死亡时保存的变换：重复死亡/竞态下该值可能是旧值或世界坐标，会把 Mesh 顶到半空）
		MeshComp->SetSimulatePhysics(false);
		MeshComp->bBlendPhysics = false;
		MeshComp->SetCollisionProfileName(TEXT("CharacterMesh"));
		MeshComp->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		MeshComp->SetRelativeTransform(MeshCanonicalRelativeTransform);
		MeshComp->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	}

	// 恢复移动（死亡时被 DisableMovement 锁成 MOVE_None）
	if (UCharacterMovementComponent* CMC = GetCharacterMovement())
	{
		CMC->SetMovementMode(MOVE_Walking);
		CMC->Velocity = FVector::ZeroVector;
	}
}



void ACBaseCharacter::SetBeingLaunched(bool bNewLaunched)
{
	if (bIsBeingLaunched == bNewLaunched)
	{
		return;
	}

	bIsBeingLaunched = bNewLaunched;
	OnLaunchStateChanged.Broadcast(bNewLaunched);
}

void ACBaseCharacter::BeginLaunchState()
{
	// 击飞置位只在服务端发生（ApplyDamageEffect 伤害结算路径）；死亡目标忽略，
	// 表现层由死亡 GameplayCue/布娃娃接管
	if (!bAlive)
	{
		return;
	}

	SetBeingLaunched(true);
}

void ACBaseCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);

	if (!bIsBeingLaunched)
	{
		return;
	}

	// 落地削减残余水平速度，避免击飞落地后长距离滑步；状态解除后受击蒙太奇恢复
	if (UCharacterMovementComponent* CMC = GetCharacterMovement())
	{
		CMC->Velocity.X *= 0.25f;
		CMC->Velocity.Y *= 0.25f;
	}
	SetBeingLaunched(false);
}

void ACBaseCharacter::OnRep_IsBeingLaunched()
{
	// 值已由复制写入（模拟代理端不会本地跑 Landed），这里只补广播
	OnLaunchStateChanged.Broadcast(bIsBeingLaunched);
}

void ACBaseCharacter::OnRep_Alive()
{
	// 死亡表现（蒙太奇/布娃娃/胶囊碰撞关闭/MOVE_None）由各端本地执行，不经复制——
	// 因此复活也必须各端本地恢复。bAlive 的 false→true 复制翻转即复活信号：
	// 初始复制的 true 与类默认值相同不会触发 OnRep，只有死亡→复活边沿进入
	if (bAlive)
	{
		const UCBaseAttributeSet* BaseAS = Cast<UCBaseAttributeSet>(GetAttributeSet());
		UE_LOG(LogTemp, Display, TEXT("[REV-DBG][%s] OnRep_Alive true -> RecoverFromRagdoll, char=%s HP=%.1f"),
			GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"),
			*GetNameSafe(this),
			BaseAS ? BaseAS->GetHealth() : -1.0f);
		RecoverFromRagdoll();
	}
}

