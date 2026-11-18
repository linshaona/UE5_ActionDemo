// Fill out your copyright notice in the Description page of Project Settings.


#include "ActionDemo/Public/Character/CBaseCharacter.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/CBaseAttributeSet.h"
#include "AbilitySystem/GameplayEffect/CKnockdownState.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "GameplayAbilitySpec.h"
#include "GameplayTags/Tags.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Components/CCharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"


/*// Sets default values
ACBaseCharacter::ACBaseCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	
	
}*/

ACBaseCharacter::ACBaseCharacter(const FObjectInitializer& ObjectInitializer): Super(ObjectInitializer)
{

	PrimaryActorTick.bCanEverTick = false;

	// 击飞表现 cue 兜底标签（父标签本身无 cue 资产；玩家/敌人子类构造函数覆写为各自子标签）
	KnockupCueTag = CTags::GameplayCue::Combat::Knockup;

	// 受击表现 cue 兜底标签（未配置角色回退父标签；玩家/敌人子类构造函数覆写为各自子标签）
	HitReactCueTag = CTags::GameplayCue::Combat::HitReact;

	// 死亡表现 cue 兜底标签（玩家用父标签 GC_Death；敌人子类构造函数覆写为各自子标签）
	DeathCueTag = CTags::GameplayCue::Combat::Dead;

	// 破韧倒地表现 cue 兜底标签（父标签本身无 cue 资产；玩家/敌人子类构造函数覆写为各自子标签）
	KnockdownCueTag = CTags::GameplayCue::Combat::Knockdown;

	// 击飞技能锁 GE 默认载体：C++ 类自配置（Infinite 时长 + 授予 Knockdown tag），各角色 BP 零配置，
	// 特殊角色可在 BP 的 Combat|Launch 分类下覆盖
	KnockdownStateEffect = UCKnockdownState::StaticClass();

	//更新和刷新骨骼变化
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	// 锁定标记：Screen 空间，默认隐藏，由锁定者本地控制显隐
	//（放基类：敌人与 PvP 玩家目标都能显示；标记的显示内容（WidgetClass）、位置偏移与显隐路径均由各角色蓝图配置——
	// 位置不写死：各角色胶囊尺寸差异大，统一默认值会在改胶囊后错位，蓝图里手动调 Relative Location）
	LockOnWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("LockOnWidget"));
	LockOnWidget->SetupAttachment(GetCapsuleComponent());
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
		// UE_LOG(LogTemp, Display, TEXT("[REV-DBG][%s] canonical mesh transform captured: %s"),
		// 	GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"),
		// 	*MeshCanonicalRelativeTransform.ToString());

		// 锁定标记锚点：挂到网格体 LockOnAnchorName 目标（骨骼或插槽，先按插槽解析、无则按骨骼，
		// DoesSocketExist 两者都认）——随身体姿势走（冲刺前倾/俯冲团身/倒地）。目标名/留空或骨架上
		// 不存在时保持胶囊锚点兜底并留日志。SnapToTarget 钉在目标原点（蓝图偏移不生效，位置即锚点）
		if (LockOnWidget && LockOnAnchorName != NAME_None && MeshComp->DoesSocketExist(LockOnAnchorName))
		{
			LockOnWidget->AttachToComponent(MeshComp, FAttachmentTransformRules::SnapToTargetNotIncludingScale, LockOnAnchorName);
		}
		else if (LockOnWidget)
		{
			UE_LOG(LogTemp, Warning, TEXT("[%s] LockOnWidget: 骨架缺少 '%s' 骨骼/插槽，保持胶囊锚点"),
				*GetName(), *LockOnAnchorName.ToString());
		}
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
			// [POISE-DBG] 授予链路追踪：确认 GA_PoiseBreak 是否真的被授予
			UE_LOG(LogTemp, Warning, TEXT("[POISE-DBG] [%s] Granted Startup Ability: %s"),
				*GetName(), *Ability->GetName());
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
	// const UCBaseAttributeSet* BaseASBefore = Cast<UCBaseAttributeSet>(GetAttributeSet());
	// const float HealthBefore = BaseASBefore ? BaseASBefore->GetHealth() : -1.0f;
	ASC->ApplyGameplayEffectToSelf(InitializeAttributesEffect.GetDefaultObject(), 1.0f, ASC->MakeEffectContext());
	// const UCBaseAttributeSet* BaseASAfter = Cast<UCBaseAttributeSet>(GetAttributeSet());
	// UE_LOG(LogTemp, Display, TEXT("[REV-DBG][Server] applied InitAttributes GE, char=%s HP %.1f -> %.1f"),
	// 	*GetNameSafe(this), HealthBefore, BaseASAfter ? BaseASAfter->GetHealth() : -1.0f);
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
			// UE_LOG(LogTemp, Display, TEXT("[REV-DBG][%s] HP->0 death edge, char=%s"),
			// 	GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"),
			// 	*GetNameSafe(this));
			SetAlive(false);
			// 死亡即解除击飞状态：浮空中被打死时状态可能永远等不到落地，
			// 残留的 true 会让复活后的受击蒙太奇被误静默
			SetBeingLaunched(false);
			// 死亡顺带清击飞表现缓存与技能锁（无限时长 GE 不会定时到期，这是兜底之一）
			ActiveKnockupMontage = nullptr;
			ActiveKnockupGetupMontage = nullptr;
			ClearKnockdownState();
			// 死亡顺带清破韧倒地表现：起身定时器作废（死亡表现接管）、移动锁恢复、轮廓兜底清除
			GetWorldTimerManager().ClearTimer(KnockdownGetupTimerHandle);
			ActiveKnockdownMontage = nullptr;
			ClearKnockdownOverlay();
			EndKnockdownMovementLock();
			OnDied();
		}
	}
	else if (AttributeChangeData.OldValue <= 0.0f)
	{
		// UE_LOG(LogTemp, Display, TEXT("[REV-DBG][%s] HP refill revive edge, char=%s"),
		// 	GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"),
		// 	*GetNameSafe(this));
		SetAlive(true);
		SetBeingLaunched(false);
		// 复活顺带清可能残留的击飞技能锁与破韧倒地表现（幂等：正常死亡边沿已清过）
		ClearKnockdownState();
		GetWorldTimerManager().ClearTimer(KnockdownGetupTimerHandle);
		ActiveKnockdownMontage = nullptr;
		ClearKnockdownOverlay();
		EndKnockdownMovementLock();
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
		// UE_LOG(LogTemp, Display, TEXT("[REV-DBG][%s] late ragdoll timer SKIPPED (alive), char=%s"),
		// 	GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"),
		// 	*GetNameSafe(this));
		return;
	}

	// UE_LOG(LogTemp, Display, TEXT("[REV-DBG][%s] EnableRagdollPhysics, char=%s"),
	// 	GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"),
	// 	*GetNameSafe(this));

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
	// UE_LOG(LogTemp, Display, TEXT("[REV-DBG][%s] RecoverFromRagdoll, char=%s"),
	// 	GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"),
	// 	*GetNameSafe(this));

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
		// 空中死亡时 CMC 进 MOVE_None、Landed 不再触发：复活兜底恢复空中刹车与 AirControl，
		// 否则击飞残留的 0 刹车/0 空控会让复活后的普通跳跃丢失滞空阻尼与操控
		CMC->BrakingDecelerationFalling = PreLaunchBrakingDeceleration;
		CMC->AirControl = PreLaunchAirControl;
	}

	// 空中死亡会让击飞状态卡在 true（无 Landed、模拟端也无 OnRep false 沿），此处置位；
	// 正常复活时本就不在击飞态，这是无操作。SetBeingLaunched(false) 内的 FinishKnockupMontage
	// 有 Montage_IsActive 守卫，复活时蒙太奇早已结束，只走告警日志
	if (bIsBeingLaunched)
	{
		SetBeingLaunched(false);
	}
}



namespace
{
	// [Knockup][Tick] 击飞全过程采样（纯诊断，不改行为）：每 0.05s 记录 位置/速度/PendingLaunch/
	// 动画冻结率/当前蒙太奇与位置，链式单次定时器自续，最长 4s 自动停止
	// void KnockupTickLogStep(TWeakObjectPtr<ACBaseCharacter> InSelf, double InStartReal);
	// void KnockupTickLogStep(TWeakObjectPtr<ACBaseCharacter> InSelf, double InStartReal)
	// {
	// 	ACBaseCharacter* Char = InSelf.Get();
	// 	if (!Char || (FPlatformTime::Seconds() - InStartReal) > 4.0)
	// 	{
	// 		return;
	// 	}
	//
	// 	float AnimRate = -1.f;
	// 	float MontPos = -1.f;
	// 	FString MontName(TEXT("None"));
	// 	if (const USkeletalMeshComponent* Mesh = Char->GetMesh())
	// 	{
	// 		AnimRate = Mesh->GlobalAnimRateScale;
	// 		if (const UAnimInstance* Anim = Mesh->GetAnimInstance())
	// 		{
	// 			if (UAnimMontage* CurMontage = Anim->GetCurrentActiveMontage())
	// 			{
	// 				MontName = CurMontage->GetName();
	// 				MontPos = Anim->Montage_GetPosition(CurMontage);
	// 			}
	// 		}
	// 	}
	//
	// 	const FVector Pos = Char->GetActorLocation();
	// 	const UCharacterMovementComponent* CMC = Char->GetCharacterMovement();
	// 	const FVector Vel = CMC ? CMC->Velocity : FVector::ZeroVector;
	// 	const FVector Pending = CMC ? CMC->PendingLaunchVelocity : FVector::ZeroVector;
	//
	// 	// [KnockupDiag] 附加 CMC 状态摘要（刹车/摩擦/根运动标志/寻路请求/输入加速度），定位水平速度丢失来源
	// 	const UCCharacterMovementComponent* ActionCMC = Cast<UCCharacterMovementComponent>(CMC);
	// 	const FString Diag = ActionCMC ? ActionCMC->GetKnockupDiag() : TEXT("(非自定义CMC)");
	//
	// 	UE_LOG(LogTemp, Display, TEXT("[Knockup][Tick] %s launch=%d pos=(%.0f,%.0f,%.0f) vel=(%.0f,%.0f,%.0f) pending=(%.0f,%.0f,%.0f) animRate=%.2f montage=%s@%.2f | %s"),
	// 		*Char->GetName(), Char->IsBeingLaunched() ? 1 : 0,
	// 		Pos.X, Pos.Y, Pos.Z, Vel.X, Vel.Y, Vel.Z,
	// 		Pending.X, Pending.Y, Pending.Z, AnimRate, *MontName, MontPos, *Diag);
	//
	// 	FTimerHandle StepHandle;
	// 	Char->GetWorldTimerManager().SetTimer(StepHandle,
	// 		FTimerDelegate::CreateWeakLambda(Char, [InSelf, InStartReal]()
	// 		{
	// 			KnockupTickLogStep(InSelf, InStartReal);
	// 		}),
	// 		0.05f, false);
	// }
}

void ACBaseCharacter::SetBeingLaunched(bool bNewLaunched)
{
	if (bIsBeingLaunched == bNewLaunched)
	{
		return;
	}

	// UE_LOG(LogTemp, Display, TEXT("[Knockup] %s SetBeingLaunched %d->%d"), *GetName(), bIsBeingLaunched ? 1 : 0, bNewLaunched ? 1 : 0);

	bIsBeingLaunched = bNewLaunched;
	OnLaunchStateChanged.Broadcast(bNewLaunched);

	// 击飞期间临时清零空中刹车：BrakingDecelerationFalling(默认模板1500)会在滞空无输入时刹死水平速度，
	// 把向后击飞的抛物线退化成原地直上直下。LaunchCharacter 延迟到下一帧 CMC tick 才进物理，
	// 本处同帧更早执行，首帧滞空即为无刹车状态。转变沿触发（同值守卫挡住空中二段击飞的重复保存）
	// 同时清零 AirControl：滞空期玩家/AI 输入经 GetAirControl 放大后偏转轨迹，且有输入时
	// CalcVelocity 会把水平速度硬钳到 MaxWalkSpeed（高挡位击飞 750 被压到 500），击飞轨迹必须纯物理
	if (UCharacterMovementComponent* CMC = GetCharacterMovement())
	{
		if (bNewLaunched)
		{
			PreLaunchBrakingDeceleration = CMC->BrakingDecelerationFalling;
			CMC->BrakingDecelerationFalling = 0.f;
			PreLaunchAirControl = CMC->AirControl;
			CMC->AirControl = 0.f;
		}
		else
		{
			CMC->BrakingDecelerationFalling = PreLaunchBrakingDeceleration;
			CMC->AirControl = PreLaunchAirControl;
		}
	}

	// 诊断：起飞瞬间开始全程采样（速度衰减/动画冻结/蒙太奇推进一目了然）
	// if (bNewLaunched)
	// {
	// 	KnockupTickLogStep(TWeakObjectPtr<ACBaseCharacter>(this), FPlatformTime::Seconds());
	// }

	// 落地：击飞蒙太奇从滞空 Loop 段跳到落地 End 段（模拟端经 OnRep 单独触发）
	if (!bNewLaunched)
	{
		FinishKnockupMontage();
	}
}

void ACBaseCharacter::BeginLaunchState()
{
	// 击飞状态置位（UCGC_Knockup 表现层各端本地调用，服务器值随后复制对齐）；死亡目标忽略，
	// 表现层由死亡 GameplayCue/布娃娃接管
	if (!bAlive)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Knockup] %s 已死亡,BeginLaunchState 跳过"), *GetName());
		return;
	}

	// UE_LOG(LogTemp, Display, TEXT("[Knockup] %s BeginLaunchState 置位"), *GetName());
	SetBeingLaunched(true);
}

void ACBaseCharacter::ClientKnockupLaunch_Implementation(const FVector_NetQuantize10& LaunchVelocity)
{
	// 先置位击飞态（幂等）：确保本帧刹车/AirControl 清零先于本地起飞物理，与服务端轨迹一致
	BeginLaunchState();

	// UE_LOG(LogTemp, Display, TEXT("[Knockup] %s ClientKnockupLaunch 收到服务器初速=(%.0f,%.0f,%.0f),本地预测起飞"),
	// 	*GetName(), LaunchVelocity.X, LaunchVelocity.Y, LaunchVelocity.Z);
	LaunchCharacter(FVector(LaunchVelocity), true, true);
}

void ACBaseCharacter::BeginKnockdownPresentation(UAnimMontage* DownMontage, float Duration, UMaterialInterface* OutlineOverlay)
{
	// 各端本地执行（UCGC_Knockdown cue 触发）：死亡目标忽略——死亡 cue/布娃娃接管表现
	if (!bAlive)
	{
		return;
	}

	// 移动锁：清残余速度 + 忽略移动输入（技能激活由 Knockdown 锁 GE 的 tag 硬闸负责，这里只管位移）。
	// SetIgnoreMoveInput 为堆栈式，与 EndKnockdownMovementLock 严格配对
	if (!bKnockdownMovementLocked)
	{
		bKnockdownMovementLocked = true;
		if (UCharacterMovementComponent* CMC = GetCharacterMovement())
		{
			CMC->StopMovementImmediately();
		}
		if (AController* OwnerController = GetController())
		{
			OwnerController->StopMovement();
			OwnerController->SetIgnoreMoveInput(true);
		}
	}

	ActiveKnockdownMontage = DownMontage;
	ActiveKnockdownDuration = FMath::Max(Duration, 0.1f);

	// 倒地蒙太奇（Start→Loop 与 Loop→Loop 自循环衔接在蒙太奇资产内，倒地任意时长停留在 Loop；
	// 起身 = 定时器到期跳 End 段，起身动画即本蒙太奇的 End 段，无独立起身蒙太奇）
	if (DownMontage)
	{
		PlayAnimMontage(DownMontage);
	}
	else if (OutlineOverlay)
	{
		// 该类型暂无倒地动画时的兜底表现：彩色轮廓罩全身代替蒙太奇（起身/死亡/复活边沿清除并还原原有 Overlay）
		if (USkeletalMeshComponent* CharMesh = GetMesh())
		{
			UMaterialInterface* CurrentOverlay = CharMesh->GetOverlayMaterial();
			if (CurrentOverlay != OutlineOverlay)
			{
				PreKnockdownOverlay = CurrentOverlay;
			}
			ActiveKnockdownOverlay = OutlineOverlay;
			CharMesh->SetOverlayMaterial(OutlineOverlay);
		}
	}

	// 起身表现定时器（各端本地）：服务器 GA 按同一配置时长做复位/解锁，漂移仅毫秒级
	GetWorldTimerManager().SetTimer(KnockdownGetupTimerHandle, this, &ACBaseCharacter::OnKnockdownGetupTimer, ActiveKnockdownDuration, false);
}

float ACBaseCharacter::GetKnockdownPresentationProgress() const
{
	if (!KnockdownGetupTimerHandle.IsValid() || ActiveKnockdownDuration <= 0.0f)
	{
		return -1.0f;
	}

	const float Remaining = GetWorldTimerManager().GetTimerRemaining(KnockdownGetupTimerHandle);
	return Remaining >= 0.0f ? FMath::Clamp(1.0f - Remaining / ActiveKnockdownDuration, 0.0f, 1.0f) : -1.0f;
}

void ACBaseCharacter::OnKnockdownGetupTimer()
{
	GetWorldTimerManager().ClearTimer(KnockdownGetupTimerHandle);

	// 死亡边沿已接管表现（布娃娃/死亡蒙太奇），不再起身
	if (!bAlive)
	{
		return;
	}

	// 起身 = 跳到倒地蒙太奇的 End 段（同击飞落地跳段约定）。服务器侧锁 GE 移除由 GA_PoiseBreak 定时路径权威处理
	//（韧性已在破韧瞬间清零），本回调只管各端表现，因此起身动画初期角色即可行动（可提前取消起身进攻）
	UAnimMontage* Montage = ActiveKnockdownMontage;
	if (Montage)
	{
		if (USkeletalMeshComponent* MeshComp = GetMesh())
		{
			if (UAnimInstance* AnimInstance = MeshComp->GetAnimInstance())
			{
				if (AnimInstance->Montage_IsActive(Montage))
				{
					AnimInstance->Montage_JumpToSection(CKnockdownSections::End, Montage);
				}
				else
				{
					UE_LOG(LogTemp, Warning, TEXT("[KnockdownCue] %s OnKnockdownGetupTimer: 蒙太奇[%s]不在播放中,跳过起身跳段"),
						*GetName(), *Montage->GetName());
				}
			}
		}
	}
	ActiveKnockdownMontage = nullptr;
	ActiveKnockdownDuration = -1.0f; // 起身边沿清缓存：UI 回充动画已对齐本时长跑完
	ClearKnockdownOverlay();

	EndKnockdownMovementLock();
}

void ACBaseCharacter::ClearKnockdownOverlay()
{
	if (!ActiveKnockdownOverlay)
	{
		return;
	}
	UMaterialInterface* ExpectedOverlay = ActiveKnockdownOverlay;
	UMaterialInterface* RestoreOverlay = PreKnockdownOverlay;
	ActiveKnockdownOverlay = nullptr;
	PreKnockdownOverlay = nullptr;
	if (USkeletalMeshComponent* CharMesh = GetMesh())
	{
		if (CharMesh->GetOverlayMaterial() == ExpectedOverlay)
		{
			CharMesh->SetOverlayMaterial(RestoreOverlay);
		}
	}
}

void ACBaseCharacter::EndKnockdownMovementLock()
{
	if (!bKnockdownMovementLocked)
	{
		return;
	}
	bKnockdownMovementLocked = false;

	if (AController* OwnerController = GetController())
	{
		OwnerController->SetIgnoreMoveInput(false);
	}
}

void ACBaseCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);

	if (!bIsBeingLaunched)
	{
		return;
	}

	// 落在其他角色头顶：不算落地，向头顶外弹开重新滞空（否则会像踩地板一样在敌人头上
	// 落地起身，甚至随敌人移动"骑"在头上）。保持击飞态（蒙太奇留在 Loop 段、刹车保持清零），
	// 直到落到真实地面。不改碰撞通道——忽略 Pawn 会让击飞中角色无法被武器 trace 命中
	if (const AActor* FloorActor = Hit.GetActor())
	{
		if (FloorActor != this && Cast<APawn>(FloorActor))
		{
			FVector BounceDir = (GetActorLocation() - FloorActor->GetActorLocation()).GetSafeNormal2D();
			if (BounceDir.IsNearlyZero())
			{
				BounceDir = -GetActorForwardVector().GetSafeNormal2D();
			}
			// UE_LOG(LogTemp, Display, TEXT("[Knockup] %s 落在角色[%s]头顶,弹开重新滞空"), *GetName(), *FloorActor->GetName());
			LaunchCharacter(BounceDir * GetKnockupHorizontalSpeed() * 0.6f + FVector::UpVector * GetKnockupZVelocity() * 0.5f, true, true);
			return;
		}
	}

	// 诊断：落地位置+速度（与 Launch 日志的位置差 = 击飞水平位移，判定轨迹是直线还是抛物线）
	// if (UCharacterMovementComponent* LandedCMC = GetCharacterMovement())
	// {
	// 	UE_LOG(LogTemp, Display, TEXT("[Knockup] %s Landed数据: 位置=(%.0f,%.0f,%.0f) 速度=(%.0f,%.0f,%.0f)"),
	// 		*GetName(), GetActorLocation().X, GetActorLocation().Y, GetActorLocation().Z,
	// 		LandedCMC->Velocity.X, LandedCMC->Velocity.Y, LandedCMC->Velocity.Z);
	// }

	// 落地削减残余水平速度，避免击飞落地后长距离滑步；状态解除后受击蒙太奇恢复
	if (UCharacterMovementComponent* CMC = GetCharacterMovement())
	{
		CMC->Velocity.X *= 0.25f;
		CMC->Velocity.Y *= 0.25f;
	}
	// UE_LOG(LogTemp, Display, TEXT("[Knockup] %s Landed 触发,解除击飞状态"), *GetName());
	SetBeingLaunched(false);
}

void ACBaseCharacter::OnRep_IsBeingLaunched()
{
	// 值已由复制写入（模拟代理端不会本地跑 Landed），这里只补广播
	OnLaunchStateChanged.Broadcast(bIsBeingLaunched);

	// 模拟端落地信号：与服务器/拥有者的 Landed 路径对齐，击飞蒙太奇跳落地段
	if (!bIsBeingLaunched)
	{
		// 落地恢复空中刹车（模拟端没有 Landed，与 SetBeingLaunched(false) 路径对齐）
		if (UCharacterMovementComponent* CMC = GetCharacterMovement())
		{
			CMC->BrakingDecelerationFalling = PreLaunchBrakingDeceleration;
			CMC->AirControl = PreLaunchAirControl;
		}
		FinishKnockupMontage();
	}
}

void ACBaseCharacter::SetKnockdownEffectHandle(const FActiveGameplayEffectHandle& Handle)
{
	if (!HasAuthority())
	{
		return;
	}

	// 追加而非覆盖：连续击飞会重复施加锁 GE，覆盖旧句柄会让之前的 GE 永久残留
	if (Handle.IsValid())
	{
		KnockdownEffectHandles.Add(Handle);
	}

	// 在途的旧句柄顺手清一遍（已自然失效的移除，避免数组无限增长）
	KnockdownEffectHandles.RemoveAll([](const FActiveGameplayEffectHandle& H) { return !H.IsValid(); });

	// 超时兜底：正常流程由起身蒙太奇末尾 UCNotify_KnockupRecover 解锁，Timer 只防
	// 蒙太奇异常中断（布娃娃切换等）导致的永久锁死，正常永远走不到。
	// ClearKnockdownState 会一次性清空全部积压句柄，故单一 Timer 足够（重复 SetTimer 只刷新到期时间）
	GetWorldTimerManager().SetTimer(KnockdownUnlockTimerHandle, this, &ACBaseCharacter::ClearKnockdownState, 8.0f, false);
}

void ACBaseCharacter::ClearKnockdownState()
{
	if (!HasAuthority())
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(KnockdownUnlockTimerHandle);

	// 清空全部积压的锁 GE 句柄（不只是最后一个）——这是"击飞 N 次后彻底动不了"的修复点：
	// 旧实现单槽位覆盖句柄，起身只解掉最新一条，之前的无限时长 Knockdown GE 会一直挂着
	if (KnockdownEffectHandles.Num() > 0)
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
		{
			for (const FActiveGameplayEffectHandle& Handle : KnockdownEffectHandles)
			{
				if (Handle.IsValid())
				{
					ASC->RemoveActiveGameplayEffect(Handle);
				}
			}
		}
		KnockdownEffectHandles.Reset();
	}
}

void ACBaseCharacter::CacheLaunchedMontages(UAnimMontage* InMontage, UAnimMontage* InGetupMontage)
{
	// 各端本地缓存本次击飞表现（cue 全端执行，信号天然同步）；引用过期无害，
	// FinishKnockupMontage 有 Montage_IsActive 守卫
	// UE_LOG(LogTemp, Display, TEXT("[Knockup] %s 缓存蒙太奇: 击飞=%s, 起身=%s"),
	// 	*GetName(), *GetNameSafe(InMontage), *GetNameSafe(InGetupMontage));
	ActiveKnockupMontage = InMontage;
	ActiveKnockupGetupMontage = InGetupMontage;
}

float ACBaseCharacter::GetKnockupHorizontalSpeed() const
{
	return KnockupHorizontalSpeed;
}

float ACBaseCharacter::GetKnockupZVelocity() const
{
	return KnockupZVelocity;
}

void ACBaseCharacter::FinishKnockupMontage()
{
	UAnimMontage* Montage = ActiveKnockupMontage;
	if (!Montage)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Knockup] %s FinishKnockupMontage: ActiveKnockupMontage 为空,无法跳落地段"), *GetName());
		return;
	}

	USkeletalMeshComponent* MeshComp = GetMesh();
	UAnimInstance* AnimInstance = MeshComp ? MeshComp->GetAnimInstance() : nullptr;
	if (AnimInstance && AnimInstance->Montage_IsActive(Montage))
	{
		// 滞空 Loop 自循环中，跳到落地段；End 段末尾的 UCNotify_PlayGetup 触发起身蒙太奇
		// 诊断：跳段前位置 vs 蒙太奇总长——若跳段前已越过 End 段，说明 Loop 自循环失效
		// UE_LOG(LogTemp, Display, TEXT("[Knockup] %s 击飞蒙太奇[%s]跳到 End 落地段 (跳段前位置=%.2f, 蒙太奇总长=%.2f)"),
		// 	*GetName(), *Montage->GetName(), AnimInstance->Montage_GetPosition(Montage), Montage->GetPlayLength());
		AnimInstance->Montage_JumpToSection(CKnockupSections::End, Montage);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[Knockup] %s FinishKnockupMontage: 蒙太奇[%s]不在播放中,跳过跳段(AnimInstance=%s)"),
			*GetName(), *Montage->GetName(), *GetNameSafe(AnimInstance));
	}
}

void ACBaseCharacter::OnRep_Alive()
{
	// 死亡表现（蒙太奇/布娃娃/胶囊碰撞关闭/MOVE_None）由各端本地执行，不经复制——
	// 因此复活也必须各端本地恢复。bAlive 的 false→true 复制翻转即复活信号：
	// 初始复制的 true 与类默认值相同不会触发 OnRep，只有死亡→复活边沿进入
	if (bAlive)
	{
		// const UCBaseAttributeSet* BaseAS = Cast<UCBaseAttributeSet>(GetAttributeSet());
		// UE_LOG(LogTemp, Display, TEXT("[REV-DBG][%s] OnRep_Alive true -> RecoverFromRagdoll, char=%s HP=%.1f"),
		// 	GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"),
		// 	*GetNameSafe(this),
		// 	BaseAS ? BaseAS->GetHealth() : -1.0f);
		RecoverFromRagdoll();
	}
}

