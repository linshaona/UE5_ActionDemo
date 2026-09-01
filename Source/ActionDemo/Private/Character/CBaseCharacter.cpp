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
#include "UI/CLockOnReticleWidget.h"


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
	//（放基类：敌人与 PvP 玩家目标都能显示；标记的显隐路径与位置均可通过蓝图调整）
	LockOnWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("LockOnWidget"));
	LockOnWidget->SetupAttachment(GetCapsuleComponent());
	LockOnWidget->SetRelativeLocation(FVector(0.0f, 0.0f, 110.0f));
	LockOnWidget->SetWidgetSpace(EWidgetSpace::Screen);
	LockOnWidget->SetDrawAtDesiredSize(true);
	LockOnWidget->SetWidgetClass(UCLockOnReticleWidget::StaticClass());
	LockOnWidget->SetVisibility(false);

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

void ACBaseCharacter::OnHealthChanged(const FOnAttributeChangeData& AttributeChangeData)
{
	// 死亡技能(GA_Dead)的激活由 UCBaseAttributeSet::PostGameplayEffectExecute 在服务端统一派发，
	// 这里只负责在各端维护本地存活标记，供表现层(GetAlive/OnRep_Alive)使用
	if (AttributeChangeData.NewValue <= 0.0f)
	{
		// 仅在存活→死亡的边沿触发一次
		if (bAlive)
		{
			SetAlive(false);
			OnDied();
		}
	}
	else if (AttributeChangeData.OldValue <= 0.0f)
	{
		SetAlive(true);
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
}

UAbilitySystemComponent* ACBaseCharacter::GetAbilitySystemComponent() const
{
	return nullptr;
}

void ACBaseCharacter::EnableRagdollPhysics()
{
	// 保存 Mesh 相对变换，供 RecoverFromRagdoll 还原死亡前姿态
	if (USkeletalMeshComponent* MeshComp = GetMesh())
	{
		RagdollSavedMeshTransform = MeshComp->GetRelativeTransform();
	}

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
	// 胶囊体恢复默认 Pawn Profile（还原死亡时被改成 Ignore 的所有通道）
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionProfileName(TEXT("Pawn"));
		Capsule->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}

	if (USkeletalMeshComponent* MeshComp = GetMesh())
	{
		// 关物理后 Mesh 会僵在物理姿态，重新挂回胶囊体并还原死亡前的相对变换
		MeshComp->SetSimulatePhysics(false);
		MeshComp->bBlendPhysics = false;
		MeshComp->SetCollisionProfileName(TEXT("CharacterMesh"));
		MeshComp->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		MeshComp->SetRelativeTransform(RagdollSavedMeshTransform);
		MeshComp->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	}

	// 恢复移动（死亡时被 DisableMovement 锁成 MOVE_None）
	if (UCharacterMovementComponent* CMC = GetCharacterMovement())
	{
		CMC->SetMovementMode(MOVE_Walking);
		CMC->Velocity = FVector::ZeroVector;
	}
}



void ACBaseCharacter::OnRep_Alive()
{
	//TO DO 增加死亡表现
}

