// make by linshao

#include "Network/ACCoopMatchGameMode.h"

#include "AbilitySystemComponent.h"
#include "Character/CBossEnemy.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "GameplayTags/Tags.h"
#include "Player/CPlayerState.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FName CBossSpawnPointTag(TEXT("BossSpawn"));
}

ACCoopMatchGameMode::ACCoopMatchGameMode()
{
	// 默认复用现有敌人 BP 当 Boss（零资产依赖即可联机试玩）；做出正式 Boss BP 后在此替换
	static ConstructorHelpers::FClassFinder<ACBaseEnemyCharacter> BossClassFinder(TEXT("/Game/ActionDemo/Character/Enemy/BP_NormalEnemy"));
	if (BossClassFinder.Succeeded())
	{
		BossClass = BossClassFinder.Class;
	}
	else
	{
		BossClass = ACBossEnemy::StaticClass();
		UE_LOG(LogTemp, Warning, TEXT("[ACCoopMatchGameMode] 未找到 BP_NormalEnemy，Boss 回落 C++ ACBossEnemy"));
	}
}

void ACCoopMatchGameMode::StartCombat()
{
	Super::StartCombat();

	SpawnBoss();
}

void ACCoopMatchGameMode::HandlePlayerDeath(ACPlayerState* DeadPlayer)
{
	// 全队同时倒地 → 讨伐失败；否则 3 秒后重生
	if (AreAllPlayersDead())
	{
		FinishMatch(EMatchPhase::CoopDefeat);
		return;
	}

	if (APlayerController* PC = Cast<APlayerController>(DeadPlayer ? DeadPlayer->GetOwner() : nullptr))
	{
		ScheduleRespawn(PC);
	}
}

ACBaseEnemyCharacter* ACCoopMatchGameMode::SpawnBoss()
{
	if (!HasAuthority() || !BossClass)
	{
		return nullptr;
	}

	// 幂等：一局只生成一次
	if (const ACGameState* MatchGS = GetMatchState(); MatchGS && MatchGS->GetBossEnemy())
	{
		return MatchGS->GetBossEnemy();
	}

	// 出生点：BossSpawn 标签的 PlayerStart 优先，回落地图首个 PlayerStart 前方偏移
	APlayerStart* TaggedStart = nullptr;
	APlayerStart* FallbackStart = nullptr;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		if (It->PlayerStartTag == CBossSpawnPointTag)
		{
			TaggedStart = *It;
			break;
		}
		if (!FallbackStart)
		{
			FallbackStart = *It;
		}
	}

	FTransform SpawnTransform;
	if (TaggedStart)
	{
		SpawnTransform = TaggedStart->GetActorTransform();
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[Coop] 地图中没有标签为 [%s] 的 PlayerStart，Boss 回落到出生点前方偏移处"), *CBossSpawnPointTag.ToString());
		SpawnTransform = FallbackStart ? FallbackStart->GetActorTransform() : FTransform::Identity;
		SpawnTransform.SetLocation(SpawnTransform.GetLocation() + FVector(1200.0f, 0.0f, 100.0f));
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	ACBaseEnemyCharacter* Boss = GetWorld()->SpawnActor<ACBaseEnemyCharacter>(BossClass, SpawnTransform, SpawnParams);
	if (!Boss)
	{
		UE_LOG(LogTemp, Error, TEXT("[Coop] Boss 生成失败"));
		return nullptr;
	}

	// 血量按参战人数缩放（单人可玩，人越多越硬）
	ACBossEnemy::ApplyPlayerCountScaling(Boss, FMath::Max(1, GetNumPlayers()), PerExtraPlayerHealthScale);

	if (ACGameState* MatchGS = GetMatchState())
	{
		MatchGS->SetBossEnemy(Boss);
	}

	// 监听 Boss 死亡（Status.Dead）→ 讨伐成功
	if (UAbilitySystemComponent* BossASC = Boss->GetAbilitySystemComponent())
	{
		TWeakObjectPtr<ACBaseEnemyCharacter> BossWeak(Boss);
		BossDeadDelegateHandle = BossASC->RegisterGameplayTagEvent(CTags::Status::Dead, EGameplayTagEventType::NewOrRemoved)
			.AddLambda([WeakSelf = TWeakObjectPtr<ACCoopMatchGameMode>(this), BossWeak](const FGameplayTag Tag, int32 NewCount)
			{
				if (ACCoopMatchGameMode* Self = WeakSelf.Get())
				{
					Self->HandleBossDeadTagChanged(BossWeak, Tag, NewCount);
				}
			});
	}

	UE_LOG(LogTemp, Display, TEXT("[Coop] Boss 已生成：%s（玩家数 %d）"), *Boss->GetName(), GetNumPlayers());
	return Boss;
}

void ACCoopMatchGameMode::HandleBossDeadTagChanged(TWeakObjectPtr<ACBaseEnemyCharacter> BossWeak, const FGameplayTag Tag, int32 NewCount)
{
	if (NewCount <= 0 || !HasAuthority())
	{
		return;
	}

	// 一次性监听：触发即解绑
	if (ACBaseEnemyCharacter* Boss = BossWeak.Get())
	{
		if (UAbilitySystemComponent* BossASC = Boss->GetAbilitySystemComponent())
		{
			BossASC->UnregisterGameplayTagEvent(BossDeadDelegateHandle, CTags::Status::Dead, EGameplayTagEventType::NewOrRemoved);
		}
	}

	FinishMatch(EMatchPhase::CoopVictory);
}
