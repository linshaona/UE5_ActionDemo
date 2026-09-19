// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CEnemyHealthBarWidget.generated.h"

class ACBaseEnemyCharacter;
class UAbilitySystemComponent;
class UProgressBar;
class UTextBlock;
struct FOnAttributeChangeData;

/**
 * 敌人头顶血条控件 (Enemy Overhead Health Bar)
 *
 * 由 ACBaseEnemyCharacter 的 HealthBarWidget 组件创建，宿主在 BeginPlay 推送调用 InitFromEnemy
 * （UMG 无 WidgetComponent→Owner 反查 API）：
 * 1. 通过宿主拿到 ASC，绑定 Health / MaxHealth 属性变化委托，实时刷新血量显示。
 * 2. 子类 WBP 只需按名摆放可选控件：ProgressBar 命名 "HealthBar"、TextBlock 命名 "HealthText"，
 *    缺省控件则跳过对应显示，WBP 只负责样式。
 * 3. 血量归零/死亡自动隐藏整条血条，复活回血后自动恢复显示。
 */
UCLASS(Abstract)
class ACTIONDEMO_API UCEnemyHealthBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 宿主敌人 BeginPlay 推送初始化：绑定血量属性委托并立即刷新一次 */
	void InitFromEnemy(ACBaseEnemyCharacter* Enemy);

protected:
	virtual void NativeDestruct() override;

	/** 血量属性变化回调 */
	void OnHealthChanged(const FOnAttributeChangeData& Data);

	/** 最大血量属性变化回调 */
	void OnMaxHealthChanged(const FOnAttributeChangeData& Data);

	/** 按当前 Health/MaxHealth 刷新控件显示与死亡隐藏 */
	void RefreshDisplay();

	/** 按当前 Health/MaxHealth 计算血量百分比 (0~1，无 ASC 或 Max<=0 返回 0) */
	UFUNCTION(BlueprintPure, Category = "EnemyHealthBar")
	float GetHealthPercent() const;

	// -------------------------------------------------------------
	// 可选绑定控件（子类 WBP 按名摆放即可自动绑定，缺省则跳过对应显示）
	// -------------------------------------------------------------
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> HealthBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> HealthText;

	/** 血量归零（死亡）时是否自动隐藏整条血条 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "EnemyHealthBar")
	bool bHideWhenDead = true;

private:
	/** 绑定血量属性委托到指定 ASC（重复绑定同一 ASC 会跳过；换 ASC 先解绑） */
	void BindToASC(UAbilitySystemComponent* ASC);

	/** 解除已绑定的属性委托 */
	void UnbindFromASC();

	TWeakObjectPtr<ACBaseEnemyCharacter> OwnerEnemy;
	TWeakObjectPtr<UAbilitySystemComponent> BoundASC;
	FDelegateHandle HealthChangedHandle;
	FDelegateHandle MaxHealthChangedHandle;
};
