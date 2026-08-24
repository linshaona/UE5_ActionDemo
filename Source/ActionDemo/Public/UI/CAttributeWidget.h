// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "Blueprint/UserWidget.h"
#include "GameplayEffectTypes.h"
#include "CAttributeWidget.generated.h"

class UAbilitySystemComponent;
class UProgressBar;

/**
 * 通用属性条/数值反馈小部件
 * 可在 UMG 中指定 Attribute 和 MaxAttribute，挂载到任意角色或主 HUD 自动监听
 */
UCLASS()
class ACTIONDEMO_API UCAttributeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeDestruct() override;

	/** 当前要监听并显示的属性（例如 Health, Stamina, ChargeEnergy） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attributes")
	FGameplayAttribute Attribute;

	/** 最大值属性（例如 MaxHealth, MaxStamina, MaxChargeEnergy） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attributes")
	FGameplayAttribute MaxAttribute;

	/** 初始化并绑定到指定的 ASC */
	UFUNCTION(BlueprintCallable, Category = "Attributes")
	virtual void InitFromASC(UAbilitySystemComponent* InASC, AActor* InAvatarActor = nullptr);

	/** 辅助更新进度条百分比 [0.0, 1.0] */
	UFUNCTION(BlueprintCallable, Category = "Attributes")
	void SetBarUpdatePercent(const float NewValue, const float NewMaxValue, UProgressBar* ProgressBar);

	/** 获取当前百分比 [0.0, 1.0] */
	UFUNCTION(BlueprintPure, Category = "Attributes")
	float GetAttributePercent() const;

	/** 获取当前属性值 */
	UFUNCTION(BlueprintPure, Category = "Attributes")
	float GetCurrentValue() const { return CurrentAttributeValue; }

	/** 获取最大属性值 */
	UFUNCTION(BlueprintPure, Category = "Attributes")
	float GetCurrentMaxValue() const { return CurrentMaxAttributeValue; }

	/** 属性匹配判断 */
	UFUNCTION(BlueprintPure, Category = "Attributes")
	bool MatchesAttribute(const FGameplayAttribute& InAttribute) const;

protected:
	/** 蓝图事件：当属性值或最大值发生变化时触发（用于在蓝图中更新 UI、播放动画等） */
	UFUNCTION(BlueprintImplementableEvent, Category = "Attributes", meta = (DisplayName = "On Attribute Change"))
	void BP_OnAttributeChange(float NewValue, float NewMaxValue, float OldValue);

	/** 属性变更底层回调 */
	virtual void OnCurrentAttributeChanged(const FOnAttributeChangeData& Data);
	virtual void OnMaxAttributeChanged(const FOnAttributeChangeData& Data);

	/** 清理委托绑定 */
	void ClearAttributeDelegates();

protected:
	UPROPERTY(BlueprintReadOnly, Category = "Attributes")
	TWeakObjectPtr<AActor> AvatarActor;

	UPROPERTY(BlueprintReadOnly, Category = "Attributes")
	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(BlueprintReadOnly, Category = "Attributes")
	float CurrentAttributeValue = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Attributes")
	float CurrentMaxAttributeValue = 1.0f;

private:
	FDelegateHandle AttributeChangeDelegateHandle;
	FDelegateHandle MaxAttributeChangeDelegateHandle;
};
