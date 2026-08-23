// make by linshao

#include "AbilitySystem/GameplayCue/CGC_HitReact.h"

#include "GameFramework/Character.h"
#include "GameplayTags/Tags.h"
#include "Utils/CGameFunctionLibrary.h"
#include "UObject/ConstructorHelpers.h"

ACGC_HitReact::ACGC_HitReact()
{
	PrimaryActorTick.bCanEverTick = false;
	bAutoDestroyOnRemove = true;

	// 绑定 GameplayCue 标签 (以 GameplayCue.CTags. 开头)
	GameplayCueTag = CTags::GameplayCue::Combat::HitReact;

	// 默认加载并绑定项目现有的受击蒙太奇资产
	static ConstructorHelpers::FObjectFinder<UAnimMontage> HitMontageFinder(
		TEXT("/Game/ActionDemo/AbilitySystem/Anim/AM_Hit_Combat.AM_Hit_Combat")
	);
	if (HitMontageFinder.Succeeded())
	{
		DefaultHitMontage = HitMontageFinder.Object;
	}
}

bool ACGC_HitReact::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters)
{
	//UE_LOG(LogTemp,Display,TEXT("Execute"));
	ACharacter* TargetCharacter = Cast<ACharacter>(MyTarget);
	if (!TargetCharacter)
	{
		return false;
	}

	const AActor* InstigatorActor = Parameters.Instigator.Get();
	if (!InstigatorActor)
	{
		InstigatorActor = Parameters.EffectCauser.Get();
	}

	// 1. 获取受击等级 (通过 RawMagnitude 传递)
	const EHitReactionLevel ReactionLevel = static_cast<EHitReactionLevel>(FMath::RoundToInt(Parameters.RawMagnitude));

	// 2. 解析受击蒙太奇
	UAnimMontage* MontageToPlay = GetHitMontage(TargetCharacter, ReactionLevel);
	if (!MontageToPlay)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ACGC_HitReact] No HitMontage configured for %s!"), *GetNameSafe(TargetCharacter));
		return false;
	}

	// 3. 计算受击方向 (根据受击者前向与受击者指向攻击者的向量计算 4 方向 Section: F_0, B_180, F_L_90, F_R_90)
	FName DirectionSectionName = NAME_None;
	if (InstigatorActor)
	{
		const FVector AvatarForward = TargetCharacter->GetActorForwardVector();
		const FVector AvatarLocation = TargetCharacter->GetActorLocation();
		const FVector InstigatorLocation = InstigatorActor->GetActorLocation();
		const FVector ToInstigator = (InstigatorLocation - AvatarLocation).GetSafeNormal2D();

		const ECustomDirection HitDirection = UCGameFunctionLibrary::GetHitDirection(AvatarForward, ToInstigator);
		DirectionSectionName = UCGameFunctionLibrary::GetDirectionName(HitDirection);
	}

	// 4. 在各端本地播放受击蒙太奇 (全端同步触发)
	TargetCharacter->PlayAnimMontage(MontageToPlay, 1.0f, DirectionSectionName);

	UE_LOG(LogTemp, Display, TEXT("[ACGC_HitReact] Played HitMontage %s (Section: %s) on %s (Instigator: %s)"),
		*GetNameSafe(MontageToPlay), *DirectionSectionName.ToString(), *GetNameSafe(TargetCharacter), *GetNameSafe(InstigatorActor));

	return true;
}

UAnimMontage* ACGC_HitReact::GetHitMontage_Implementation(AActor* TargetActor, EHitReactionLevel ReactionLevel)
{
	return DefaultHitMontage;
}
