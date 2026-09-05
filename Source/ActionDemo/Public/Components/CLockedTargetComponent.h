// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

#include "Utils/UCustomDefinition.h"


#include "CLockedTargetComponent.generated.h"



//委托声明
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLockStateChanged, bool, bIsLocked);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLockedTargetChanged, AActor*, NewTarget, AActor*, OldTarget);

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UCLockedTargetComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// Sets default values for this component's properties
	UCLockedTargetComponent();


protected:
	// Called when the game starts
	virtual void BeginPlay() override;

	/** 从玩家本地用户设置同步锁定镜头参数（BeginPlay 与设置应用广播时调用，会覆盖蓝图默认值） */
	void SyncFromUserSettings();

	/** UCGameUserSettings::OnSettingsApplied 回调：对局中改设置点应用后立即生效 */
	UFUNCTION()
	void HandleSettingsApplied();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
public:
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
							   FActorComponentTickFunction* ThisTickFunction) override;

protected:
	UPROPERTY()
	TObjectPtr<ACharacter>OwnerCharacter;
	//UPROPERTY()
	//TObjectPtr<APlayerController>PlayerController;

	

	//UPROPERTY(VisibleAnywhere,Replicated)
	//TObjectPtr<AActor> CurTargetActor;

	UPROPERTY(ReplicatedUsing = OnRep_IsLocked, VisibleAnywhere, BlueprintReadOnly, Category = "LockOn")
	bool bIsLocked{false};

	UPROPERTY(ReplicatedUsing = OnRep_CurLockedTarget, VisibleAnywhere, BlueprintReadOnly, Category = "LockOn")
	TObjectPtr<AActor> CurLockedTarget;

	UPROPERTY(EditAnywhere)
	float LockedSearchRadius{3000.0f};

	UPROPERTY(EditAnywhere)
	float TurnInterpSpeed {3.0f};

	UPROPERTY(EditAnywhere)
	float LockedPitchOffset {-20.0f};
	//UPROPERTY(EditAnywhere)
	//FVector LockedTargetOffset{0.0f,0.0f,30.0f};//距离物体的一个锁定点

	UPROPERTY(EditAnywhere, Category = "LockOn")
	float SwitchTargetCooldown{0.85f};

	float LastSwitchTargetTime{-1.0f};

	UPROPERTY(Replicated, BlueprintReadWrite, Category="Locked")
	bool bEnableCameraTracking{false};

	// ---- 自动解锁（目标死亡 / 超出范围 / 被遮挡）----

	/** 目标持续无效超过该时长才解锁，防止瞬时遮挡、临界距离抖动导致误解锁 */
	UPROPERTY(EditAnywhere, Category = "LockOn", meta = (ClampMin = "0.0"))
	float BreakLockDelay{0.3f};

	/** 是否启用视线遮挡检测（相机与目标之间被挡住时自动解锁） */
	UPROPERTY(EditAnywhere, Category = "LockOn")
	bool bEnableOcclusionCheck{true};

	/** 目标有效性/遮挡射线检测的频率间隔（秒），默认约 15Hz (0.066s) */
	UPROPERTY(EditAnywhere, Category = "LockOn|Performance", meta = (ClampMin = "0.02", ClampMax = "0.2"))
	float TargetValidationInterval{0.066f};

	/** 遮挡校验累积计时器 */
	float TargetValidationTimer{0.0f};

	/** 目标持续无效的累计时长（宽限计时器） */
	float LostTargetTime{0.0f};

public:
	UFUNCTION(BlueprintCallable, Category="Locked")
	/**
	 * @brief 通过sphere检测一定半径内的actor,计算候选目标的最终锁定评分
	 * @param OwningPlayer 拥有者玩家
	 * @param SearchRadius 搜索半径
	 * @param ScreenCenterWeight 屏幕中心权重
	 * @return 候选目标
	 */
	AActor* FindBestScreenTarget(AActor* OwningPlayer, float SearchRadius, float ScreenCenterWeight = 0.6f);

	UFUNCTION(BlueprintCallable, Category="Locked")
	void HandleLocked(const bool Value);


	UFUNCTION(BlueprintCallable, Category="Locked")
	void SetLockOn(const bool Value);


	UFUNCTION(BlueprintCallable, Category="Locked")
	void LookAtLockedTarget(float DeltaTime);

	UFUNCTION(BlueprintCallable)
	void SwitchTarget(FVector2D StickInput, float SearchRadius);

	UFUNCTION(BlueprintCallable)
	void DoSwitchTarget(FVector2D StickInput);

	UFUNCTION(BlueprintCallable, Category="Input")
	bool GetLocked() const { return bIsLocked; }

	UFUNCTION(BlueprintCallable, Category="LockOn")
	AActor* GetCurLockedTarget() const { return CurLockedTarget; }

	UFUNCTION(BlueprintCallable, Category="LockOn")
	float GetLockedSearchRadius() const { return LockedSearchRadius; }

	UFUNCTION(BlueprintCallable, Category="Input")
	void SetLocked(const bool Value)  { bIsLocked = Value; }

	UPROPERTY(BlueprintAssignable)
	FOnLockStateChanged OnLockStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "LockOn")
	FOnLockedTargetChanged OnLockedTargetChanged;

	UFUNCTION(BlueprintCallable, Category="Locked")
	void SetEnableCameraTracking(bool bEnable);

protected:

	AActor* GetBestSwitchTarget(FVector2D StickInput, float SearchRadius);

	/** 每帧校验锁定目标：死亡 / 超出搜索半径 / 被遮挡，持续无效超过 BreakLockDelay 自动解锁 */
	void ValidateLockedTarget(float DeltaTime);

	/** 目标是否已死亡（Dead 标签或血量<=0；Dead 标签不会同步给锁定者的客户端，血量判定用于联机兜底） */
	static bool IsTargetDead(const AActor* Target);



	//Network
	UFUNCTION()
	void OnRep_IsLocked();

	UFUNCTION()
	void OnRep_CurLockedTarget(AActor* OldTarget);

	UFUNCTION(Server, Reliable)
	void ServerSetLockOn(bool bNewLocked, AActor* NewTarget);

	UFUNCTION(Server, Reliable)
	void ServerSwitchTarget(AActor* NewTarget);
};
