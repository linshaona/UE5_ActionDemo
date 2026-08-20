// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "CCombatComponent.generated.h"

class UAbilitySystemComponent;
class ACharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAttackModeChanged, int32, NewMode, int32, OldMode);

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UCCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// Sets default values for this component's properties
	UCCombatComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	// Called when the game starts
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;

	// AbilitySystemComponent 获取辅助函数
	UFUNCTION(BlueprintPure, Category = "Combat|GAS")
	UAbilitySystemComponent* GetAbilitySystemComponent() const;

	// -------------------------------------------------------------
	// 攻击模式 / 架势系统 (Attack Mode)
	// -------------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "Combat|Mode")
	void SwitchAttackMode(int32 NewMode);

	UFUNCTION(BlueprintCallable, Category = "Combat|Mode")
	void AddAttackMode();

	UFUNCTION(BlueprintCallable, Category = "Combat|Mode")
	void SubAttackMode();

	UFUNCTION(BlueprintPure, Category = "Combat|Mode")
	int32 GetCurAtkMode() const { return CurAtkMode; }

	void InitAttackMode();

	UPROPERTY(BlueprintAssignable, Category = "Combat|Mode")
	FOnAttackModeChanged OnAttackModeChanged;

	// -------------------------------------------------------------
	// 战斗技能决议与触发 (Combat Ability Actions)
	// -------------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "Combat|Abilities")
	void NormalAttack();
	UFUNCTION(BlueprintCallable, Category = "Combat|Abilities")
	void HeavyAttack();
	UFUNCTION(BlueprintCallable, Category = "Combat|Abilities")
	void HeavyAttackEnd();

	UFUNCTION(BlueprintCallable, Category = "Combat|Abilities")
	void DoDodge();

	// -------------------------------------------------------------
	// 预输入管理 (PreInput)
	// -------------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "Combat|PreInput")
	void SetCanPreInput(bool bEnable) { bCanPreInput = bEnable; }

	UFUNCTION(BlueprintPure, Category = "Combat|PreInput")
	bool GetCanPreInput() const { return bCanPreInput; }

	UFUNCTION(BlueprintCallable, Category = "Combat|PreInput")
	void SetPreInputTag(const FGameplayTag& InTag) { PreInputTag = InTag; }

	UFUNCTION(BlueprintPure, Category = "Combat|PreInput")
	FGameplayTag GetPreInputTag() const { return PreInputTag; }

	UFUNCTION(BlueprintCallable, Category = "Combat|PreInput")
	void ClearPreInput();

	UFUNCTION(BlueprintCallable, Category = "Combat|PreInput")
	bool TryConsumePreInput();

protected:
	// 网络同步与 RPC
	UFUNCTION(Server, Reliable)
	void ServerSwitchAttackMode(int32 NewMode);

	UFUNCTION()
	void OnRep_CurAtkMode(int32 OldMode);

protected:
	UPROPERTY(ReplicatedUsing = OnRep_CurAtkMode, BlueprintReadOnly, Category = "Combat|Mode")
	int32 CurAtkMode = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Mode")
	int32 ModeCnt = 2;

	UPROPERTY(VisibleAnywhere, Category = "Combat|PreInput")
	bool bCanPreInput = false;

	UPROPERTY(VisibleAnywhere, Category = "Combat|PreInput")
	FGameplayTag PreInputTag{};
};
