// make by linshao

#include "UI/CDeathWidgetBase.h"

#include "AbilitySystemComponent.h"
#include "Character/CPlayerCharacter.h"
#include "GameplayTags/Tags.h"
#include "Network/CGameState.h"
#include "Player/CPlayerState.h"

void UCDeathWidgetBase::NativeConstruct()
{
	Super::NativeConstruct();

	RefreshCharacterBinding();
	RefreshDeadTagBinding();
}

void UCDeathWidgetBase::NativeDestruct()
{
	UnbindDeadTag();
	UnbindFromCharacter();

	Super::NativeDestruct();
}

void UCDeathWidgetBase::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 联机重生会创建新 pawn：检测变化重绑，保证下一轮死亡事件仍能收到
	RefreshCharacterBinding();
	// PlayerState 复制到位/换引用时重绑 Status.Dead 标签监听
	RefreshDeadTagBinding();

	// 复活兜底（客户端）：死亡表现的隐藏路径个别端有竞态漏隐藏时，以复制过来的 bAlive 为准
	// 强制收起死亡界面。旁观 Pawn 不是 ACPlayerCharacter（Cast 失败），不影响旁观中的死亡界面；
	// 未复活的死者（bAlive=false）同样不受影响
	if (bDeathUIActive)
	{
		const ACPlayerCharacter* OwnerCharacter = Cast<ACPlayerCharacter>(GetOwningPlayerPawn());
		if (OwnerCharacter && OwnerCharacter->GetAlive())
		{
			UE_LOG(LogTemp, Display, TEXT("[DeathUI][%s] force-hide by replicated bAlive"),
				GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"));
			HandleDeathEnded();
		}
	}

	// 复活倒计时
	if (!bCountdownFinished)
	{
		CountdownRemaining = FMath::Max(CountdownRemaining - InDeltaTime, 0.0f);
		const float Percent = CountdownTotal > 0.0f ? 1.0f - CountdownRemaining / CountdownTotal : 1.0f;

		BP_OnRespawnCountdownUpdate(CountdownRemaining, CountdownTotal, Percent);

		if (CountdownRemaining <= 0.0f)
		{
			bCountdownFinished = true;
			BP_OnRespawnCountdownFinished();
		}
	}
}

ACPlayerState* UCDeathWidgetBase::GetOwnerPlayerState() const
{
	return Cast<ACPlayerState>(GetOwningPlayer() ? GetOwningPlayer()->PlayerState : nullptr);
}

void UCDeathWidgetBase::RefreshCharacterBinding()
{
	ACPlayerCharacter* Character = Cast<ACPlayerCharacter>(GetOwningPlayerPawn());
	if (Character != BoundCharacter)
	{
		UnbindFromCharacter();
		if (Character)
		{
			BindToCharacter(Character);
		}
	}
}

void UCDeathWidgetBase::BindToCharacter(ACPlayerCharacter* NewCharacter)
{
	BoundCharacter = NewCharacter;
	BoundCharacterClass = NewCharacter->GetClass();
	NewCharacter->OnPlayerDied.AddDynamic(this, &UCDeathWidgetBase::HandlePlayerDied);
	NewCharacter->OnPlayerRespawned.AddDynamic(this, &UCDeathWidgetBase::HandlePlayerRespawned);
}

void UCDeathWidgetBase::UnbindFromCharacter()
{
	if (BoundCharacter)
	{
		BoundCharacter->OnPlayerDied.RemoveAll(this);
		BoundCharacter->OnPlayerRespawned.RemoveAll(this);
	}
	BoundCharacter = nullptr;
}

void UCDeathWidgetBase::RefreshDeadTagBinding()
{
	ACPlayerState* PS = GetOwnerPlayerState();
	if (PS == BoundPlayerState)
	{
		return;
	}

	UnbindDeadTag();
	BoundPlayerState = PS;

	if (UAbilitySystemComponent* ASC = PS ? PS->GetAbilitySystemComponent() : nullptr)
	{
		DeadTagDelegateHandle = ASC->RegisterGameplayTagEvent(CTags::Status::Dead, EGameplayTagEventType::NewOrRemoved)
			.AddUObject(this, &UCDeathWidgetBase::HandleDeadTagChanged);

		// 补偿：绑定前标签已复制到位的情况（如 HUD 创建晚于死亡、客户端在死亡后才完成加载）
		const int32 InitialCount = ASC->GetTagCount(CTags::Status::Dead);
		if (InitialCount > 0)
		{
			HandleDeadTagChanged(CTags::Status::Dead, InitialCount);
		}
	}
}

void UCDeathWidgetBase::UnbindDeadTag()
{
	if (BoundPlayerState)
	{
		if (UAbilitySystemComponent* ASC = BoundPlayerState->GetAbilitySystemComponent())
		{
			if (DeadTagDelegateHandle.IsValid())
			{
				ASC->RegisterGameplayTagEvent(CTags::Status::Dead, EGameplayTagEventType::NewOrRemoved)
					.Remove(DeadTagDelegateHandle);
				DeadTagDelegateHandle.Reset();
			}
		}
	}
	BoundPlayerState = nullptr;
}

void UCDeathWidgetBase::HandleDeadTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	// 各端状态机追踪：双开排查死亡界面滞留时，此处能直接看到客户端的标签边沿与收口路径
	if (GetWorld())
	{
		UE_LOG(LogTemp, Display, TEXT("[DeathUI][%s] DeadTag=%d owner=%s"),
			GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"),
			NewCount, *GetNameSafe(GetOwningPlayer()));
	}

	if (NewCount > 0)
	{
		// 联机客户端的死亡主路径：服务器 GA_Dead 加 Status.Dead（TagAndCountToAll 显式复制），
		// 边沿可靠，不依赖 Health 属性与 UnPossess 的复制先后。
		// 必须走 HandlePlayerDied（而非直接 HandleDeathStarted）：bDeathUIActive 标志只在
		// HandlePlayerDied 设置——绕过它的话客户端复活/阶段收口/Tick 兜底全部被幂等守卫拦掉，
		// 死亡界面永久滞留（多端日志实锤的根因）。倒计时取值与 pawn 广播路径一致：
		// 单人才有复活倒计时；多人不复活，传 0 表示无倒计时
		const ENetMode NetMode = GetWorld() ? GetWorld()->GetNetMode() : NM_Client;
		if (NetMode != NM_Standalone)
		{
			HandlePlayerDied(0.0f);
			return;
		}

		// 单人：优先读 pawn 上配置的 SingleRespawnDelay（角色蓝图类默认值）；pawn 已不可用时按最后绑定的
		// pawn 类默认值兜底（同一份蓝图配置），不再引用 C++ 裸类
		const ACPlayerCharacter* Char = Cast<ACPlayerCharacter>(GetOwningPlayerPawn());
		if (Char)
		{
			HandlePlayerDied(Char->SingleRespawnDelay);
		}
		else if (BoundCharacterClass)
		{
			HandlePlayerDied(BoundCharacterClass->GetDefaultObject<ACPlayerCharacter>()->SingleRespawnDelay);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[UCDeathWidgetBase] 从未绑定玩家 pawn，无法读取 SingleRespawnDelay，按无倒计时处理"));
			HandlePlayerDied(0.0f);
		}
	}
	else
	{
		// 标签被清除 = 服务器判定复活（ResetForRespawn）：走统一收口隐藏
		HandlePlayerRespawned();
	}
}

void UCDeathWidgetBase::HandlePlayerDied(float RespawnCountdown)
{
	// PvP：死亡页不再出现（保持死亡表现与游戏输入，3 秒判负后由结算页接管），直接吞掉显示触发
	if (const UWorld* World = GetWorld();
		World && World->GetGameState<ACGameState>()
		&& World->GetGameState<ACGameState>()->GetMatchMode() == EMatchMode::PvP)
	{
		UE_LOG(LogTemp, Display, TEXT("[DeathUI][%s] PvP mode: death UI suppressed"),
			World->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"));
		return;
	}

	// 双触发路径去重（Status.Dead 复制标签 + pawn OnPlayerDied 委托）：
	// 两者在监听服务器上同帧先后到达，先到的一次已启动表现，后到的直接忽略。
	// 标志放在本汇总口而不是 HandleDeathStarted：后者会被多人子类整体覆写（不调 Super）
	if (bDeathUIActive)
	{
		UE_LOG(LogTemp, Display, TEXT("[DeathUI][%s] HandlePlayerDied IGNORED (already active)"),
			GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"));
		return;
	}
	bDeathUIActive = true;

	UE_LOG(LogTemp, Display, TEXT("[DeathUI][%s] HandlePlayerDied (show trigger, countdown=%.1f)"),
		GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"),
		RespawnCountdown);

	HandleDeathStarted(RespawnCountdown);
}

void UCDeathWidgetBase::HandlePlayerRespawned()
{
	HandleDeathEnded();
}

void UCDeathWidgetBase::HandleDeathStarted(float RespawnCountdown)
{
	UE_LOG(LogTemp, Display, TEXT("[DeathUI][%s] HandleDeathStarted (show)"),
		GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"));
	// 标志在此统一置位（HandlePlayerDied 也置，双保险）：显示与隐藏必须成对，
	// 否则幂等守卫会把复活/阶段收口/Tick 兜底的隐藏路径全部拦掉
	bDeathUIActive = true;
	CountdownTotal = FMath::Max(RespawnCountdown, 0.0f);
	CountdownRemaining = CountdownTotal;
	bCountdownFinished = CountdownTotal <= 0.0f;

	// 死亡界面需要鼠标点击按钮；GameAndUI 保持游戏输入可用（死亡镜头仍可转视角）
	ApplyGameAndUIInputMode();
	BP_OnDeathShown(RespawnCountdown);
}

void UCDeathWidgetBase::HandleDeathEnded()
{
	if (!bDeathUIActive)
	{
		UE_LOG(LogTemp, Display, TEXT("[DeathUI][%s] HandleDeathEnded IGNORED (not active)"),
			GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"));
		return; // 已收起：幂等
	}
	UE_LOG(LogTemp, Display, TEXT("[DeathUI][%s] HandleDeathEnded (hide)"),
		GetWorld() && GetWorld()->GetNetMode() == NM_Client ? TEXT("Client") : TEXT("Server"));
	bDeathUIActive = false;

	bCountdownFinished = true;
	CountdownRemaining = 0.0f;
	CountdownTotal = 0.0f;

	RestoreGameInputMode();
	BP_OnDeathHidden();
}