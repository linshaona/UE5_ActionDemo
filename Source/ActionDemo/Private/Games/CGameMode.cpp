// make by linshao

#include "Games/CGameMode.h"

#include "AbilitySystemGlobals.h"
#include "Character/CPlayerCharacter.h"
#include "GameFramework/PlayerController.h"

void ACGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// 初始化 GAS 全局数据（初始化 GameplayCueManager 并加载 Cue 路径）
	UAbilitySystemGlobals::Get().InitGlobalData();
}

float ACGameMode::GetRespawnCountdown(const APlayerController* ForPC) const
{
	// 单机默认：死亡 → SingleRespawnDelay 倒计时 → 复活（联机对局在 ACMatchGameMode 覆盖为 0）
	return SingleRespawnDelay;
}

bool ACGameMode::RequestPlayerRespawn(APlayerController* ForPC)
{
	ACPlayerCharacter* Character = ForPC ? Cast<ACPlayerCharacter>(ForPC->GetPawn()) : nullptr;
	if (!Character || Character->GetAlive() || !HasAuthority())
	{
		return false;
	}

	// 复活点：GameMode 的 FindPlayerStart 规则（死亡时胶囊无碰撞，传送不会被阻挡）
	if (AActor* StartSpot = FindPlayerStart(ForPC))
	{
		Character->RespawnAtTransform(StartSpot->GetActorTransform());
		return true;
	}
	return false;
}
