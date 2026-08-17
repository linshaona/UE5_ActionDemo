// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "CBaseCharacter.h"
#include "Components/CCharacterMovementComponent.h"
#include "Components/CLockedTargetComponent.h"
#include "CPlayerCharacter.generated.h"

struct FInputActionInstance;
class USpringArmComponent;
class UCameraComponent;
class UInputAction;
struct FInputActionValue;
class UAnimMontage;

UCLASS()
class ACTIONDEMO_API ACPlayerCharacter : public ACBaseCharacter
{
	GENERATED_BODY()

public:
	ACPlayerCharacter(const FObjectInitializer& ObjectInitializer);

	virtual UAttributeSet* GetAttributeSet() const override;
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TObjectPtr<UCCharacterMovementComponent> MyMovementComponent;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;

protected:
	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> MouseLookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> DodgeOrSprintAction;

	// Gamepad
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> DodgeAction;

	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> LockAction;
	
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> SwitchTargetAction;
	
	
	
	UPROPERTY(EditAnywhere, Category="Component")
	TObjectPtr<UCLockedTargetComponent> LockedComp;

	UPROPERTY(VisibleAnywhere, Category="Input")
	FVector2D MovementVector{};

	// Sprint and Dodge(Keyboard)
	bool bSprintPressed = false;
	bool bHasMoveInput = false;

	// Turn In Place 蒙太奇资产配置
	UPROPERTY(EditDefaultsOnly, Category="Turn In Place")
	TObjectPtr<UAnimMontage> AM_Turn_90_L;

	UPROPERTY(EditDefaultsOnly, Category="Turn In Place")
	TObjectPtr<UAnimMontage> AM_Turn_90_R;

	UPROPERTY(EditDefaultsOnly, Category="Turn In Place")
	TObjectPtr<UAnimMontage> AM_Turn_180_L;

	UPROPERTY(EditDefaultsOnly, Category="Turn In Place")
	TObjectPtr<UAnimMontage> AM_Turn_180_R;

	// 原地转向触发阈值角度（度）：大于该角度播放蒙太奇，小于该角度执行平滑插值微调
	UPROPERTY(EditDefaultsOnly, Category="Turn In Place")
	float TurnThresholdAngle = 45.0f;

	// 转向插值速度
	UPROPERTY(EditDefaultsOnly, Category="Turn In Place")
	float TurnInterpSpeed = 8.0f;

	// 原地转向延迟时间（秒）：给镜头留出平滑转动缓冲时间，避免小角度硬拧
	UPROPERTY(EditDefaultsOnly, Category="Turn In Place")
	float TurnInPlaceDelay = 0.25f;

	// 原地转向延迟定时器句柄
	FTimerHandle TurnInPlaceTimerHandle;

	// 原地转向运行时状态
	bool bIsTurningInPlace = false;
	FRotator TurnTargetRotation = FRotator::ZeroRotator;
	bool bWasMoving = false; // 记录上一帧是否处于移动中

	// 保留给动画蓝图Property Access快速访问（与CMC状态同步）
	UPROPERTY(BlueprintReadOnly, Category="Movement")
	bool bIsSprinting = false;

	FTimerHandle SprintTimerHandle;
	const float DodgeTime = 0.3f;

protected:
	/** Called for movement input */
	void Move(const FInputActionValue& Value);
	void MoveEnd();

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

	void SprintStart(const FInputActionValue& Value);
	void SprintEnd(const FInputActionValue& Value);

	void Dodge(const FInputActionValue& Value);

	// 检测冲刺还是闪避,使用timer计算键位按下和释放的时间差(Keyboard)
	void DashKeyPressed(const FInputActionValue& Value);
	void DashKeyReleased(const FInputActionValue& Value);

	// 锁定
	void Locked();
	void SwitchTarget(const FInputActionValue& Value);

	// 原地转向相关
	void ScheduleTurnInPlace(float Delay);
	void CancelTurnInPlaceTimer();
	void OnTurnInPlaceTimerElapsed();
	void UpdateTurnInPlace(float DeltaTime);
	bool TryTriggerTurnInPlace();
	void StopTurnInPlace(float BlendOutTime = 0.15f);

	// 原地转向网络同步 RPC
	UFUNCTION(Server, Reliable)
	void ServerPlayTurnMontage(UAnimMontage* MontageToPlay);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPlayTurnMontage(UAnimMontage* MontageToPlay);

	UFUNCTION(Server, Reliable)
	void ServerStopTurnInPlace(float BlendOutTime);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastStopTurnInPlace(float BlendOutTime);

public:
	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoDodge();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoSprint();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoSprintStart();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoSprintEnd();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLocked(const bool Value);

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }

	UFUNCTION(BlueprintPure, Category="Movement")
	bool GetIsSprinting() const { return MyMovementComponent ? MyMovementComponent->IsSprinting() : false; }

	UFUNCTION(BlueprintCallable, Category="Input")
	bool GetHasMoveInput() const { return bHasMoveInput; }

	UFUNCTION()
	void SetLockedMovement(const bool Value);

	UFUNCTION(BlueprintCallable, Category="Input")
	bool GetIsLocked() const { if (LockedComp) { return LockedComp->GetLocked(); } return false; }

	UFUNCTION(BlueprintPure, Category="Turn In Place")
	bool GetIsTurningInPlace() const { return bIsTurningInPlace; }
};
