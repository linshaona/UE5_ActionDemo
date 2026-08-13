// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "CBaseCharacter.h"
#include "CPlayerCharacter.generated.h"


struct FInputActionInstance;
class USpringArmComponent;
class UCameraComponent;
class UInputAction;
struct FInputActionValue;

UCLASS()
class ACTIONDEMO_API ACPlayerCharacter : public ACBaseCharacter
{
	GENERATED_BODY()

public:
	ACPlayerCharacter();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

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
	
	//Gamepad
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> SprintAction;
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> DodgeAction;
	
	
	//Sprint and Dodge(Keyboard)
	bool bSprintPressed = false;
	bool bHasMoveInput = false;
	bool bIsSprinting = false;
	FTimerHandle SprintTimerHandle;
	const float DodgeTime = 0.3f;
	
	UPROPERTY(EditAnywhere, Category="Movement")
	float WalkSpeed = 500.0f;
	UPROPERTY(EditAnywhere, Category="Movement")
	float SprintSpeed = 700.0f;
	UPROPERTY(EditAnywhere, Category="Movement")
	float SpeedInterpRate = 5.f;
	
	float TargetSpeed=0.0f;
	
	
	bool bIsLocked = false;
protected:
	/** Called for movement input */
	void Move(const FInputActionValue& Value);
	void MoveEnd();

	/** Called for looking input */
	void Look(const FInputActionValue& Value);
	

	void SprintStart(const FInputActionValue& Value);
	void SprintEnd(const FInputActionValue& Value);
	
	void Dodge(const FInputActionValue& Value);
	
	//检测冲刺还是闪避,使用timer计算键位按下和释放的时间差(Keyboard)
	void DashKeyPressed(const FInputActionValue& Value);
	void DashKeyReleased(const FInputActionValue& Value);
	
	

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
	

	
	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }

	UFUNCTION(BlueprintCallable, Category="Input")
	bool GetIsSprinting() const { return bIsSprinting; }
	
	UFUNCTION(BlueprintCallable, Category="Input")
	void SetLockOn(const bool Value);
	
	UFUNCTION(BlueprintCallable, Category="Input")
	bool GetLocked() const { return bIsLocked; }

	UFUNCTION(BlueprintCallable, Category="Input")
	bool GetHasMoveInput() const { return bHasMoveInput; };
	
	UFUNCTION(BlueprintCallable, Category="Input")
	void SetMovement(const bool Value);
};
