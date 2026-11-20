// make by linshao

#include "UI/CDeathWidgetSingle.h"

#include "Games/CGameMode.h"
#include "Network/CGameState.h"
#include "Utils/CGameFunctionLibrary.h"

void UCDeathWidgetSingle::HandleDeathStarted(float RespawnCountdown)
{
	if (UCGameFunctionLibrary::GetMatchMode(this) == EMatchMode::Single)
	{
		Super::HandleDeathStarted(RespawnCountdown);
	}
}

void UCDeathWidgetSingle::Revive()
{
	if (!IsRespawnReady())
	{
		UE_LOG(LogTemp, Warning, TEXT("[DeathUI] 复活倒计时未结束，忽略复活请求"));
		return;
	}

	// 复活策略在 GameMode：single 默认执行回出生点复活；联机对局覆盖拒绝（死亡结算由对局逻辑接管）
	APlayerController* PC = GetOwningPlayer();
	ACGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ACGameMode>() : nullptr;
	if (GM && PC)
	{
		GM->RequestPlayerRespawn(PC);
	}
}
