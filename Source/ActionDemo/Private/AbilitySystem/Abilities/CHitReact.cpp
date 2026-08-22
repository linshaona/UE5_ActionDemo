// make by linshao


#include "AbilitySystem/Abilities/CHitReact.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "GameplayTags/Tags.h"
#include "Utils/CGameFunctionLibrary.h"

UCHitReact::UCHitReact()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	FGameplayTagContainer Tags;
	Tags.AddTag(CTags::Abilities::ActivateOnGiven);
	SetAssetTags(Tags);

	// 受击时打断正在进行的攻击
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::Attacking);
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::WaveAttacking);
	CancelAbilitiesWithTag.AddTag(CTags::Action::State::HeavyAttacking);
}

void UCHitReact::CacheHitDirectionVectors(const AActor* Instigator)
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar || !Instigator) return;

	AvatarForward = Avatar->GetActorForwardVector();

	const FVector AvatarLocation = Avatar->GetActorLocation();
	const FVector InstigatorLocation = Instigator->GetActorLocation();

	ToInstigator = (InstigatorLocation - AvatarLocation).GetSafeNormal2D();
}

void UCHitReact::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	UE_LOG(LogTemp, Display, TEXT("UCHitReact::ActivateAbility for %s"), *GetNameSafe(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr));

	WaitHitEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this,
		CTags::Event::Combat::Hit, // 监听的事件Tag
		nullptr,   // OptionalExternalTarget,一般传nullptr(默认监听自己的ASC)
		false,     // OnlyTriggerOnce,false表示可以重复触发多次
		false      // OnlyMatchExact,是否要求Tag完全匹配(false=允许子Tag也匹配)
	);

	if (WaitHitEventTask)
	{
		WaitHitEventTask->EventReceived.AddDynamic(this, &ThisClass::OnGameplayEventReceived);
		// 激活Task
		WaitHitEventTask->ReadyForActivation();
	}
}

void UCHitReact::OnGameplayEventReceived(FGameplayEventData Payload)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC || ASC->HasMatchingGameplayTag(CTags::Status::Dead)) return;

	const AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar) return;

	// 1. 如果当前角色是攻击发起者(Instigator)，则忽略该事件(这是攻击命中的通知，而非受击)
	if (Payload.Instigator.Get() == Avatar)
	{
		return;
	}

	// 2. 如果 Payload 中指定了 Target，且 Target 不是当前角色，也忽略
	if (IsValid(Payload.Target.Get()) && Payload.Target.Get() != Avatar)
	{
		return;
	}

	const AActor* InstigatorActor = Payload.Instigator.Get();
	if (!InstigatorActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("[%s] UCHitReact: InstigatorActor is null"), *GetNameSafe(Avatar));
		return;
	}

	if (!HitMontage)
	{
		UE_LOG(LogTemp, Warning, TEXT("[%s] UCHitReact: HitMontage is not configured in Ability Defaults!"), *GetNameSafe(Avatar));
		return;
	}

	CacheHitDirectionVectors(InstigatorActor);

	HitDirectionName = UCGameFunctionLibrary::GetDirectionName(UCGameFunctionLibrary::GetHitDirection(AvatarForward, ToInstigator));

	UE_LOG(LogTemp, Display, TEXT("[%s] UCHitReact: Playing HitMontage %s Section %s from Instigator %s"),
		*GetNameSafe(Avatar), *GetNameSafe(HitMontage), *HitDirectionName.ToString(), *GetNameSafe(InstigatorActor));

	MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this,
		NAME_None,
		HitMontage,
		1.0f,
		HitDirectionName
	);

	if (MontageTask)
	{
		MontageTask->ReadyForActivation();
	}
}
