// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "AttributeSet.h"
#include "Damage/CDamageTypes.h"
#include "GameFramework/Character.h"
#include "CBaseCharacter.generated.h"

struct FOnAttributeChangeData;
class UGameplayEffect;
class UGameplayAbility;
class UAbilitySystemComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FASCInitialized,UAbilitySystemComponent*,ASC,UAttributeSet*,AS);
UCLASS()
class ACTIONDEMO_API ACBaseCharacter : public ACharacter,public IAbilitySystemInterface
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
protected:

	virtual void BeginPlay() override;
	
	void GiveStartupAbilities();
	void InitializeAttributes() const; 
	
	void OnHealthChanged(const FOnAttributeChangeData& AttributeChangeData);

	/** 将 OnHealthChanged 绑定到 ASC 的 Health 属性变化委托上（在 InitAbilityActorInfo 之后调用） */
	void BindHealthChangeListener();
	
	
private:
	// 存活标记：出生即视为存活（死亡时由 OnHealthChanged 置 false）。
	// 输入层守卫依赖该标记，初始必须为 true，防止属性初始化前的窗口期误拦输入
	UPROPERTY(ReplicatedUsing = OnRep_Alive)
	bool bAlive{true};
	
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

	/** 开启布娃娃物理并关闭胶囊体碰撞（死亡表现，各端可本地调用，由死亡 GameplayCue 触发） */
	void EnableRagdollPhysics();
	
protected:
	

//NetWork relate

	
	
	
	UFUNCTION()
	void OnRep_Alive();
};
