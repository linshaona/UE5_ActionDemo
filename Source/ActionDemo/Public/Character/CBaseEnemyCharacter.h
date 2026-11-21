// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Character/CBaseCharacter.h"
#include "CBaseEnemyCharacter.generated.h"

class UCCombatComponent;
class UWidgetComponent;
class UCEnemyHealthBarWidget;
class UCThreatComponent;

UCLASS()
class ACTIONDEMO_API ACBaseEnemyCharacter : public ACBaseCharacter
{
	GENERATED_BODY()

public:

	ACBaseEnemyCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual UAttributeSet* GetAttributeSet() const override;

	UFUNCTION(BlueprintPure, Category = "Component")
	UCCombatComponent* GetCombatComponent() const { return CombatComp; }

	/** 威胁组件（伤害仇恨）：写入在伤害库、消费在 BT Service（Boss 开 bThreatTargetingEnabled） */
	UFUNCTION(BlueprintPure, Category = "Component")
	UCThreatComponent* GetThreatComponent() const { return ThreatComp; }

	/** 预置敌人待战开关：服务器权威；开启时冻结 AI/移动/技能/伤害，战斗开始后恢复 */
	void SetAwaitBattle(bool bNewAwaitBattle);

	UFUNCTION(BlueprintPure, Category = "Combat|Region")
	bool IsAwaitBattle() const { return bAwaitBattle; }

	/** 破韧倒地 AI 冻结开关（服务器权威，UCEnemyPoiseBreak 钩子驱动）：暂停/恢复 BT Brain + AI 移动。
	 *  与 SetAwaitBattle 状态位独立（待战冻结与破韧倒地互不覆盖），机制同款：StopLogic + MOVE_None；
	 *  恢复前置守卫：存活且不处于待战才重启 Brain（死亡边沿由 GA 兜底不复活 Brain） */
	void SetBrainPaused(bool bNewPaused);

	UFUNCTION(BlueprintPure, Category = "Combat|Knockdown")
	bool IsBrainPaused() const { return bBrainPaused; }

	/** 攻击硬直保护是否启用（Boss 伪霸体）：启用者攻击期间受击不打断，仅蒙太奇可打断窗口内可打断 */
	UFUNCTION(BlueprintPure, Category = "Combat")
	bool IsAttackHitArmorEnabled() const { return bAttackHitArmor; }

	/** Boss 显示名（HUD Boss 血条标题；在敌人蓝图类默认值中配置，实例级修改不复制故不开放实例编辑） */
	UFUNCTION(BlueprintPure, Category = "UI")
	FText GetBossDisplayName() const { return BossDisplayName; }

	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;
protected:

	virtual void BeginPlay() override;

public:

    virtual void Tick(float DeltaTime) override;
    virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

private:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GAS", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GAS", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAttributeSet> AttributeSet;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Component", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCCombatComponent> CombatComp;

	/** 威胁组件：记录来源伤害（指数衰减），Boss 目标选择的威胁档数据源 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Component", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCThreatComponent> ThreatComp;

	/** 头顶血条组件（WidgetClass 在各敌人蓝图中设为继承 UCEnemyHealthBarWidget 的 WBP；缺省为空则不显示） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UI", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UWidgetComponent> HealthBarWidget;

protected:
	/** 是否显示头顶血条组件（默认开；Boss 派生类默认关——血条走 HUD 底部的 UCBossHealthBarWidget）。
	 *  仅 BeginPlay 生效，不支持运行时开关（组件显隐切换会销毁/重建 Slate 包装） */
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	bool bShowOverheadHealthBar{true};

	/** Boss 显示名：HUD Boss 血条标题。放敌人身上而非 GameState——Boss 引用的来源按模式不同
	 *  （联机 GM 生成 / 单机关卡摆放），控件拿到引用后统一从敌人身上读名字 */
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	FText BossDisplayName = NSLOCTEXT("ActionDemo", "BossDefaultName", "Boss");

	/** 死亡后尸体留存时长（秒，服务端定时销毁；<=0 表示永久留存） */
	UPROPERTY(EditDefaultsOnly, Category = "Death")
	float CorpseLifeSpan{5.0f};

	/** 血条最大可见距离（cm）：超出完全隐藏，进入前最后 HealthBarFadeDistance 段线性淡出；0 = 不限距离常显 */
	UPROPERTY(EditDefaultsOnly, Category = "UI", meta = (ClampMin = "0.0"))
	float HealthBarVisibleDistance{2000.0f};

	/** 血条淡出窗口宽度（cm）：距离进入 VisibleDistance 前的这段窗口内透明度线性降到 0 */
	UPROPERTY(EditDefaultsOnly, Category = "UI", meta = (ClampMin = "1.0"))
	float HealthBarFadeDistance{400.0f};

	/** 攻击硬直保护（Boss 伪霸体）：true = 攻击期间（Attacking 类 tag 持有）受击不打断攻击——
	 *  伤害库跳过 CancelAbilities，受击蒙太奇（UpperBody 槽位）叠加在攻击动作上；仅当攻击蒙太奇
	 *  处于可打断窗口（UCInterruptibleWindow 赋予 Window.Interruptible，通常摆前摇段）内才可被打断
	 *  （= 取消攻击 + 受击表现的历史行为）。真击飞（进入击飞位移）与致死一击不受保护。
	 *  false = 受击即打断（历史行为）。Boss 派生类默认开；普通敌人/玩家默认关 */
	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	bool bAttackHitArmor{false};

	/** 血条显隐更新：距离淡出 + 遮挡判定（0.15s 节流）合并为单一 RenderOpacity 值。
	 *  隐藏一律走 SetRenderOpacity 而非组件 SetVisibility：屏幕空间控件组件每帧按组件可见性
	 *  增删屏幕层条目，SetVisibility(false) 会销毁 Slate 包装触发控件 NativeDestruct——血条
	 *  因此丢失 ASC 属性委托且不会自动重绑（NativeConstruct 不重触发），血条冻结不再更新。
	 *  WidgetComponent 默认材质带 DisableDepthTest（widget 恒绘制在最上层，隔墙可见），遮挡射线负责收口 */
	void UpdateHealthBarVisibility(float DeltaTime);

	/** 死亡清理：服务端定时销毁布娃娃尸体，防止越死越多 */
	virtual void OnDied() override;

private:
	/** 待战状态（服务器维护；ASC tag 负责复制与各端硬闸） */
	bool bAwaitBattle{false};

	/** 进入待战前的移动模式，避免恢复时把普通敌人固定成 MOVE_None */
	TEnumAsByte<EMovementMode> PreAwaitMovementMode{MOVE_Walking};

	/** 破韧倒地 AI 冻结状态（SetBrainPaused 维护，服务器权威） */
	bool bBrainPaused{false};

	/** 破韧冻结前的移动模式（与 PreAwaitMovementMode 独立，两套冻结互不覆盖） */
	TEnumAsByte<EMovementMode> PreBrainPauseMovementMode{MOVE_Walking};

	/** 遮挡判定节流累加器 */
	float OcclusionTraceElapsed{0.0f};

	/** 遮挡判定当前态 */
	bool bBarOccluded{false};

	/** BeginPlay 缓存的血条 UserWidget：距离淡出/遮挡隐藏走 SetRenderOpacity；widget 类不匹配时为空 */
	TObjectPtr<UCEnemyHealthBarWidget> CachedHealthBarWidget;
};
