// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "CBaseCharacter.h"
#include "Components/CCharacterMovementComponent.h"
#include "Components/CLockedTargetComponent.h"
#include "Net/UnrealNetwork.h"
#include "CPlayerCharacter.generated.h"

class UMotionWarpingComponent;
class UCMotionWarpingComponent;
class UCCombatComponent;
class UWidgetComponent;
struct FInputActionInstance;
class USpringArmComponent;
class UCameraComponent;
class UInputAction;
struct FInputActionValue;
class UAnimMontage;
class UGameplayEffect;
class UStaticMesh;
class UStaticMeshComponent;
class UNiagaraSystem;
class UNiagaraComponent;
class USoundBase;
class UAudioComponent;

/** 本地玩家死亡（RespawnCountdown：建议的重生倒计时秒数，仅提示用） */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPlayerDied, float, RespawnCountdown);
/** 本地玩家重生（新 pawn BeginPlay 时广播） */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPlayerRespawned);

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
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	/** 死亡清理：自动取消锁定（隐藏标记、停止镜头追踪并同步服务端） */
	virtual void OnDied() override;

private:
	//CustomComponents
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly,meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCCharacterMovementComponent> MyMovementComponent;
	UPROPERTY(EditAnywhere, Category="Component")
	TObjectPtr<UCLockedTargetComponent> LockedComp;
	UPROPERTY(EditAnywhere, Category="Component")
	TObjectPtr<UCMotionWarpingComponent> MotionWarpingComp;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Component", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCCombatComponent> CombatComp;

	// -------------------------------------------------------------------
	// 喝药（药瓶表现 + 喝药减速）
	// -------------------------------------------------------------------
public:
	/** 药瓶组件（挂 hand_l_Drink socket，默认隐藏；显隐由 UCShowPotionNotifyState 驱动，Mesh 由喝药 GA 推送） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Potion", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> PotionMeshComponent;

	/** 喝药进行中（服务器由喝药 GA 置位/清除；CMC GetTargetMaxSpeed 读它做减速最高优先级） */
	UFUNCTION(BlueprintPure, Category = "Potion")
	bool IsDrinkingPotion() const { return bDrinkingPotion; }

	/** 服务器：置/清喝药减速标记（复制） */
	void SetDrinkingPotion(const bool bNew);

	/** 服务器：推送药瓶表现状态（Mesh + 相对 Socket 微调），复制驱动各端 OnRep 应用 */
	void SetPotionVisual(UStaticMesh* InMesh, const FTransform& InTransform);

	/** 药瓶组件显隐（UCShowPotionNotifyState 各端本地驱动） */
	void SetPotionMeshVisible(const bool bVisible);

protected:
	/** 当前药瓶 Mesh（喝药 GA 激活时写入，先于蒙太奇播放复制到各端） */
	UPROPERTY(ReplicatedUsing = OnRep_PotionVisual, BlueprintReadOnly, Category = "Potion")
	TObjectPtr<UStaticMesh> CurrentBottleMesh;

	/** 药瓶相对 hand_l_Drink socket 的微调变换（与 CurrentBottleMesh 同包复制） */
	UPROPERTY(ReplicatedUsing = OnRep_PotionVisual, BlueprintReadOnly, Category = "Potion")
	FTransform CurrentBottleTransform = FTransform::Identity;

	/** 喝药减速标记（复制；CMC 拉模型直读，无需 OnRep 回调） */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Potion")
	bool bDrinkingPotion = false;

	UFUNCTION()
	void OnRep_PotionVisual();

	/** 把复制状态应用到药瓶组件（服务器 setter 本地与客户端 OnRep 共用） */
	void ApplyPotionVisualToComponent();

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;


	UMotionWarpingComponent* GetMotionWarpingComponent() const;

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

	/** 切换锁定目标（手柄摇杆路径：IA_SwitchTarget，IMC 映射层自带死区+缩放，逐帧直切保持原手感） */
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> SwitchTargetAction;

	/** 切换锁定目标（鼠标路径专用 IA_SwitchTargetMouse：绑 SwitchTargetMouse，
	 * Mouse2D 裸像素增量先进 CLockedTargetComponent 累积器过阈值防手抖再切；编译后需在 BP 中赋值） */
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> SwitchTargetMouseAction;

	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> NormalAttackAction;

	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> HeavyAttackAction;

	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> WaveAttackAction;

	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> AddAttackModeAction;

	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> SubAttackModeAction;

	/** 喝 HP 药（IA 资产在 BP_PlayerCharacter 中赋值，键位在 IMC 中绑定） */
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> DrinkHpPotionAction;

	/** 喝 Mana 药 */
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> DrinkManaPotionAction;

	/** 行走模式切换：按下进入低速移动（MaxSpeed=WalkModeSpeed），再按退出；冲刺期间被冲刺速度覆盖。
	 *  IA 资产在 BP_PlayerCharacter 中赋值（IA_Walk），键位在 IMC 中绑定 */
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> WalkAction;

	/** 体力自动恢复 GameplayEffect（将在初始化时自动施加） */
	UPROPERTY(EditDefaultsOnly, Category = "Effects")
	TSubclassOf<UGameplayEffect> GE_StaminaRegen;

	// Sprint and Dodge(Keyboard)
public:
	bool bSprintPressed = false;
	bool bHasMoveInput = false;
	bool bCanDodge = true;
	bool bSprintHoldQualified = false;
protected:

	// Turn In Place 统一蒙太奇资产配置（包含各转向 Section）
	UPROPERTY(EditDefaultsOnly, Category="Turn In Place")
	TObjectPtr<UAnimMontage> TurnInPlaceMontage;

	// 原地转向触发阈值角度（度）：大于该角度播放蒙太奇，小于该角度执行平滑插值微调
	UPROPERTY(EditDefaultsOnly, Category="Turn In Place")
	float TurnThresholdAngle = 45.0f;

	// 转向插值速度
	UPROPERTY(EditDefaultsOnly, Category="Turn In Place")
	float TurnInterpSpeed = 100.0f;

	// 原地转向延迟时间（秒）：给镜头留出平滑转动缓冲时间，避免小角度硬拧
	UPROPERTY(EditDefaultsOnly, Category="Turn In Place")
	float TurnInPlaceDelay = 0.5f;

	// 原地转向延迟定时器句柄
	FTimerHandle TurnInPlaceTimerHandle;

	// 原地转向运行时状态
	bool bIsTurningInPlace = false;
	FRotator TurnTargetRotation = FRotator::ZeroRotator;
	bool bWasMoving = false; // 记录上一帧是否处于移动中

	// ---- 完美闪避镜头拉近 ----
	// 拉近后的弹簧臂长度
	UPROPERTY(EditDefaultsOnly, Category = "Camera|PerfectDodge", meta = (ClampMin = "50.0"))
	float PerfectDodgeZoomArmLength{260.0f};

	// 保持拉近的时长（游戏时间），到时开始平滑回弹
	UPROPERTY(EditDefaultsOnly, Category = "Camera|PerfectDodge", meta = (ClampMin = "0.05"))
	float PerfectDodgeZoomHoldTime{0.5f};

	// 臂长插值速度（拉近与回弹共用）
	UPROPERTY(EditDefaultsOnly, Category = "Camera|PerfectDodge", meta = (ClampMin = "1.0"))
	float CameraZoomInterpSpeed{6.0f};

	// 臂长插值目标与基础臂长（BeginPlay 时从 CameraBoom 记录，作为回弹目标）
	float CameraZoomTargetLength{0.0f};
	float CameraBaseArmLength{400.0f};
	FTimerHandle PerfectDodgeZoomTimerHandle;

	// ---- Boss 锁定镜头构图（拉远臂长 + 抬高机位，避免近身视野被大型 Boss 填满或压进脚底）----
	/** 锁定 ACBossEnemy 时在基础臂长上额外拉远的距离（cm） */
	UPROPERTY(EditDefaultsOnly, Category = "Camera|BossLockOn", meta = (ClampMin = "0.0"))
	float BossLockOnExtraArmLength{150.0f};

	/** 锁定 ACBossEnemy 时弹簧臂 SocketOffset.Z 额外抬高量（cm），提升过肩视角与离地裕度 */
	UPROPERTY(EditDefaultsOnly, Category = "Camera|BossLockOn", meta = (ClampMin = "0.0"))
	float BossLockOnSocketZOffset{45.0f};

	/** Boss 锁定 SocketOffset 过渡插值速度 */
	UPROPERTY(EditDefaultsOnly, Category = "Camera|BossLockOn", meta = (ClampMin = "1.0"))
	float BossLockOnCameraInterpSpeed{5.0f};

	FVector CameraBaseSocketOffset{FVector::ZeroVector};
	FVector CameraTargetSocketOffset{FVector::ZeroVector};
	bool bLockedOnBoss{false};

	/** 当前常驻目标臂长（锁定 Boss 时为基础臂长 + BossLockOnExtraArmLength，否则为基础臂长） */
	float GetRestingCameraArmLength() const;

	/** 根据当前锁定目标刷新 Boss 锁定镜头构图目标（不打断进行中的完美闪避拉近） */
	void RefreshBossLockOnCameraFraming(AActor* LockedTarget);

	void EndPerfectDodgeCameraZoom();

	// 保留给动画蓝图Property Access快速访问（与CMC状态同步）
	UPROPERTY(BlueprintReadOnly, Category="Movement")
	bool bIsSprinting = false;

	FTimerHandle SprintTimerHandle;
	const float DodgeTime = 0.3f;




protected:
	/** Called for movement input */
	void Move(const FInputActionValue& Value);
	void MoveEnd();

	/** Called for mouse look input */
	void LookMouse(const FInputActionValue& Value);

	/** Called for gamepad look input */
	void LookGamepad(const FInputActionValue& Value);

	void SprintStart(const FInputActionValue& Value);
	void SprintEnd(const FInputActionValue& Value);

	// 行走模式切换（按一下进入、再按退出）
	void ToggleWalkMode();

	void Dodge(const FInputActionValue& Value);

	// 检测冲刺还是闪避,使用timer计算键位按下和释放的时间差(Keyboard)
	void DashKeyPressed(const FInputActionValue& Value);
	void DashKeyReleased(const FInputActionValue& Value);

	// 锁定
	void Locked();
	/** 切换锁定目标（手柄摇杆路径：IMC 映射层自带死区+缩放过滤，逐帧直切保持原手感） */
	void SwitchTarget(const FInputActionValue& Value);
	/** 切换锁定目标（鼠标路径：Mouse2D 每帧原始像素增量先进累积器过阈值防手抖，再切） */
	void SwitchTargetMouse(const FInputActionInstance& InputInstance);

	void NormalAttack();

	UFUNCTION(BlueprintCallable)
	void AddAttackMode();
	UFUNCTION(BlueprintCallable)
	void SubAttackMode();

	void HeavyAttack();
	void HeavyAttackEnd();

	void WaveAttack();

	// 原地转向相关
	void ScheduleTurnInPlace(float Delay);
	void CancelTurnInPlaceTimer();
	void OnTurnInPlaceTimerElapsed();
	void UpdateTurnInPlace(float DeltaTime);
	bool TryTriggerTurnInPlace();
	void StopTurnInPlace(float BlendOutTime = 0.15f);

	// 原地转向网络同步 RPC
	UFUNCTION(Server, Reliable)
	void ServerPlayTurnSection(FName SectionName);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPlayTurnSection(FName SectionName);

	UFUNCTION(Server, Reliable)
	void ServerStopTurnInPlace(float BlendOutTime);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastStopTurnInPlace(float BlendOutTime);

public:
	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces (bMouseInput 选择鼠标/手柄灵敏度) */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch, bool bMouseInput = false);



	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoDodge();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoWaveAttack();

	/** 喝 HP 药：按 Input.DrinkHpPotion tag 激活对应 GA */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoDrinkHpPotion();

	/** 喝 Mana 药：按 Input.DrinkManaPotion tag 激活对应 GA */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoDrinkManaPotion();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoSprint();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoSprintStart();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoSprintEnd();

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLocked(const bool Value);

	/** 完美闪避镜头拉近：仅本地控制端生效（由 UCPerfectDodge Cue 触发），拉近后自动回弹 */
	UFUNCTION(BlueprintCallable, Category = "Camera|PerfectDodge")
	void PlayPerfectDodgeCameraZoom();

	// ---- 死亡/重生对外接口 ----

	/** 本地玩家死亡广播（RespawnCountdown 由 GameMode 策略提供：single=复活倒计时，联机对局=0；UI 可驱动死亡界面与倒计时显示） */
	UPROPERTY(BlueprintAssignable, Category = "Death")
	FOnPlayerDied OnPlayerDied;

	/** 本地玩家重生广播（新 pawn BeginPlay 时触发，死亡 UI 借此隐藏） */
	UPROPERTY(BlueprintAssignable, Category = "Death")
	FOnPlayerRespawned OnPlayerRespawned;

	/** 复活起身蒙太奇（原地复活退出布娃娃后播放；为空则直接恢复站立姿态） */
	UPROPERTY(EditDefaultsOnly, Category = "Death")
	TObjectPtr<UAnimMontage> GetupMontage;

	/** 复活表现（各端本地执行，复活 GameplayCue 调用）：退出布娃娃 + 播放起身蒙太奇（幂等，OnRep_Alive 兜底重复调用无害） */
	UFUNCTION(BlueprintCallable, Category = "Death")
	void PresentRevive();

	/** 服务器复活原语（全模式唯一复活路径）：清死亡状态（PlayerState::ResetForRespawn）+ init GE 重施 + 传送 + Revive cue。
	 *  复活策略（何时复活/复活点选择）在 GameMode：single=ACGameMode::RequestPlayerRespawn，coop=检查点复活，均落到本原语执行 */
	void RespawnAtTransform(const FTransform& SpawnTransform);

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }

	UPROPERTY(VisibleAnywhere, Category="Input")
	FVector2D MovementVector{};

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

	UFUNCTION(BlueprintPure, Category="Component")
	UCCombatComponent* GetCombatComponent() const { return CombatComp; }

	UFUNCTION(BlueprintCallable, Category = "Combat|Mode")
	void SwitchAttackMode(int32 NewMode);

	UFUNCTION(BlueprintPure, Category = "Combat|Mode")
	int32 GetCurAtkMode() const;

	UFUNCTION(BlueprintPure, Category = "UI")
	class UCPlayerWidget* GetPlayerWidget() const { return PlayerWidget; }

	// ---- 重击蓄力循环与满蓄音画同步（预测客户端本地即时播 + 服务器 Multicast 给主机与队友，避免双播） ----
	void PlayHeavyChargeLoopFXLocal(UNiagaraSystem* LoopVFX, USoundBase* LoopSound, FName SocketName);
	void StopHeavyChargeLoopFXLocal();
	void PlayHeavyMaxChargeFXLocal(UNiagaraSystem* FlashVFX, USoundBase* FlashSound, FName SocketName);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastStartHeavyChargeFX(UNiagaraSystem* LoopVFX, USoundBase* LoopSound, FName SocketName);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastStopHeavyChargeFX();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayHeavyMaxChargeFX(UNiagaraSystem* FlashVFX, USoundBase* FlashSound, FName SocketName);

protected:
	/** 蓄力重击当前挂载的循环粒子（各端本地管理） */
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> ActiveHeavyChargeVFX;

	/** 蓄力重击当前挂载的循环音效（各端本地管理） */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveHeavyChargeAudio;
	/** 玩家主 HUD UI 类（在蓝图中指定 WBP_PlayerHUD） */
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<class UCPlayerWidget> PlayerWidgetClass;

	/** 生成的主 HUD UI 实例引用 */
	UPROPERTY(BlueprintReadOnly, Category = "UI")
	TObjectPtr<class UCPlayerWidget> PlayerWidget;

	/** 头顶名牌组件（仅 coop 对局显示远程队友名字；WidgetClass 在 BP_PlayerCharacter 中设为
	 *  WBP_PlayerNameplate（继承 UCPlayerNameplateWidget）；bOwnerNoSee 使自己不可见，
	 *  显示条件由 UCPlayerNameplateWidget 本地判定，宿主 BeginPlay/OnRep_PlayerState 推送初始化） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UI", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<class UWidgetComponent> NameplateWidget;

	/** 响应锁定目标切换：本地驱动目标身上的锁定标记显隐（只有锁定者自己能看到） */
	UFUNCTION()
	void HandleLockedTargetChanged(AActor* NewTarget, AActor* OldTarget);

	/** 响应 ASC 初始化并创建/绑定 UI */
	UFUNCTION()
	void HandleASCInitialized(UAbilitySystemComponent* ASC, UAttributeSet* AS);

	/** 头顶名牌宿主推送初始化（幂等）：BeginPlay 与 OnRep_PlayerState 双时机调用，防客户端 PlayerState 晚于 BeginPlay 复制到位 */
	void PushNameplateInit();
};
