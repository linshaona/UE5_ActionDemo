// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Character/CBaseCharacter.h"
#include "CBaseEnemyCharacter.generated.h"

UCLASS()
class ACTIONDEMO_API ACBaseEnemyCharacter : public ACBaseCharacter
{
	GENERATED_BODY()

public:
	
	ACBaseEnemyCharacter();
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual UAttributeSet* GetAttributeSet() const override;
	
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;
protected:
	
	virtual void BeginPlay() override;

public:
	
	virtual void Tick(float DeltaTime) override;

	
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	
private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;
	
	UPROPERTY()
	TObjectPtr<UAttributeSet> AttributeSet;
};
