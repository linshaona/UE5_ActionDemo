// make by linshao

#include "UI/CDeathWidgetBase.h"

#include "AbilitySystemComponent.h"
#include "Character/CPlayerCharacter.h"
#include "Games/CGameMode.h"
#include "GameplayTags/Tags.h"
#include "Network/CGameState.h"
#include "Player/CPlayerState.h"
#include "Utils/CGameFunctionLibrary.h"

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

	// 复活兜底。死亡标签可能先于 Pawn 的 bAlive 到达，仍有死亡标签时保持死亡界面。
	if (bDeathUIActive)
	{
		const ACPlayerCharacter* OwnerCharacter = Cast<ACPlayerCharacter>(GetOwningPlayerPawn());
		const ACPlayerState* PS = GetOwnerPlayerState();
		const UAbilitySystemComponent* ASC = PS ? PS->GetAbilitySystemComponent() : nullptr;
		if (OwnerCharacter && OwnerCharacter->GetAlive() && (!ASC || !ASC->HasMatchingGameplayTag(CTags::Status::Dead)))
		{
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
	NewCharacter->OnPlayerDied.AddDynamic(this, &UCDeathWidgetBase::HandlePlayerDied);
	NewCharacter->OnPlayerRespawned.AddDynamic(this, &UCDeathWidgetBase::HandlePlayerRespawned);

	// 控件晚于死亡状态创建时，补上已经发生的死亡边沿。
	if (!NewCharacter->GetAlive())
	{
		ShowDeathForCurrentMode();
	}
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
	if (NewCount > 0)
	{
		ShowDeathForCurrentMode();
	}
	else
	{
		HandlePlayerRespawned();
	}
}

void UCDeathWidgetBase::ShowDeathForCurrentMode()
{
	if (UCGameFunctionLibrary::IsMultiplayerMatch(this))
	{
		HandlePlayerDied(0.0f);
		return;
	}

	const ACGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ACGameMode>() : nullptr;
	HandlePlayerDied(GM ? GM->GetRespawnCountdown(GetOwningPlayer()) : 0.0f);
}

void UCDeathWidgetBase::HandlePlayerDied(float RespawnCountdown)
{
	if (bDeathUIActive || UCGameFunctionLibrary::GetMatchMode(this) == EMatchMode::PvP)
	{
		return;
	}

	HandleDeathStarted(RespawnCountdown);
}

void UCDeathWidgetBase::HandlePlayerRespawned()
{
	HandleDeathEnded();
}

void UCDeathWidgetBase::HandleDeathStarted(float RespawnCountdown)
{
	// 子类确认适用模式及阶段后，才进入显示态并接管输入。
	bDeathUIActive = true;
	CountdownTotal = FMath::Max(RespawnCountdown, 0.0f);
	CountdownRemaining = CountdownTotal;
	bCountdownFinished = CountdownTotal <= 0.0f;

	// 死亡界面需要鼠标点击按钮；GameAndUI 保持游戏输入可用（死亡镜头仍可转视角）
	ApplyGameAndUIInputMode();
	BP_OnDeathShown(RespawnCountdown);
}

void UCDeathWidgetBase::HandleDeathEnded(bool bRestoreGameplayInput)
{
	if (!bDeathUIActive)
	{
		return;
	}
	bDeathUIActive = false;

	bCountdownFinished = true;
	CountdownRemaining = 0.0f;
	CountdownTotal = 0.0f;

	if (bRestoreGameplayInput)
	{
		RestoreGameInputMode();
	}
	BP_OnDeathHidden();
}
