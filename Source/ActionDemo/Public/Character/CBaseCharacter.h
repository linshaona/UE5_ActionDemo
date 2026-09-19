// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "AttributeSet.h"
#include "Damage/CDamageTypes.h"
#include "GameFramework/Character.h"
#include "Interfaces/CLockOnTargetInterface.h"
#include "CBaseCharacter.generated.h"

struct FOnAttributeChangeData;
class UGameplayEffect;
class UGameplayAbility;
class UAbilitySystemComponent;
class UWidgetComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FASCInitialized,UAbilitySystemComponent*,ASC,UAttributeSet*,AS);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLaunchStateChanged, bool, bLaunched);
UCLASS()
class ACTIONDEMO_API ACBaseCharacter : public ACharacter,public IAbilitySystemInterface, public ICLockOnTargetInterface
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	//ACBaseCharacter();

	ACBaseCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;	
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	
	UPROPERTY(BlueprintAssignable)
	FASCInitialized OnASCInitialized;

	/** 击飞状态变化广播（服务端置位/落地清除与客户端 OnRep 各触发一次，供表现层/动画层响应） */
	UPROPERTY(BlueprintAssignable)
	FOnLaunchStateChanged OnLaunchStateChanged;
protected:

	virtual void BeginPlay() override;
	virtual void PostInitializeComponents() override;

	/** 服务端重放初始化属性 GE（复活等场景）：GE 修改的属性才会复制到各端 */
	void ApplyInitializeAttributesEffect();
	
	void GiveStartupAbilities();
	void InitializeAttributes() const; 
	
	void OnHealthChanged(const FOnAttributeChangeData& AttributeChangeData);

	/** 血量归零瞬间的本地钩子（服务端与各客户端各触发一次）：供子类做死亡清理/表现 */
	virtual void OnDied() {}

	/** 将 OnHealthChanged 绑定到 ASC 的 Health 属性变化委托上（在 InitAbilityActorInfo 之后调用） */
	void BindHealthChangeListener();
	
	
private:
	// 存活标记：出生即视为存活（死亡时由 OnHealthChanged 置 false）。
	// 输入层守卫依赖该标记，初始必须为 true，防止属性初始化前的窗口期误拦输入
	UPROPERTY(ReplicatedUsing = OnRep_Alive)
	bool bAlive{true};

	/** 击飞状态：由 ApplyKnockback 置位，落地(Landed)或死亡边沿解除；受击表现层据此静默受击蒙太奇 */
	UPROPERTY(ReplicatedUsing = OnRep_IsBeingLaunched)
	bool bIsBeingLaunched{false};

	/** 统一状态翻转入口：跳过重复值并广播 OnLaunchStateChanged */
	void SetBeingLaunched(bool bNewLaunched);

	/** 锁定标记（Screen 空间跟随头顶，默认隐藏；WidgetClass 可在各角色蓝图中换成 WBP 子类） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UI", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UWidgetComponent> LockOnWidget;

	/** Mesh 的标准相对变换（PostInitializeComponents 时捕获 authored 姿态）。复活恢复用它而非死亡时保存的值：
	 *  死亡时保存的值可能是旧值/世界坐标（重复死亡、复活早于布娃娃定时器等竞态），套用会把 Mesh 顶到半空 */
	FTransform MeshCanonicalRelativeTransform;

	UPROPERTY(EditDefaultsOnly,Category = "Abilities")
	TArray<TSubclassOf<UGameplayAbility>> StartupAbilities;
	
	UPROPERTY(EditDefaultsOnly,Category = "Effects")
	TSubclassOf<UGameplayEffect> InitializeAttributesEffect;
	
	UPROPERTY(EditDefaultsOnly,Category = "Effects")
	TSubclassOf<UGameplayEffect> ResetAttributesEffect;
	
public:
	bool GetAlive() const {return bAlive;} ;
	void SetAlive(const bool&Value){bAlive=Value;}
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual UAttributeSet* GetAttributeSet() const {return nullptr;};

	/** 获取锁定标记组件（各角色蓝图可调整位置与 WidgetClass） */
	UFUNCTION(BlueprintPure, Category="LockOn")
	UWidgetComponent* GetLockOnWidget() const { return LockOnWidget; }

	//~ ICLockOnTargetInterface：锁定标记显隐（仅锁定者本地调用，标记本身各客户端独立显示）
	virtual void SetLockOnWidgetVisible(bool bVisible) override;
	virtual bool IsLockOnWidgetVisible() const override;

	/** 开启布娃娃物理并关闭胶囊体碰撞（死亡表现，各端可本地调用，由死亡 GameplayCue 触发） */
	void EnableRagdollPhysics();

	/** 从布娃娃恢复：还原碰撞/动画/移动状态与死亡前姿态（原地复活用，配合起身蒙太奇） */
	void RecoverFromRagdoll();

	/** 击飞状态查询（浮空期间受击表现层跳过受击蒙太奇，避免顶掉位移表现） */
	UFUNCTION(BlueprintPure, Category="Combat|Launch")
	bool IsBeingLaunched() const { return bIsBeingLaunched; }

	/** 服务端置位击飞状态（UCCombatDamageLibrary::ApplyKnockback 调用；死亡目标忽略） */
	void BeginLaunchState();

	/** 击飞落地（服务端与拥有者客户端各触发一次）：削减残余水平速度并解除状态 */
	virtual void Landed(const FHitResult& Hit) override;
	
protected:
	

//NetWork relate

	
	
	
	UFUNCTION()
	void OnRep_Alive();

	UFUNCTION()
	void OnRep_IsBeingLaunched();
};
