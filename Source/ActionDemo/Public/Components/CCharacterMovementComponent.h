// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "CCharacterMovementComponent.generated.h"

struct FOverlapResult;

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

	// [KnockupDiag] 垂直飞排查：CalcVelocity 覆写在滞空水平速度单帧骤降时打印现场（判定是动画根运动/
	// 根运动源覆盖/输入clamp/刹车哪个分支吃掉水平分量）；GetKnockupDiag 供击飞 Tick 采样附加状态摘要
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
	FString GetKnockupDiag() const;

	// 击飞滞空期剥离蒙太奇动画根运动：击飞蒙太奇 End 段序列带根运动（落地表现需要），引擎按
	// "任一段有序列开根运动→整条蒙太奇成为根运动提供者"处理，滞空中 Start/Loop 段每帧提取出
	// 恒等位移，经 ConstrainAnimRootMotionVelocity 替换水平速度（Z 保留重力）——抛物线退化成直上直下。
	// 此处在动画姿态 Tick 后清空本帧提取结果，击飞轨迹回归纯物理；落地解除击飞态后 End 段根运动照常驱动
	virtual void TickCharacterPose(float DeltaTime) override;

	// 网络预测接口
	virtual class FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void SetLockedMovement(const bool Value);

	UFUNCTION(BlueprintPure, Category = "Movement")
	bool IsLockedMovement() const { return bIsLocked; }

	void UpdateRotationMode();

	void BeginDodgePawnCollisionOverride();
	void EndDodgePawnCollisionOverride();

private:
	virtual bool MoveUpdatedComponentImpl(const FVector& Delta, const FQuat& NewRotation, bool bSweep,
		FHitResult* OutHit, ETeleportType Teleport) override;
	void RestoreDodgePawnCollisionWhenClear(TArray<FOverlapResult>* BlockingPawns = nullptr);

	TOptional<ECollisionResponse> SavedDodgePawnResponse;
	bool bDodgePawnCollisionOverrideActive = false;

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
	float WalkModeSpeed = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement Settings")
	float SprintSpeed = 700.f;

	// 喝药减速速度（喝药蒙太奇期间）：GetTargetMaxSpeed 里优先级高于冲刺——喝药时按冲刺不加速
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement Settings")
	float DrinkSpeed = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement Settings")
	float SpeedInterpSpeed = 4.f; // 插值速度，越大越快
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement Settings")
	float TurnRotationRate = 540.0f;

	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual void OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity) override;
};
