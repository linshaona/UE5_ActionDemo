// make by linshao

#include "UI/CCoopResultWidget.h"

#include "Engine/World.h"
#include "Network/CGameState.h"

void UCCoopResultWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 倒计时广播：值变化即到（服务器本端即时、客户端 OnRep）；绑定后补读一次当前值
	if (ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr)
	{
		MatchGS->OnRegionResetCountdownChanged.AddDynamic(this, &UCCoopResultWidget::HandleResetCountdownChanged);
		PushCurrentResetCountdown();
	}
}

void UCCoopResultWidget::NativeDestruct()
{
	if (const UWorld* World = GetWorld())
	{
		if (ACGameState* GS = World->GetGameState<ACGameState>())
		{
			GS->OnRegionResetCountdownChanged.RemoveAll(this);
		}
	}

	Super::NativeDestruct();
}

void UCCoopResultWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 本地插值：广播 0.5s 粒度只做锚点校准，这里逐帧外推剩余时间推给蓝图——
	// 显示平滑、零额外网络流量，且每次广播到达自动消除累计漂移
	if (AnchorRemaining < 0.0f || !IsVisible() || !GetWorld())
	{
		return;
	}

	const float Remaining = FMath::Max(0.0f,
		AnchorRemaining - static_cast<float>(GetWorld()->GetTimeSeconds() - AnchorReceivedTime));
	const float Percent = AnchorTotal > 0.0f ? FMath::Clamp(Remaining / AnchorTotal, 0.0f, 1.0f) : 0.0f;
	BP_OnResetCountdownUpdate(Remaining, AnchorTotal, Percent);

	if (Remaining <= 0.0f)
	{
		// 走完：收口锚点（最终 0 已推出）；控件随后由阶段回落路径隐藏
		ClearResetCountdownAnchor();
	}
}

void UCCoopResultWidget::HandleResultPhase(EMatchPhase NewPhase)
{
	const ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;
	if (!MatchGS || MatchGS->GetMatchMode() != EMatchMode::Coop)
	{
		// Single 的区域失败/通关复用阶段名，但不能弹 Coop 专属结算/重开页
		Super::HandleResultPhase(NewPhase);
		return;
	}

	// 全灭：全员提示态 + 重生倒计时。无按钮，不接管输入——死亡/旁观输入保持
	if (NewPhase == EMatchPhase::CoopDefeat)
	{
		ShowResultPage(false);
		BP_OnCoopDefeatShown(GetWorld() && GetWorld()->GetGameState<ACGameState>()
			? GetWorld()->GetGameState<ACGameState>()->GetRegionResetCountdownTotal()
			: 0.0f);
		PushCurrentResetCountdown(); // 阶段与倒计时是两个复制属性，先后不定：显示时补推一次
		return;
	}

	// 通关结算：全员显示（按钮可见性由蓝图按 IsHost 决定）。
	// 仅当蓝图实际摆了可交互按钮时才接管纯 UI 输入；无按钮的纯提示面板不锁死游戏输入，
	// 避免玩家通关后既不能移动也按不出暂停菜单
	if (NewPhase == EMatchPhase::CoopVictory)
	{
		const bool bHasInteractiveButtons = (RestartButton != nullptr || ExitButton != nullptr || TitleButton != nullptr);
		ShowResultPage(bHasInteractiveButtons);
		BP_OnCoopVictoryShown(IsHost());
		return;
	}

	// 其余阶段（含重置完成回落 WaitingForPlayers）：基类默认隐藏 + 恢复被接管的输入
	Super::HandleResultPhase(NewPhase);
	ClearResetCountdownAnchor();
}

void UCCoopResultWidget::HandleResetCountdownChanged(float TimeRemaining, float TotalDuration)
{
	// 倒计时广播可能先于 CoopDefeat 阶段广播到达（两个独立复制属性）：未显示时忽略即可，
	// 阶段显示路径会补推当前值
	if (!IsVisible() || !GetWorld())
	{
		return;
	}

	if (TimeRemaining <= 0.0f)
	{
		// 服务端清零（重置完成/通关）：推最终值并收口
		ClearResetCountdownAnchor();
		BP_OnResetCountdownUpdate(0.0f, TotalDuration, 0.0f);
		return;
	}

	// 锚点：广播携带的是"发送时刻的剩余秒数"，记录到达时刻供 NativeTick 逐帧外推
	AnchorRemaining = TimeRemaining;
	AnchorReceivedTime = GetWorld()->GetTimeSeconds();
	AnchorTotal = TotalDuration;

	const float Percent = TotalDuration > 0.0f ? FMath::Clamp(TimeRemaining / TotalDuration, 0.0f, 1.0f) : 0.0f;
	BP_OnResetCountdownUpdate(TimeRemaining, TotalDuration, Percent);
}

void UCCoopResultWidget::PushCurrentResetCountdown()
{
	const ACGameState* MatchGS = GetWorld() ? GetWorld()->GetGameState<ACGameState>() : nullptr;
	if (!MatchGS || !IsVisible())
	{
		return;
	}

	const float Remaining = MatchGS->GetRegionResetCountdown();
	const float Total = MatchGS->GetRegionResetCountdownTotal();
	const float Percent = Total > 0.0f ? FMath::Clamp(Remaining / Total, 0.0f, 1.0f) : 0.0f;

	if (Remaining > 0.0f)
	{
		// 与广播路径同构：补读的值同样作为插值锚点
		AnchorRemaining = Remaining;
		AnchorReceivedTime = GetWorld()->GetTimeSeconds();
		AnchorTotal = Total;
	}
	else
	{
		ClearResetCountdownAnchor();
	}

	BP_OnResetCountdownUpdate(Remaining, Total, Percent);
}

void UCCoopResultWidget::ClearResetCountdownAnchor()
{
	AnchorRemaining = -1.0f;
	AnchorReceivedTime = 0.0f;
	AnchorTotal = 0.0f;
}
