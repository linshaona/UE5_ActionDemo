// make by linshao

#include "Network/ACCoopMatchGameMode.h"

#include "AbilitySystemComponent.h"
#include "Character/CBossEnemy.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "GameplayTags/Tags.h"
#include "Player/CPlayerState.h"

namespace
{
	const FName CBossSpawnPointTag(TEXT("BossSpawn"));
}

ACCoopMatchGameMode::ACCoopMatchGameMode()
{
	// BossClass 由蓝图子类在类默认值中配置（Match|Boss 分类），C++ 不指定具体类，未配置时开局报错
}

void ACCoopMatchGameMode::StartCombat()
{
	Super::StartCombat();

	SpawnBoss();
}

void ACCoopMatchGameMode::HandlePlayerDeath(ACPlayerState* DeadPlayer)
{
	// 旁观不再自动进入：由死亡 UI 的 [进入旁观] 按钮请求（ACPlayerController::ServerEnterSpectate），
	// 倒下后玩家可先停留在尸体视角；这里只负责全灭判定（只看 Status.Dead 标签，与是否已旁观无关）
	// 全队同时倒地 → 讨伐失败
	if (AreAllPlayersDead())
	{
		FinishMatch(EMatchPhase::CoopDefeat);
	}
}

ACBaseEnemyCharacter* ACCoopMatchGameMode::SpawnBoss()
{
	// Boss 类只认蓝图子类的类默认值配置（Match|Boss 分类），不再回落 C++ 裸类；缺配置直接报错拒生成
	if (!BossClass)
	{
		UE_LOG(LogTemp, Error, TEXT("[ACCoopMatchGameMode] %s 未配置 BossClass（Match|Boss），无法生成 Boss；请在蓝图子类的类默认值中指定（如 BP_NormalEnemy）"),
			*GetClass()->GetName());
		return nullptr;
	}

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
