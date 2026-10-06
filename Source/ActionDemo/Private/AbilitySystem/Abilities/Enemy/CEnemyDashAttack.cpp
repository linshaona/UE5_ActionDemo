// make by linshao

#include "AbilitySystem/Abilities/Enemy/CEnemyDashAttack.h"

#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

AActor* UCEnemyDashAttack::ResolveDashTarget(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	const UWorld* World = Avatar ? Avatar->GetWorld() : nullptr;
	if (!Avatar || !World)
	{
		return nullptr;
	}

	AActor* BestTarget = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (!Pawn)
		{
			continue;
		}
		const float Distance = FVector::Dist(Pawn->GetActorLocation(), Avatar->GetActorLocation());
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			BestTarget = Pawn;
		}
	}
	return BestTarget;
}

void UCEnemyDashAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                        const FGameplayAbilityActorInfo* ActorInfo,
                                        const FGameplayAbilityActivationInfo ActivationInfo,
                                        const FGameplayEventData* TriggerEventData)
{
	// 蒙太奇播放与命中结算沿用普攻；提交失败时父类已 EndAbility
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	if (!IsActive())
	{
		return;
	}

	ACharacter* DashCharacter = Cast<ACharacter>(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr);
	AActor* DashTarget = ResolveDashTarget(ActorInfo);
	if (!DashCharacter || !DashTarget)
	{
		return;
	}

	// 弹道突进：以发动 GA 时的玩家位置为落点解算初速度，起跳瞬间锁定
	const FVector StartLoc = DashCharacter->GetActorLocation();
	const FVector EndLoc = DashTarget->GetActorLocation();
	
	const int32 Distance = FVector::Dist(StartLoc, EndLoc);
	UE_LOG(LogTemp,Display,TEXT("Dash target is %s"),*FString::FromInt(Distance));

	FVector LaunchVelocity;
	if (UGameplayStatics::SuggestProjectileVelocity_CustomArc(this, LaunchVelocity, StartLoc, EndLoc, 0.f, DashArcParam))
	{
		DashCharacter->LaunchCharacter(LaunchVelocity, true, true);
	}
}
