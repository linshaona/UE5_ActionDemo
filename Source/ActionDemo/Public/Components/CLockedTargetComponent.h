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

	// ---- 锁定镜头仰角/高度/贴身防钻底约束 ----

	/** 锁定视角最小俯仰角（度，负值=俯视；防止贴近低处目标时垂直向下俯冲） */
	UPROPERTY(EditAnywhere, Category = "LockOn|Camera", meta = (ClampMin = "-75.0", ClampMax = "0.0"))
	float MinLockedPitch{-40.0f};

	/** 锁定视角最大俯仰角（度，建议保持 <= 0；避免仰角为正把弹簧臂压进地面/钻到 Boss 脚底） */
	UPROPERTY(EditAnywhere, Category = "LockOn|Camera", meta = (ClampMin = "-45.0", ClampMax = "15.0"))
	float MaxLockedPitch{-5.0f};

	/** 锁定追踪目标点相对玩家高度的最大向上偏移（cm）：限制大型/起跳 Boss 拉高仰角 */
	UPROPERTY(EditAnywhere, Category = "LockOn|Camera", meta = (ClampMin = "0.0"))
	float LockOnMaxTargetUpOffset{80.0f};

	/** 锁定追踪目标点相对玩家高度的最大向下偏移（cm） */
	UPROPERTY(EditAnywhere, Category = "LockOn|Camera", meta = (ClampMin = "0.0"))
	float LockOnMaxTargetDownOffset{150.0f};

	/** 极近水平距离保护阈值（cm）：贴身/钻胯/Boss 跃砸落头顶时冻结 Yaw，防止 180° 甩镜与钻底 */
	UPROPERTY(EditAnywhere, Category = "LockOn|Camera", meta = (ClampMin = "0.0"))
	float LockOnMinTrackingDistance{120.0f};

	UPROPERTY(EditAnywhere, Category = "LockOn")
	float SwitchTargetCooldown{0.85f};

	float LastSwitchTargetTime{-1.0f};

	// ---- 鼠标切换输入累积（防手抖误切）----

	/** 触发一次切换所需的最小累积输入强度（鼠标像素增量累积；小幅抖动永远够不到） */
	UPROPERTY(EditAnywhere, Category = "LockOn|Switch", meta = (ClampMin = "20.0", ClampMax = "1000.0"))
	float SwitchInputThreshold{120.0f};

	/** 累积输入的指数衰减速率（1/秒）：越大越偏向"快速甩动才切"，越小越容许慢速拖动累积 */
	UPROPERTY(EditAnywhere, Category = "LockOn|Switch", meta = (ClampMin = "0.5", ClampMax = "10.0"))
	float SwitchInputDecayRate{3.0f};

	/** 当前累积中的切换输入（仅锁定期间有意义；衰减在 TickComponent 按帧执行） */
	FVector2D PendingSwitchInput{FVector2D::ZeroVector};

	/** 玩家设置切换灵敏度（SyncFromUserSettings 拉取；生效阈值 = SwitchInputThreshold / 该倍率，调大更容易切） */
	float SwitchSensitivityScale{1.0f};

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

	/**
	 * @brief 鼠标专用切换输入累积入口（防手抖误切）：
	 * Mouse2D 每帧原始像素增量先累积进 PendingSwitchInput（Tick 中指数衰减），
	 * 累积强度达到生效阈值（SwitchInputThreshold / SwitchSensitivityScale，玩家设置缩放）
	 * 才触发一次切换，方向取整段累积向量——
	 * 小幅抖动在达到阈值前就衰减归零，永远不会误切；有意的甩动/持续拖动快速达标触发。
	 * 手柄不走此路径（IMC 映射自带死区过滤，保持逐帧直切语义），勿把摇杆值喂进来（单位是 0~1，够不到阈值）。
	 */
	UFUNCTION(BlueprintCallable, Category = "LockOn|Switch")
	void AccumulateSwitchInput(const FVector2D& Delta);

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
