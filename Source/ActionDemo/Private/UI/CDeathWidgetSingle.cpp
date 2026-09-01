// make by linshao

#include "UI/CDeathWidgetSingle.h"

#include "Character/CPlayerCharacter.h"

void UCDeathWidgetSingle::Revive()
{
	if (!IsRespawnReady())
	{
		UE_LOG(LogTemp, Warning, TEXT("[DeathUI] 复活倒计时未结束，忽略复活请求"));
		return;
	}

	ACPlayerCharacter* Character = Cast<ACPlayerCharacter>(GetOwningPlayerPawn());
	if (Character)
	{
		Character->RequestRespawn();
	}
}
