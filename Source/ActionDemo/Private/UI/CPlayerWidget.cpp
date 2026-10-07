// make by linshao

#include "UI/CPlayerWidget.h"
#include "UI/CAttributeWidget.h"
#include "UI/CBossGroupHealthBarWidget.h"
#include "UI/CBossHealthBarWidget.h"
#include "UI/CPotionCountWidget.h"
#include "AbilitySystemComponent.h"
#include "Character/CPlayerCharacter.h"
#include "Components/CCombatComponent.h"
#include "Components/PanelWidget.h"
#include "Blueprint/WidgetTree.h"
#include "GameFramework/Pawn.h"
#include "GameplayTags/Tags.h"
#include "Player/CPlayerState.h"
#include "TimerManager.h"

void UCPlayerWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// Boss 血条容器化：WBP_PlayerHUD 里仍摆着旧的单条自驱动血条，构造时原位换成编队容器
	SwapBossBarForGroupContainer();
}

void UCPlayerWidget::SwapBossBarForGroupContainer()
{
	if (!BossGroupBarClass || !WidgetTree)
	{
		return;
	}

	// 找树内旧的单条 Boss 血条（原 WBP_PlayerHUD 摆的那张 UCBossHealthBarWidget 实例）
	UCBossHealthBarWidget* OldBar = nullptr;
	TArray<UWidget*> AllWidgets;
	WidgetTree->GetAllWidgets(AllWidgets);
	for (UWidget* Widget : AllWidgets)
	{
		if ((OldBar = Cast<UCBossHealthBarWidget>(Widget)) != nullptr)
		{
			break;
		}
	}
	if (!OldBar)
	{
		return;
	}

	UPanelWidget* Parent = OldBar->GetParent();
	UPanelSlot* OldSlot = OldBar->Slot;
	if (!Parent || !OldSlot)
	{
		return;
	}
	const int32 OldIndex = Parent->GetChildIndex(OldBar);

	UCBossGroupHealthBarWidget* GroupBar = CreateWidget<UCBossGroupHealthBarWidget>(GetOwningPlayer(), BossGroupBarClass);
	if (!GroupBar)
	{
		UE_LOG(LogTemp, Error, TEXT("[CPlayerWidget] Boss 血条容器创建失败：%s"), *GetNameSafe(BossGroupBarClass));
		return;
	}

	// 原位替换：同槽位索引插入；同类型槽位则复制布局属性（锚点/对齐/尺寸等）
	Parent->RemoveChild(OldBar);
	Parent->InsertChildAt(OldIndex, GroupBar);
	if (GroupBar->Slot && GroupBar->Slot->GetClass() == OldSlot->GetClass())
	{
		for (TFieldIterator<FProperty> PropIt(OldSlot->GetClass()); PropIt; ++PropIt)
		{
			// Parent/Content 是 Instanced 指针，绝不能随布局复制带过去
			if (PropIt->HasAnyPropertyFlags(CPF_Transient | CPF_DuplicateTransient | CPF_SaveGame | CPF_PersistentInstance | CPF_InstancedReference))
			{
				continue;
			}
			PropIt->CopyCompleteValue_InContainer(GroupBar->Slot, PropIt->ContainerPtrToValuePtr<void>(OldSlot));
		}
	}

	// 旧单条移除后自驱动轮询随 NativeDestruct 停止；单机/PvP 下容器自身回落单条，行为不变
}

void UCPlayerWidget::NativeDestruct()
{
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

	// 2. 递归遍历所有 UCPotionCountWidget 子小部件并注入 PlayerState（药水数量显示）
	if (InAvatarActor)
	{
		if (const APawn* AvatarPawn = Cast<APawn>(InAvatarActor))
		{
			if (ACPlayerState* PlayerState = Cast<ACPlayerState>(AvatarPawn->GetPlayerState()))
			{
				if (WidgetTree)
				{
					WidgetTree->ForEachWidget([PlayerState](UWidget* ChildWidget)
					{
						if (UCPotionCountWidget* PotionWidget = Cast<UCPotionCountWidget>(ChildWidget))
						{
							PotionWidget->InitFromPlayerState(PlayerState);
						}
					});
				}
			}
		}
	}

	// 3. 绑定战斗组件的相关委托（如攻击模式改变）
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

	// 4. 注册 WaveAttack Cooldown Tag 监听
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
