// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "CBaseCharacter.h"
#include "Components/CLockedTargetComponent.h"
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
	
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> LockAction;
	
	
	UPROPERTY(EditAnywhere, Category="Component")
	TObjectPtr<UCLockedTargetComponent> LockedComp;
	
	
	
	UPROPERTY(VisibleAnywhere, Category="Input")
	FVector2D MovementVector{};
	
	//Sprint and Dodge(Keyboard)

	bool bSprintPressed = false;
	bool bHasMoveInput = false;
	
	UPROPERTY(ReplicatedUsing=OnRep_IsSprinting)
	bool bIsSprinting = false;
	
	FTimerHandle SprintTimerHandle;
	const float DodgeTime = 0.3f;
	
	UPROPERTY(EditAnywhere, Category="Movement")
	float WalkSpeed = 500.0f;
	UPROPERTY(EditAnywhere, Category="Movement")
	float SprintSpeed = 700.0f;
	UPROPERTY(EditAnywhere, Category="Movement")
	float SpeedSwitchInterpRate = 5.f;
	
	float TargetSpeed=0.0f;
	

protected:
	void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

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
	
	void HandleShiftSwitchInterp(float DeltaTime) const;
	
	//锁定
	void Locked();

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);
	
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLockedMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLockedLook(float Yaw, float Pitch);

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
	virtual void DoLocked(const bool Value) ;
	//UFUNCTION(BlueprintCallable, Category="Input")
	//virtual void DoLookAtTarget(float DeltaTime);

	
	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }

	UFUNCTION(BlueprintCallable, Category="Input")
	bool GetIsSprinting() const { return bIsSprinting; }
	


	UFUNCTION(BlueprintCallable, Category="Input")
	bool GetHasMoveInput() const { return bHasMoveInput; };
	
	UFUNCTION()
	void SetLockedMovement(const bool Value);
	
	UFUNCTION(BlueprintCallable, Category="Input")
	bool GetIsLocked() const { if (LockedComp) { return LockedComp->GetLocked(); } return false; }
	
protected:
	
	UFUNCTION(Server, Reliable)
	void ServerSetLockedMovement(bool bLocked);

	UFUNCTION()
	void OnRep_IsSprinting();
	
	UFUNCTION(Server, Reliable)
	void ServerStartSprint();
	
	UFUNCTION(Server, Reliable)
	void ServerStopSprint();	
	
};
