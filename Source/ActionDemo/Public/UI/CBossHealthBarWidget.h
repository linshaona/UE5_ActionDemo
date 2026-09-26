// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "UI/CEnemyHealthBarWidget.h"
#include "CBossHealthBarWidget.generated.h"

class UTextBlock;
class UAbilitySystemComponent;

/**
 * 目标血条 HUD 控件（嵌在 WBP_PlayerHUD 底部；一张条三种模式通用，区别于头顶血条 UCEnemyHealthBarWidget）
 *
 * 头顶血条由 WidgetComponent 宿主推送初始化；本控件没有宿主，自驱动解析"当前目标"（0.5s 轮询）：
 * 1. PvP：对局中除自己外的第一个玩家（对手）——绑其 PlayerState 的 ASC，名字取 GetPlayerName（与头顶名牌同源）
 * 2. Coop（联机）：ACGameState::GetBossEnemy（GM 生成 Boss 时登记并复制）——绑敌人 ASC，名字取 BossDisplayName
 * 3. 单机 / 未登记：扫描场上 ACBossEnemy 子类（单机 Boss BP 需从 ACBossEnemy 派生）
 *
 * 敌人走父类 InitFromEnemy、玩家走 InitFromASC（血量委托绑定/死亡自动隐藏全部复用），
 * 换绑判定键为当前 ASC。WBP 结构（按名摆放，缺省控件跳过对应显示）：ProgressBar "HealthBar"
 * （父类契约）、TextBlock "BossNameText"、可选 "HealthText"。显隐全部由 C++ 驱动：
 * 无目标/死亡整块 Collapsed，蓝图无需判模式或判空。
 */
UCLASS()
class ACTIONDEMO_API UCBossHealthBarWidget : public UCEnemyHealthBarWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

protected:
	/** 轮询回调（0.5s）：解析当前目标，驱动 绑定/名字/显隐/蓝图事件 */
	UFUNCTION()
	void ResolveTargetTick();

	/** 解析当前目标：PvP 对手 → GS 登记的 Boss → 场上 ACBossEnemy 扫描（找到返回 true 并填充出参） */
	bool ResolveTarget(UAbilitySystemComponent*& OutTargetASC, FText& OutTargetName, AActor*& OutTargetActor) const;

	/** 蓝图事件：绑定到新目标（可用于入场动画；换绑目标会再次触发）。
	 *  Target 为目标 Actor：Boss/对手 Pawn；对手 Pawn 未生成时为对手 PlayerState */
	UFUNCTION(BlueprintImplementableEvent, Category = "BossHealthBar", meta = (DisplayName = "On Target Bound"))
	void BP_OnTargetBound(AActor* Target, const FText& TargetName);

	/** 蓝图事件：目标丢失（对手离开/Boss 尸体销毁后场上无目标），可用于退场动画 */
	UFUNCTION(BlueprintImplementableEvent, Category = "BossHealthBar", meta = (DisplayName = "On Target Released"))
	void BP_OnTargetReleased();

	// -------------------------------------------------------------
	// 可选绑定控件（子类 WBP 按名摆放即可自动绑定，缺省则跳过对应显示）
	// -------------------------------------------------------------
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> BossNameText;

private:
	/** 当前绑定的目标 ASC（敌人与玩家通用的换绑判定键） */
	TWeakObjectPtr<UAbilitySystemComponent> CurrentTargetASC;

	/** 是否已绑定过目标（绑定成功即置位；用于首次失引时触发 Released） */
	bool bHasTarget = false;

	FTimerHandle TargetResolveTimerHandle;
};
