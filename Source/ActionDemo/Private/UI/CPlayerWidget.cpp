// make by linshao

#include "UI/CPlayerWidget.h"
#include "UI/CAttributeWidget.h"
#include "UI/CMatchResultWidget.h"
#include "AbilitySystemComponent.h"
#include "Character/CPlayerCharacter.h"
#include "Components/CCombatComponent.h"
#include "Blueprint/WidgetTree.h"
#include "GameplayTags/Tags.h"
#include "TimerManager.h"

void UCPlayerWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 对局结算控件：叠加在 HUD 之上（Z 低于暂停菜单 20，高于对局 HUD 10 与死亡页），
	// 初始由 UCMatchResultWidget 自己隐藏，出结果阶段自行显示并接管输入（GameAndUI 显示鼠标）
	if (ResultWidgetClass && !MatchResultWidget)
	{
		MatchResultWidget = CreateWidget<UCMatchResultWidget>(this, ResultWidgetClass);
		if (MatchResultWidget)
		{
			MatchResultWidget->AddToViewport(15);
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("[UCPlayerWidget] CreateWidget(%s) 返回空，结算控件创建失败"), *ResultWidgetClass->GetName());
		}
	}
}

void UCPlayerWidget::NativeDestruct()
{
	// 结算控件挂在 GameViewport，随本 HUD 一起移除（单机/重生换 pawn 时 HUD 重建）
	if (MatchResultWidget)
	{
		MatchResultWidget->RemoveFromParent();
		MatchResultWidget = nullptr;
	}

	// 1. 清理 Timer
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WaveAttackCooldownTimerHandle);
	}

	// 2. 清理 ASC 监听
	if (AbilitySystemComponent.IsValid())
	{
		if (WaveAttackCooldownTagDelegateHandle.IsValid())
		{
			AbilitySystemComponent->RegisterGameplayTagEvent(CTags::Cooldown::WaveAttack, EGameplayTagEventType::NewOrRemoved)
				.Remove(WaveAttackCooldownTagDelegateHandle);
			WaveAttackCooldownTagDelegateHandle.Reset();
		}
	}

	// 3. 清理战斗组件委托
	if (AvatarActor.IsValid())
	{
		if (ACPlayerCharacter* PlayerChar = Cast<ACPlayerCharacter>(AvatarActor.Get()))
		{
			if (UCCombatComponent* CombatComp = PlayerChar->GetCombatComponent())
			{
				CombatComp->OnAttackModeChanged.RemoveDynamic(this, &UCPlayerWidget::HandleAttackModeChanged);
			}
		}
	}

	RegisteredAttributeWidgets.Empty();
	Super::NativeDestruct();
}

void UCPlayerWidget::InitializePlayerWidget(UAbilitySystemComponent* InASC, AActor* InAvatarActor)
{
	if (!IsValid(InASC)) return;

	AbilitySystemComponent = InASC;
	AvatarActor = InAvatarActor;

	// 1. 递归遍历 WidgetTree 中所有的 UCAttributeWidget 子小部件并自动初始化
	if (WidgetTree)
	{
		WidgetTree->ForEachWidget([this, InASC, InAvatarActor](UWidget* ChildWidget)
		{
			if (UCAttributeWidget* AttrWidget = Cast<UCAttributeWidget>(ChildWidget))
			{
				RegisterAttributeWidget(AttrWidget);
			}
		});
	}

	// 2. 绑定战斗组件的相关委托（如攻击模式改变）
	if (ACPlayerCharacter* PlayerChar = Cast<ACPlayerCharacter>(InAvatarActor))
	{
		if (UCCombatComponent* CombatComp = PlayerChar->GetCombatComponent())
		{
			CombatComp->OnAttackModeChanged.RemoveDynamic(this, &UCPlayerWidget::HandleAttackModeChanged);
			CombatComp->OnAttackModeChanged.AddDynamic(this, &UCPlayerWidget::HandleAttackModeChanged);

			// 初始广播当前攻击模式
			BP_OnAttackModeChanged(CombatComp->GetCurAtkMode(), CombatComp->GetCurAtkMode());
		}

		BP_OnPlayerWidgetInitialized(PlayerChar);
	}

	// 3. 注册 WaveAttack Cooldown Tag 监听
	if (WaveAttackCooldownTagDelegateHandle.IsValid())
	{
		InASC->RegisterGameplayTagEvent(CTags::Cooldown::WaveAttack, EGameplayTagEventType::NewOrRemoved)
			.Remove(WaveAttackCooldownTagDelegateHandle);
		WaveAttackCooldownTagDelegateHandle.Reset();
	}

	WaveAttackCooldownTagDelegateHandle = InASC->RegisterGameplayTagEvent(
		CTags::Cooldown::WaveAttack,
		EGameplayTagEventType::NewOrRemoved
	).AddUObject(this, &UCPlayerWidget::HandleWaveAttackCooldownTagChanged);

	// 初始状态检查（如果初始化时正好在 CD 中）
	const int32 InitialTagCount = InASC->GetTagCount(CTags::Cooldown::WaveAttack);
	if (InitialTagCount > 0)
	{
		HandleWaveAttackCooldownTagChanged(CTags::Cooldown::WaveAttack, InitialTagCount);
	}
	else
	{
		BP_OnWaveAttackCooldownEnd();
	}
}

void UCPlayerWidget::RegisterAttributeWidget(UCAttributeWidget* InAttributeWidget)
{
	if (IsValid(InAttributeWidget))
	{
		RegisteredAttributeWidgets.AddUnique(InAttributeWidget);
		if (AbilitySystemComponent.IsValid())
		{
			InAttributeWidget->InitFromASC(AbilitySystemComponent.Get(), AvatarActor.Get());
		}
	}
}

ACPlayerCharacter* UCPlayerWidget::GetPlayerCharacter() const
{
	return Cast<ACPlayerCharacter>(AvatarActor.Get());
}

void UCPlayerWidget::HandleAttackModeChanged(int32 NewMode, int32 OldMode)
{
	BP_OnAttackModeChanged(NewMode, OldMode);
}

bool UCPlayerWidget::GetWaveAttackCooldown(float& OutTimeRemaining, float& OutDuration) const
{
	return GetCooldownByTag(CTags::Cooldown::WaveAttack, OutTimeRemaining, OutDuration);
}

bool UCPlayerWidget::GetCooldownByTag(FGameplayTag InCooldownTag, float& OutTimeRemaining, float& OutDuration) const
{
	OutTimeRemaining = 0.0f;
	OutDuration = 0.0f;

	if (!AbilitySystemComponent.IsValid() || !InCooldownTag.IsValid())
	{
		return false;
	}

	FGameplayEffectQuery const Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(InCooldownTag));
	TArray<TPair<float, float>> DurationAndTimeRemaining = AbilitySystemComponent->GetActiveEffectsTimeRemainingAndDuration(Query);

	if (DurationAndTimeRemaining.Num() > 0)
	{
		// 取最长的剩余冷却
		int32 BestIdx = 0;
		float LongestTime = DurationAndTimeRemaining[0].Key;
		for (int32 i = 1; i < DurationAndTimeRemaining.Num(); ++i)
		{
			if (DurationAndTimeRemaining[i].Key > LongestTime)
			{
				LongestTime = DurationAndTimeRemaining[i].Key;
				BestIdx = i;
			}
		}

		OutTimeRemaining = DurationAndTimeRemaining[BestIdx].Key;
		OutDuration = DurationAndTimeRemaining[BestIdx].Value;
		return OutTimeRemaining > 0.0f;
	}

	return false;
}

void UCPlayerWidget::HandleWaveAttackCooldownTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	UWorld* World = GetWorld();

	if (NewCount > 0)
	{
		// 进入冷却
		float TimeRemaining = 0.0f;
		float Duration = 0.0f;
		GetWaveAttackCooldown(TimeRemaining, Duration);

		BP_OnWaveAttackCooldownStart(Duration);

		// 立即触发一次更新
		const float Percent = (Duration > 0.0f) ? FMath::Clamp(TimeRemaining / Duration, 0.0f, 1.0f) : 0.0f;
		BP_OnWaveAttackCooldownUpdate(TimeRemaining, Duration, Percent);

		// 启动高频 Timer 刷新倒计时（约 30 FPS 刷新率）
		if (World)
		{
			World->GetTimerManager().ClearTimer(WaveAttackCooldownTimerHandle);
			World->GetTimerManager().SetTimer(
				WaveAttackCooldownTimerHandle,
				this,
				&UCPlayerWidget::UpdateWaveAttackCooldownTimer,
				0.033f,
				true
			);
		}
	}
	else
	{
		// 冷却结束
		if (World)
		{
			World->GetTimerManager().ClearTimer(WaveAttackCooldownTimerHandle);
		}

		BP_OnWaveAttackCooldownUpdate(0.0f, 0.0f, 0.0f);
		BP_OnWaveAttackCooldownEnd();
	}
}

void UCPlayerWidget::UpdateWaveAttackCooldownTimer()
{
	float TimeRemaining = 0.0f;
	float Duration = 0.0f;

	if (GetWaveAttackCooldown(TimeRemaining, Duration))
	{
		const float Percent = (Duration > 0.0f) ? FMath::Clamp(TimeRemaining / Duration, 0.0f, 1.0f) : 0.0f;
		BP_OnWaveAttackCooldownUpdate(TimeRemaining, Duration, Percent);
	}
	else
	{
		// CD 已走完但可能 Tag 还没同步移除的保护
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(WaveAttackCooldownTimerHandle);
		}
		BP_OnWaveAttackCooldownUpdate(0.0f, 0.0f, 0.0f);
		BP_OnWaveAttackCooldownEnd();
	}
}
