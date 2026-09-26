// make by linshao

#include "Network/ACCoopMatchGameMode.h"

#include "AbilitySystemComponent.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Character/CBossEnemy.h"
#include "Character/CPlayerCharacter.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "GameplayTags/Tags.h"
#include "Network/ACCoopRegion.h"
#include "Player/CPlayerController.h"
#include "Player/CPlayerState.h"
#include "TimerManager.h"

namespace
{
	const FName CBossSpawnPointTag(TEXT("BossSpawn"));

	/** 开战区判定周期（秒） */
	constexpr float ArenaCheckInterval = 0.5f;

	/** 无区域Actor回落时的开战区半径 */
	constexpr float FallbackArenaRadius = 900.0f;

	/** 无区域Actor回落时 Boss 相对出生点的前移距离 */
	constexpr float FallbackBossOffset = 600.0f;
}

ACCoopMatchGameMode::ACCoopMatchGameMode()
{
	// 区域内容由关卡 ACCoopRegion 实例决定；BossClass 在蓝图子类的类默认值中配置（区域可用 BossClassOverride 覆盖）
}

void ACCoopMatchGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	CacheRegions();

	// 开战区判定：等待阶段每 0.5s 检查全员是否进圈，进圈即自动倒计时开局（无需房主手动 BeginMatch）
	GetWorld()->GetTimerManager().SetTimer(
		ArenaCheckTimerHandle,
		FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			CheckArenaEnter();
		}),
		ArenaCheckInterval,
		true);
}

void ACCoopMatchGameMode::CacheRegions()
{
	Regions.Reset();
	CurrentRegionIndex = 0;

	TArray<ACCoopRegion*> Found;
	for (TActorIterator<ACCoopRegion> It(GetWorld()); It; ++It)
	{
		Found.Add(*It);
	}
	Found.Sort([](const ACCoopRegion& A, const ACCoopRegion& B) { return A.GetRegionIndex() < B.GetRegionIndex(); });

	for (const ACCoopRegion* Region : Found)
	{
		FCoopRegionInfo Info;
		Info.ArenaCenter = Region->GetArenaCenter();
		Info.ArenaRadius = Region->GetArenaRadius();
		Info.BossSpawn = Region->GetBossSpawnTransform();
		Info.ReviveSpawn = Region->GetReviveTransform();
		Info.BossClass = Region->GetBossClassOverride();
		Regions.Add(Info);
	}

	// 回落：关卡没摆区域 Actor → 用出生点合成单区域（开战区即出生点周边，保证旧地图可玩）
	if (Regions.Num() == 0)
	{
		APlayerStart* BossStart = nullptr;
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
		{
			if (It->PlayerStartTag == CBossSpawnPointTag)
			{
				BossStart = *It;
				break;
			}
			if (!BossStart)
			{
				BossStart = *It;
			}
		}

		if (BossStart)
		{
			FCoopRegionInfo Info;
			Info.ArenaCenter = BossStart->GetActorLocation();
			Info.ArenaRadius = FallbackArenaRadius;
			Info.BossSpawn = FTransform(BossStart->GetActorRotation(), BossStart->GetActorLocation() + BossStart->GetActorForwardVector() * FallbackBossOffset);
			Info.ReviveSpawn = FTransform(BossStart->GetActorRotation(), BossStart->GetActorLocation());
			Regions.Add(Info);
			UE_LOG(LogTemp, Warning, TEXT("[Coop] 关卡未摆放 ACCoopRegion，用出生点合成单区域（正式布局请在关卡中摆放区域 Actor）"));
		}
	}

	UE_LOG(LogTemp, Display, TEXT("[Coop] 已加载 %d 个区域"), Regions.Num());
}

const ACCoopMatchGameMode::FCoopRegionInfo* ACCoopMatchGameMode::GetCurrentRegion() const
{
	return Regions.IsValidIndex(CurrentRegionIndex) ? &Regions[CurrentRegionIndex] : nullptr;
}

void ACCoopMatchGameMode::CheckArenaEnter()
{
	if (!HasAuthority() || Regions.Num() == 0)
	{
		return;
	}

	PushRegionResetCountdown();

	const ACGameState* MatchGS = GetMatchState();
	if (!MatchGS || MatchGS->GetMatchPhase() != EMatchPhase::WaitingForPlayers)
	{
		return;
	}

	const FCoopRegionInfo* Region = GetCurrentRegion();
	if (!Region)
	{
		return;
	}

	// 全员判定：所有存活且未旁观的玩家都在开战区内才开（有人倒下/挂机就全体等他）
	const float RadiusSq = FMath::Square(Region->ArenaRadius);
	int32 AlivePlayers = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const ACPlayerController* PC = Cast<ACPlayerController>(It->Get());
		const ACPlayerState* PS = PC ? Cast<ACPlayerState>(PC->PlayerState) : nullptr;
		if (!PC || !PS)
		{
			continue;
		}
		if (PC->IsInState(NAME_Spectating))
		{
			continue; // 旁观中的死亡玩家等待归队，不参与判定
		}
		const UAbilitySystemComponent* ASC = PS->GetAbilitySystemComponent();
		if (!ASC || ASC->HasMatchingGameplayTag(CTags::Status::Dead))
		{
			continue; // 已倒下（还没点旁观）同样等待
		}
		const APawn* Pawn = PC->GetPawn();
		if (!Pawn)
		{
			continue;
		}
		++AlivePlayers;
		if (FVector::DistSquared2D(Pawn->GetActorLocation(), Region->ArenaCenter) > RadiusSq)
		{
			return; // 有人在圈外
		}
	}

	if (AlivePlayers > 0)
	{
		UE_LOG(LogTemp, Display, TEXT("[Coop] 全员进入区域 %d 开战区，自动开局"), CurrentRegionIndex);
		BeginMatch();
	}
}

void ACCoopMatchGameMode::PushRegionResetCountdown()
{
	// 0.5s 粒度推送剩余秒数（GameState 复制 + 广播全端）；0 时只推一次（值未变化在 GS 内被滤掉）
	if (RegionResetEndTime <= 0.0)
	{
		return;
	}
	const float Remaining = FMath::Max(0.0f, static_cast<float>(RegionResetEndTime - GetWorld()->GetTimeSeconds()));
	if (ACGameState* MatchGS = GetMatchState())
	{
		MatchGS->SetRegionResetCountdown(Remaining, RegionFailResetDelay);
	}
}

void ACCoopMatchGameMode::StartCombat()
{
	Super::StartCombat();

	SpawnBoss();
}

void ACCoopMatchGameMode::HandlePlayerDeath(ACPlayerState* DeadPlayer)
{
	// 旁观由死亡 UI 的 [进入旁观] 按钮触发（ACPlayerController::ServerEnterSpectate），此处不自动旁观。
	// 全队同时倒地 → 区域失败：短暂提示（CoopDefeat 阶段，结算控件对全员显示）后在本区域检查点重来。
	// CoopDefeat 在多区域制下不再是"对局终局"——阶段随后回到 WaitingForPlayers
	if (AreAllPlayersDead())
	{
		if (ACGameState* MatchGS = GetMatchState())
		{
			MatchGS->SetMatchPhase(EMatchPhase::CoopDefeat);
		}
		// 重置倒计时：经 GameState 复制 + 广播到全端（结算控件读它显示重生倒计时）
		RegionResetEndTime = GetWorld()->GetTimeSeconds() + RegionFailResetDelay;
		PushRegionResetCountdown();
		GetWorld()->GetTimerManager().SetTimer(
			RegionResetTimerHandle,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				ResetCurrentRegion();
			}),
			RegionFailResetDelay,
			false);
		UE_LOG(LogTemp, Display, TEXT("[Coop] 区域 %d 讨伐失败，%.1f 秒后在检查点重来"), CurrentRegionIndex, RegionFailResetDelay);
	}
}

ACBaseEnemyCharacter* ACCoopMatchGameMode::SpawnBoss()
{
	// Boss 类只认编辑器配置（当前区域的 BossClassOverride 优先，其次 GameMode 的 BossClass）；缺配置直接报错拒生成
	const FCoopRegionInfo* Region = GetCurrentRegion();
	TSubclassOf<ACBaseEnemyCharacter> ResolvedBossClass = (Region && Region->BossClass) ? Region->BossClass : BossClass;
	if (!ResolvedBossClass)
	{
		UE_LOG(LogTemp, Error, TEXT("[ACCoopMatchGameMode] %s 未配置 BossClass（Match|Boss），无法生成 Boss；请在蓝图子类的类默认值或区域实例上指定（如 BP_NormalEnemy）"),
			*GetClass()->GetName());
		return nullptr;
	}

	if (!HasAuthority())
	{
		return nullptr;
	}

	// 幂等：一局只生成一次
	if (const ACGameState* MatchGS = GetMatchState(); MatchGS && MatchGS->GetBossEnemy())
	{
		return MatchGS->GetBossEnemy();
	}

	const FTransform SpawnTransform = Region ? Region->BossSpawn : FTransform::Identity;

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	ACBaseEnemyCharacter* Boss = GetWorld()->SpawnActor<ACBaseEnemyCharacter>(ResolvedBossClass, SpawnTransform, SpawnParams);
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

	// 监听 Boss 死亡（Status.Dead）→ 区域通关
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

	UE_LOG(LogTemp, Display, TEXT("[Coop] 区域 %d Boss 已生成：%s（玩家数 %d）"), CurrentRegionIndex, *Boss->GetName(), GetNumPlayers());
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

	if (CurrentRegionIndex >= Regions.Num() - 1)
	{
		// 最终区域通关 → 讨伐成功（结算页仅房主显示）
		FinishMatch(EMatchPhase::CoopVictory);
	}
	else
	{
		HandleRegionCleared();
	}
}

void ACCoopMatchGameMode::HandleRegionCleared()
{
	// 死亡的队友在本区域复活点归队（就近复活，不用跑下一区域；活着的玩家原地不动，一起跑向下一区域开战区）
	if (const FCoopRegionInfo* Region = GetCurrentRegion())
	{
		ReviveDeadPlayersAt(Region->ReviveSpawn);
	}

	// 区域通关即重置流程结束（防御：通关与失败倒计时理论上互斥）
	RegionResetEndTime = 0.0;
	if (ACGameState* MatchGS = GetMatchState())
	{
		MatchGS->SetRegionResetCountdown(0.0f, 0.0f);
	}

	UE_LOG(LogTemp, Display, TEXT("[Coop] 区域 %d 通关，推进到区域 %d"), CurrentRegionIndex, CurrentRegionIndex + 1);
	CurrentRegionIndex++;

	// 回到等待阶段：全员进入下一区域开战区后自动倒计时
	if (ACGameState* MatchGS = GetMatchState())
	{
		MatchGS->SetMatchPhase(EMatchPhase::WaitingForPlayers);
	}
}

void ACCoopMatchGameMode::ResetCurrentRegion()
{
	UE_LOG(LogTemp, Display, TEXT("[Coop] 区域 %d 重置：全队在检查点复活"), CurrentRegionIndex);
	DestroyCurrentBoss();

	// 重置流程结束：清倒计时（阶段回 WaitingForPlayers 时结算控件随之隐藏）
	RegionResetEndTime = 0.0;
	if (ACGameState* MatchGS = GetMatchState())
	{
		MatchGS->SetRegionResetCountdown(0.0f, 0.0f);
	}

	if (const FCoopRegionInfo* Region = GetCurrentRegion())
	{
		ReviveDeadPlayersAt(Region->ReviveSpawn);
	}

	// 回到等待阶段：全员重新进入开战区后自动倒计时
	if (ACGameState* MatchGS = GetMatchState())
	{
		MatchGS->SetMatchPhase(EMatchPhase::WaitingForPlayers);
	}
}

void ACCoopMatchGameMode::ReviveDeadPlayersAt(const FTransform& SpawnTransform)
{
	// 1) 先收集本轮要复活的玩家（已倒下：Status.Dead；存活者原地不动，不能把活人拉回检查点）
	struct FReviveEntry
	{
		ACPlayerController* PC = nullptr;
		ACPlayerState* PS = nullptr;
		UAbilitySystemComponent* ASC = nullptr;
	};
	TArray<FReviveEntry> Dead;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		ACPlayerController* PC = Cast<ACPlayerController>(It->Get());
		ACPlayerState* PS = Cast<ACPlayerState>(PC ? PC->PlayerState : nullptr);
		UAbilitySystemComponent* ASC = PS ? PS->GetAbilitySystemComponent() : nullptr;
		// UE_LOG(LogTemp, Display, TEXT("[REV-DBG][Server] sweep %s: PC=%d PS=%d ASC=%d DeadTag=%d Spectating=%d"),
		// 	*GetNameSafe(PC),
		// 	PC ? 1 : 0, PS ? 1 : 0, ASC ? 1 : 0,
		// 	ASC ? ASC->GetTagCount(CTags::Status::Dead) : -1,
		// 	PC && PC->IsInState(NAME_Spectating) ? 1 : 0);
		if (!PC || !PS || !ASC || !ASC->HasMatchingGameplayTag(CTags::Status::Dead))
		{
			continue;
		}
		Dead.Add({PC, PS, ASC});
	}
	if (Dead.Num() == 0)
	{
		// UE_LOG(LogTemp, Display, TEXT("[REV-DBG][Server] revive sweep found no dead players, skip"));
		return;
	}

	// 2) 清死亡状态（标签/回血/旁观标记；bAlive false→true 经 OnRep_Alive 在各端本地恢复碰撞/动画/移动）
	for (FReviveEntry& Entry : Dead)
	{
		Entry.PS->ResetForRespawn();
		Entry.PS->SetIsSpectator(false);
		Entry.PS->SetIsOnlyASpectator(false);
	}

	// 3) 自动展开复活槽位：检查点为中线，沿其右向量按人数等距排开（间距 160cm）。
	//    不展开的话所有人传送到同一点——胶囊体完全重合会被穿透解析挤开（方向不定、常向上），
	//    表现为"复活后悬浮在离地一定高度的隐形地面"或互相卡位
	const FVector Side = SpawnTransform.GetRotation().RotateVector(FVector::RightVector);
	constexpr float SlotSpacing = 160.0f;

	for (int32 Index = 0; Index < Dead.Num(); ++Index)
	{
		FReviveEntry& Entry = Dead[Index];
		ACPlayerController* PC = Entry.PC;

		FTransform SlotTransform = SpawnTransform;
		SlotTransform.AddToTranslation(Side * ((Index - (Dead.Num() - 1) * 0.5) * SlotSpacing));

		// 4) 原/尸角色复活（与单机复活完全同构，复用同一套积木）：
		//  - 已旁观者：重新占有尸体（unpossess 不销毁，角色还在）原地复活
		//  - 未旁观者：原角色原地复活
		// 不销毁重建角色——ASC 的初始化广播是一次性守卫，重建的新角色在各端都拿不到
		// HandleASCInitialized（HUD/死亡界面绑定/输入镜像全部缺失，死亡界面会滞留）
		ACPlayerCharacter* Character = Cast<ACPlayerCharacter>(PC->GetPawn());
		if (!Character)
		{
			Character = Cast<ACPlayerCharacter>(Entry.ASC->GetAvatarActor());
			if (Character)
			{
				// UE_LOG(LogTemp, Display, TEXT("[REV-DBG][Server] %s not possessed (spectating), re-possess corpse %s"),
				// 	*GetNameSafe(PC), *GetNameSafe(Character));
				PC->Possess(Character);
				// 旁观状态不在复制范围（AActor StateName 不复制）：两端显式切回 Playing
				PC->ChangeState(NAME_Playing);
				PC->ClientGotoState(NAME_Playing);
			}
		}

		if (Character)
		{
			Character->RespawnAtTransform(SlotTransform);
			// UE_LOG(LogTemp, Display, TEXT("[REV-DBG][Server] slot %d/%d pos=%s rot=%s"),
			// 	Index + 1, Dead.Num(),
			// 	*SlotTransform.GetLocation().ToString(), *SlotTransform.Rotator().ToString());
			UE_LOG(LogTemp, Display, TEXT("[Coop] %s 检查点复活（槽位 %d/%d）"), *GetNameSafe(Character), Index + 1, Dead.Num());
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("[Coop] 检查点复活失败：找不到 %s 的角色（ASC Avatar 为空）"), *GetNameSafe(PC));
		}
	}
}

void ACCoopMatchGameMode::DestroyCurrentBoss()
{
	if (ACGameState* MatchGS = GetMatchState())
	{
		if (ACBaseEnemyCharacter* Boss = MatchGS->GetBossEnemy())
		{
			if (UAbilitySystemComponent* BossASC = Boss->GetAbilitySystemComponent())
			{
				BossASC->UnregisterGameplayTagEvent(BossDeadDelegateHandle, CTags::Status::Dead, EGameplayTagEventType::NewOrRemoved);
			}
			Boss->Destroy();
		}
		MatchGS->SetBossEnemy(nullptr);
	}
	BossDeadDelegateHandle = FDelegateHandle();
}
