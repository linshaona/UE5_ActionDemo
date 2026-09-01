// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Character/CBaseCharacter.h"
#include "CBaseEnemyCharacter.generated.h"

class UCCombatComponent;

UCLASS()
class ACTIONDEMO_API ACBaseEnemyCharacter : public ACBaseCharacter
{
	GENERATED_BODY()

public:

	ACBaseEnemyCharacter();
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual UAttributeSet* GetAttributeSet() const override;

	UFUNCTION(BlueprintPure, Category = "Component")
	UCCombatComponent* GetCombatComponent() const { return CombatComp; }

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

protected:
	/** 死亡后尸体留存时长（秒，服务端定时销毁；<=0 表示永久留存） */
	UPROPERTY(EditDefaultsOnly, Category = "Death")
	float CorpseLifeSpan{5.0f};

	/** 死亡清理：服务端定时销毁布娃娃尸体，防止越死越多 */
	virtual void OnDied() override;
};
