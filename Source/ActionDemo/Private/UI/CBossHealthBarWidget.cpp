// make by linshao

#include "UI/CBossHealthBarWidget.h"

#include "AbilitySystemComponent.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Character/CBossEnemy.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Network/CGameState.h"
#include "Player/CPlayerState.h"
#include "TimerManager.h"

void UCBossHealthBarWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 目标绑定前整块隐藏；绑定后由父类 RefreshDisplay（bHideWhenDead）按存活恢复显示
	SetVisibility(ESlateVisibility::Collapsed);

	// 立即解析一次再进轮询：HUD 中途创建（重生/延迟入局）时首帧即上屏，不等首个周期
	ResolveTargetTick();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(TargetResolveTimerHandle, this, &UCBossHealthBarWidget::ResolveTargetTick, 0.5f, true);
	}
}

void UCBossHealthBarWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TargetResolveTimerHandle);
	}

	Super::NativeDestruct();
}

void UCBossHealthBarWidget::ResolveTargetTick()
{
	UAbilitySystemComponent* TargetASC = nullptr;
	FText TargetName;
	AActor* TargetActor = nullptr;
	const bool bFound = ResolveTarget(TargetASC, TargetName, TargetActor);

	// 新目标（首绑或换绑）：父类负责解绑旧 ASC、绑定新 ASC 并立即刷新一次
	if (bFound && TargetASC != CurrentTargetASC.Get())
	{
		InitFromASC(TargetASC);
		CurrentTargetASC = TargetASC;
		if (BossNameText)
		{
			BossNameText->SetText(TargetName);
		}
		bHasTarget = true;
		BP_OnTargetBound(TargetActor, TargetName);
	}
	else if (!bFound && bHasTarget)
	{
		// 目标丢失（对手离开/尸体销毁）：血量委托随宿主销毁自然失效，本地只清状态与显隐
		bHasTarget = false;
		CurrentTargetASC = nullptr;
		SetVisibility(ESlateVisibility::Collapsed);
		BP_OnTargetReleased();
	}
}

bool UCBossHealthBarWidget::ResolveTarget(UAbilitySystemComponent*& OutTargetASC, FText& OutTargetName, AActor*& OutTargetActor) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const ACGameState* MatchGS = World->GetGameState<ACGameState>();

	// 1) PvP：对手玩家（PlayerState 持有 ASC 且整局存活，血量/死亡标签复制完整）
	if (MatchGS && MatchGS->GetMatchMode() == EMatchMode::PvP)
	{
		const APlayerState* MyPS = GetOwningPlayer() ? GetOwningPlayer()->PlayerState : nullptr;
		for (APlayerState* PS : MatchGS->PlayerArray)
		{
			ACPlayerState* OppPS = (PS && PS != MyPS) ? Cast<ACPlayerState>(PS) : nullptr;
			if (OppPS && OppPS->GetAbilitySystemComponent())
			{
				OutTargetASC = OppPS->GetAbilitySystemComponent();
				OutTargetName = FText::FromString(OppPS->GetPlayerName());
				if (APawn* OppPawn = OppPS->GetPawn())
				{
					OutTargetActor = OppPawn;
				}
				else
				{
					OutTargetActor = OppPS;
				}
				return true;
			}
		}
		return false;
	}

	// 2) Coop / 联机：GameState 登记处（GM 生成 Boss 时登记并复制到各客户端）
	ACBaseEnemyCharacter* Boss = MatchGS ? MatchGS->GetBossEnemy() : nullptr;

	// 3) 单机 / 未登记：扫描场上 ACBossEnemy 子类（设计上一局一个 Boss，取首个）
	if (!Boss)
	{
		TActorIterator<ACBossEnemy> BossIt(World);
		Boss = BossIt ? *BossIt : nullptr;
	}

	if (Boss && Boss->GetAbilitySystemComponent())
	{
		OutTargetASC = Boss->GetAbilitySystemComponent();
		OutTargetName = Boss->GetBossDisplayName();
		OutTargetActor = Boss;
		return true;
	}

	return false;
}
