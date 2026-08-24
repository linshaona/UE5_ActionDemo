// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CPlayerWidget.generated.h"

class UAbilitySystemComponent;
class ACPlayerCharacter;
class UCAttributeWidget;

/**
 * 玩家主 HUD 管理小部件
 * 自动识别并初始化内部所有的 UCAttributeWidget 子控件，并提供通用状态监听接口
 */
UCLASS()
class ACTIONDEMO_API UCPlayerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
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

protected:
	/** 蓝图事件：当整个 UI 初始化完毕时调用（可在蓝图做初始展示逻辑） */
	UFUNCTION(BlueprintImplementableEvent, Category = "UI", meta = (DisplayName = "On Player Widget Initialized"))
	void BP_OnPlayerWidgetInitialized(ACPlayerCharacter* PlayerCharacter);

	/** 蓝图事件：架势/攻击模式切换 */
	UFUNCTION(BlueprintImplementableEvent, Category = "UI", meta = (DisplayName = "On Attack Mode Changed"))
	void BP_OnAttackModeChanged(int32 NewMode, int32 OldMode);

	UFUNCTION()
	void HandleAttackModeChanged(int32 NewMode, int32 OldMode);

protected:
	UPROPERTY(BlueprintReadOnly, Category = "UI")
	TWeakObjectPtr<AActor> AvatarActor;

	UPROPERTY(BlueprintReadOnly, Category = "UI")
	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(BlueprintReadOnly, Category = "UI")
	TArray<TObjectPtr<UCAttributeWidget>> RegisteredAttributeWidgets;
};
