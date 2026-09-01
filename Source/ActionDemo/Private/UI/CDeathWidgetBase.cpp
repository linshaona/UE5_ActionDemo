// make by linshao

#include "UI/CDeathWidgetBase.h"

#include "Character/CPlayerCharacter.h"

void UCDeathWidgetBase::NativeConstruct()
{
	Super::NativeConstruct();

	RefreshCharacterBinding();
}

void UCDeathWidgetBase::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 联机重生会创建新 pawn：检测变化重绑，保证下一轮死亡事件仍能收到
	RefreshCharacterBinding();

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

void UCDeathWidgetBase::HandlePlayerDied(float RespawnCountdown)
{
	HandleDeathStarted(RespawnCountdown);
}

void UCDeathWidgetBase::HandlePlayerRespawned()
{
	HandleDeathEnded();
}

void UCDeathWidgetBase::HandleDeathStarted(float RespawnCountdown)
{
	CountdownTotal = FMath::Max(RespawnCountdown, 0.0f);
	CountdownRemaining = CountdownTotal;
	bCountdownFinished = CountdownTotal <= 0.0f;

	// 死亡界面需要鼠标点击按钮；GameAndUI 保持游戏输入可用（死亡镜头仍可转视角）
	ApplyGameAndUIInputMode();
	BP_OnDeathShown(RespawnCountdown);
}

void UCDeathWidgetBase::HandleDeathEnded()
{
	bCountdownFinished = true;
	CountdownRemaining = 0.0f;
	CountdownTotal = 0.0f;

	RestoreGameInputMode();
	BP_OnDeathHidden();
}
