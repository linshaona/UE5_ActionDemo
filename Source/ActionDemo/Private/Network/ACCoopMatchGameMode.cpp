// make by linshao

#include "Network/ACCoopMatchGameMode.h"

#include "AbilitySystemComponent.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Character/CBossEnemy.h"
#include "GameplayEffect.h"
#include "GameplayTags/Tags.h"

ACCoopMatchGameMode::ACCoopMatchGameMode()
{
}

void ACCoopMatchGameMode::HandleRegionEnemiesClaimed(
	const TArray<ACBaseEnemyCharacter*>& Enemies,
	const TArray<ACBossEnemy*>& Bosses)
{
	if (Bosses.IsEmpty())
	{
		return;
	}

	const float FormationMul = FMath::Pow(PerBossHealthScaleMul, static_cast<float>(Bosses.Num() - 1));
	const int32 PlayerCount = FMath::Max(1, GetNumPlayers());
	for (ACBossEnemy* Boss : Bosses)
	{
		if (Boss)
		{
			ACBossEnemy::ApplyPlayerCountScaling(Boss, PlayerCount, PerExtraPlayerHealthScale, FormationMul);
		}
	}

	UE_LOG(LogTemp, Display, TEXT("[Coop] 区域 Boss 编队人数缩放完成：玩家 %d，编队修正 ×%.2f"),
		PlayerCount, FormationMul);
}

void ACCoopMatchGameMode::HandleRegionEnemyDied(ACBaseEnemyCharacter* DeadEnemy, bool bBoss)
{
	if (bBoss)
	{
		ApplyPartnerEnrage(DeadEnemy);
	}
}

void ACCoopMatchGameMode::ApplyPartnerEnrage(const ACBaseEnemyCharacter* DeadBoss)
{
	if (!PartnerEnrageGE || !DeadBoss)
	{
		return;
	}

	ACGameState* MatchGS = GetMatchState();
	if (!MatchGS)
	{
		return;
	}

	for (const TObjectPtr<ACBaseEnemyCharacter>& Boss : MatchGS->GetBossEnemies())
	{
		ACBaseEnemyCharacter* Partner = Boss.Get();
		UAbilitySystemComponent* PartnerASC = Partner ? Partner->GetAbilitySystemComponent() : nullptr;
		if (!PartnerASC || Partner == DeadBoss || PartnerASC->HasMatchingGameplayTag(CTags::Status::Dead))
		{
			continue;
		}

		PartnerASC->ApplyGameplayEffectToSelf(
			Cast<UGameplayEffect>(PartnerEnrageGE->GetDefaultObject()),
			1.0f,
			PartnerASC->MakeEffectContext());
		UE_LOG(LogTemp, Display, TEXT("[Coop] 搭档减员，%s 进入狂暴"), *Partner->GetName());
	}
}
