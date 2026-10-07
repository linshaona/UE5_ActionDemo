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
 * 两种工作方式：
 * 1. 自驱动（默认/单独使用）：0.5s 轮询解析"当前目标"——
 *    PvP 对手 → GS 登记的 Boss（兼容单条）→ 单机场上 ACBossEnemy 扫描
 * 2. 容器推送（UCBossGroupHealthBarWidget 管理多 Boss 编队，一 Boss 一条）：
 *    SetExternalTarget 推送目标，跳过自解析轮询；ClearExternalTarget 退出推送回到自驱动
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

	/** 容器推送目标（多 Boss 编队一 Boss 一条）：立即绑定并显示，此后跳过 0.5s 自解析轮询 */
	void SetExternalTarget(ACBaseEnemyCharacter* Target);

	/** 退出容器推送：清当前绑定与显示，回到自解析轮询（容器把条目转回落单条时调用） */
	void ClearExternalTarget();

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

	/** 容器推送模式（SetExternalTarget 置位）：ResolveTargetTick 跳过自解析，条目增删由容器负责 */
	bool bExternalTarget = false;

	FTimerHandle TargetResolveTimerHandle;
};
