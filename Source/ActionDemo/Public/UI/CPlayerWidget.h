// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"
#include "CPlayerWidget.generated.h"

class UAbilitySystemComponent;
class ACPlayerCharacter;
class UCAttributeWidget;
class UCMatchResultWidget;

/**
 * 玩家主 HUD 管理小部件
 * 自动识别并初始化内部所有的 UCAttributeWidget 子控件，并提供通用状态监听接口（攻击模式、技能冷却等）
 */
UCLASS()
class ACTIONDEMO_API UCPlayerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** 初始化主 Widget（自动为自身及所有已嵌入的 AttributeWidget 注入 ASC） */
	UFUNCTION(BlueprintCallable, Category = "UI")
	virtual void InitializePlayerWidget(UAbilitySystemComponent* InASC, AActor* InAvatarActor = nullptr);

	/** 手动注册并初始化单个 AttributeWidget（适用于动态生成的小部件） */
	UFUNCTION(BlueprintCallable, Category = "UI")
	void RegisterAttributeWidget(UCAttributeWidget* InAttributeWidget);

	/** 获取关联的角色 */
	UFUNCTION(BlueprintPure, Category = "UI")
	ACPlayerCharacter* GetPlayerCharacter() const;

	/** 获取关联的 ASC */
	UFUNCTION(BlueprintPure, Category = "UI")
	UAbilitySystemComponent* GetAbilitySystemComponent() const { return AbilitySystemComponent.Get(); }

	// -------------------------------------------------------------------
	// 技能冷却 (Cooldown) 查询接口
	// -------------------------------------------------------------------

	/** 获取 WaveAttack 剑气连段的当前 CD 剩余时间与总冷却时长 */
	UFUNCTION(BlueprintPure, Category = "UI|Cooldown")
	bool GetWaveAttackCooldown(float& OutTimeRemaining, float& OutDuration) const;

	/** 通用：根据 GameplayTag 查询冷却剩余时间与总时长 */
	UFUNCTION(BlueprintPure, Category = "UI|Cooldown")
	bool GetCooldownByTag(FGameplayTag InCooldownTag, float& OutTimeRemaining, float& OutDuration) const;

protected:
	/** 蓝图事件：当整个 UI 初始化完毕时调用（可在蓝图做初始展示逻辑） */
	UFUNCTION(BlueprintImplementableEvent, Category = "UI", meta = (DisplayName = "On Player Widget Initialized"))
	void BP_OnPlayerWidgetInitialized(ACPlayerCharacter* PlayerCharacter);

	/** 蓝图事件：架势/攻击模式切换 */
	UFUNCTION(BlueprintImplementableEvent, Category = "UI", meta = (DisplayName = "On Attack Mode Changed"))
	void BP_OnAttackModeChanged(int32 NewMode, int32 OldMode);

	// -------------------------------------------------------------------
	// 技能冷却 (Cooldown) 蓝图事件响应
	// -------------------------------------------------------------------

	/** 蓝图事件：WaveAttack 进入冷却（附带总 CD 时长） */
	UFUNCTION(BlueprintImplementableEvent, Category = "UI|Cooldown", meta = (DisplayName = "On Wave Attack Cooldown Start"))
	void BP_OnWaveAttackCooldownStart(float TotalDuration);

	/** 蓝图事件：WaveAttack 冷却倒计时刷新（Progress 范围 0.0~1.0，便于直接连给 ProgressBar） */
	UFUNCTION(BlueprintImplementableEvent, Category = "UI|Cooldown", meta = (DisplayName = "On Wave Attack Cooldown Update"))
	void BP_OnWaveAttackCooldownUpdate(float TimeRemaining, float TotalDuration, float CooldownPercent);

	/** 蓝图事件：WaveAttack 冷却结束（可触发就绪特效/声音） */
	UFUNCTION(BlueprintImplementableEvent, Category = "UI|Cooldown", meta = (DisplayName = "On Wave Attack Cooldown End"))
	void BP_OnWaveAttackCooldownEnd();

	UFUNCTION()
	void HandleAttackModeChanged(int32 NewMode, int32 OldMode);

	/** 处理 WaveAttack CD Tag 变更 */
	void HandleWaveAttackCooldownTagChanged(const FGameplayTag Tag, int32 NewCount);

	/** CD 倒计时每帧/定时器 Tick 回调 */
	void UpdateWaveAttackCooldownTimer();

protected:
	UPROPERTY(BlueprintReadOnly, Category = "UI")
	TWeakObjectPtr<AActor> AvatarActor;

	UPROPERTY(BlueprintReadOnly, Category = "UI")
	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(BlueprintReadOnly, Category = "UI")
	TArray<TObjectPtr<UCAttributeWidget>> RegisteredAttributeWidgets;

	/** 对局结算控件类（WBP_PlayerHUD 类默认值中配置为 WBP_MatchResult）：Construct 时创建并叠加到 HUD 之上，显隐由结算控件自己跟随对局阶段管理；未配置则无结算 UI */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UCMatchResultWidget> ResultWidgetClass;

	/** 已创建的结算控件实例（挂在 GameViewport，随本 HUD 析构移除） */
	UPROPERTY()
	TObjectPtr<UCMatchResultWidget> MatchResultWidget;

private:
	/** 冷却标签监听句柄 */
	FDelegateHandle WaveAttackCooldownTagDelegateHandle;

	/** 冷却倒计时刷新定时器 */
	FTimerHandle WaveAttackCooldownTimerHandle;
};
