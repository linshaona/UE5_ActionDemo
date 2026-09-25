// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "CCharacterMovementComponent.generated.h"

// ----------------------------------------------------------------------------------
// 1. 自定义 SavedMove：负责每帧移动记录与压缩标志 (网络预测)
// ----------------------------------------------------------------------------------

class FSavedMove_ActionDemo : public FSavedMove_Character
{
public:
	typedef FSavedMove_Character Super;

	virtual void Clear() override;
	virtual uint8 GetCompressedFlags() const override;
	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* Character, float MaxDelta) const override;
	virtual void SetMoveFor(ACharacter* Character, float InDeltaTime, FVector const& NewAccel, class FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(class ACharacter* Character) override;

	uint8 bSavedWantsToSprint : 1;
	uint8 bSavedWantsToWalk : 1;
};

// ----------------------------------------------------------------------------------
// 2. 自定义客户端预测数据池
// ----------------------------------------------------------------------------------
class FNetworkPredictionData_Client_ActionDemo : public FNetworkPredictionData_Client_Character
{
public:
	typedef FNetworkPredictionData_Client_Character Super;

	FNetworkPredictionData_Client_ActionDemo(const UCharacterMovementComponent& ClientMovement)
		: Super(ClientMovement)
	{
	}

	virtual FSavedMovePtr AllocateNewMove() override;
};



// ----------------------------------------------------------------------------------
// 3. 自定义 Movement Component
// ----------------------------------------------------------------------------------
UCLASS(Blueprintable, BlueprintType, ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
//UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UCCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

	friend class FSavedMove_ActionDemo;

public:
	// Sets default values for this component's properties
	UCCharacterMovementComponent();

protected:
	// Called when the game starts
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;

	
	
	UFUNCTION(BlueprintCallable, Category = "Movement")
	void SetWantsToSprint(const bool Value) { bWantsToSprint = Value; }
	

	UFUNCTION(BlueprintPure, Category = "Movement")
	bool IsSprinting() const { return bWantsToSprint; }

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void SetWantsToWalk(const bool Value) { bWantsToWalk = Value; }

	UFUNCTION(BlueprintPure, Category = "Movement")
	bool IsWalkMode() const { return bWantsToWalk; }

	virtual float GetMaxSpeed() const override;
	float GetTargetMaxSpeed() const;

	// 网络预测接口
	virtual class FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void SetLockedMovement(const bool Value);

	UFUNCTION(BlueprintPure, Category = "Movement")
	bool IsLockedMovement() const { return bIsLocked; }

	void UpdateRotationMode();

protected:
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Movement")
	uint8 bWantsToSprint : 1;

	// 行走模式开关（IA_Walk 按下进入/再按退出）：仅影响 GetTargetMaxSpeed，冲刺优先级更高
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Movement")
	uint8 bWantsToWalk : 1;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Movement")
	uint8 bIsLocked : 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement Settings")
	float WalkSpeed = 500.f;

	// 行走模式（IA_Walk 切换）下的移动速度
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement Settings")
	float WalkModeSpeed = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement Settings")
	float SprintSpeed = 700.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement Settings")
	float SpeedInterpSpeed = 4.f; // 插值速度，越大越快
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement Settings")
	float TurnRotationRate = 270.0f;

	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual void OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity) override;
};
