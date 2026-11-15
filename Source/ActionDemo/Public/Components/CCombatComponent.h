// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "CCombatComponent.generated.h"

class UAbilitySystemComponent;
class ACharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAttackModeChanged, int32, NewMode, int32, OldMode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWaveComboWindowChanged, bool, bIsOpen);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWaveComboIndexChanged, int32, NewComboIndex);

/** 单个角色独享的攻击扫掠运行时状态 */
USTRUCT(BlueprintType)
struct FWeaponTraceState
{
	GENERATED_BODY()

	/** 记录上一帧每个采样点的世界坐标（每个角色独立维护） */
	UPROPERTY()
	TArray<FVector> LastFrameSamplePoints;

	/** 本次攻击已命中的 Actor 去重列表 */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> HitActors;

	/** 当前窗口内缓存的忽略 Actor 列表（避免每帧重复调用 GetAttachedActors） */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> CachedIgnoredActors;

	/** 重置状态 */
	void Reset()
	{
		LastFrameSamplePoints.Reset();
		HitActors.Reset();
		CachedIgnoredActors.Reset();
	}
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class ACTIONDEMO_API UCCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// Sets default values for this component's properties
	UCCombatComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	// Called when the game starts
	virtual void BeginPlay() override;

public:
	// AbilitySystemComponent 获取辅助函数
	UFUNCTION(BlueprintPure, Category = "Combat|GAS")
	UAbilitySystemComponent* GetAbilitySystemComponent() const;

	// -------------------------------------------------------------
	// 攻击模式 / 架势系统 (Attack Mode)
	// -------------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "Combat|Mode")
	void SwitchAttackMode(int32 NewMode);

	UFUNCTION(BlueprintCallable, Category = "Combat|Mode")
	void AddAttackMode();

	UFUNCTION(BlueprintCallable, Category = "Combat|Mode")
	void SubAttackMode();

	UFUNCTION(BlueprintPure, Category = "Combat|Mode")
	int32 GetCurAtkMode() const { return CurAtkMode; }

	void InitAttackMode();

	UPROPERTY(BlueprintAssignable, Category = "Combat|Mode")
	FOnAttackModeChanged OnAttackModeChanged;

	/** 触发切换模式的 GameplayCue 表现（GAS 全端同步） */
	UFUNCTION(BlueprintCallable, Category = "Combat|Mode")
	void TriggerSwitchModeCue(int32 Mode);

	// -------------------------------------------------------------
	// 战斗技能决议与触发 (Combat Ability Actions)
	// -------------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "Combat|Abilities")
	void NormalAttack();
	UFUNCTION(BlueprintCallable, Category = "Combat|Abilities")
	void HeavyAttack();
	UFUNCTION(BlueprintCallable, Category = "Combat|Abilities")
	void HeavyAttackEnd();

	/**
	 * 闪避触发（含闪避优先级覆盖攻击预输入 + 闪避短缓存）：
	 * - 处于 Window.Cancel 内或非攻击/受击状态时，清空攻击预输入并立即激活闪避；
	 * - 处于攻击/受击硬直的不可取消阶段时，立即清除已缓存的攻击预输入（闪避优先），
	 *   并登记短时闪避缓存；若有效期内进入 Window.Cancel 或解除动作阻塞则自动补发闪避。
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Abilities")
	void DoDodge();

	/**
	 * 移动取消（泛化版）：处于移动取消窗口 (Window.MoveCancel，由 UCMoveCancelWindow ANS 赋予)
	 * 时，取消当前正在驱动蒙太奇的 GA（GetAnimatingAbility 反查），并清空预输入/连段缓存。
	 * 窗口摆在哪个 GA 的蒙太奇上，哪个 GA 的后摇就可被移动取消——不限攻击类。
	 * 无驱动 GA（纯演出蒙太奇如击飞/起身）时不取消。由移动输入 (ACPlayerCharacter::Move) 调用。
	 * @return 是否发生了取消
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Abilities")
	bool TryMoveCancelAttack();

	// -------------------------------------------------------------
	// 4段连段攻击系统 (Wave Attack 4-Step Combo System)
	// -------------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "Combat|WaveAttack")
	void OnWaveAttackInput();

	UFUNCTION(BlueprintCallable, Category = "Combat|WaveAttack")
	void WaveAttack();

	UFUNCTION(BlueprintPure, Category = "Combat|WaveAttack")
	int32 GetWaveComboIndex() const { return WaveComboIndex; }

	UFUNCTION(BlueprintCallable, Category = "Combat|WaveAttack")
	void SetWaveComboIndex(int32 InIndex) { WaveComboIndex = InIndex; }

	UFUNCTION(BlueprintCallable, Category = "Combat|WaveAttack")
	void AdvanceWaveComboIndex();

	UFUNCTION(BlueprintCallable, Category = "Combat|WaveAttack")
	void ResetWaveCombo();

	UFUNCTION(BlueprintCallable, Category = "Combat|WaveAttack")
	void StartWaveComboKeepTimer();

	UFUNCTION(BlueprintCallable, Category = "Combat|WaveAttack")
	void ClearWaveComboKeepTimer();

	/** 连段保留窗口到期回调（玩家未续招）：通知 WaveAttack GA 按最后执行段施加中断冷却，然后归零连段索引 */
	void OnWaveComboKeepExpired();

	UFUNCTION(BlueprintCallable, Category = "Combat|WaveAttack")
	void OnWaveComboWindowBegin();

	UFUNCTION(BlueprintCallable, Category = "Combat|WaveAttack")
	void OnWaveComboWindowEnd(bool bConsumeBufferedInput = true);

	UFUNCTION(BlueprintCallable, Category = "Combat|WaveAttack")
	void TriggerWaveAttack();

	UFUNCTION(BlueprintPure, Category = "Combat|WaveAttack")
	bool IsInWaveComboWindow() const { return bInWaveComboWindow; }

	UFUNCTION(BlueprintPure, Category = "Combat|WaveAttack")
	bool HasBufferedWaveAttack() const { return bHasBufferedWaveAttack; }

	UFUNCTION(BlueprintCallable, Category = "Combat|WaveAttack")
	void SetHasBufferedWaveAttack(bool bBuffered) { bHasBufferedWaveAttack = bBuffered; }

	/** WaveAttack GA 切段成立后的服务器转发入口（包装 protected 的 Server RPC，供 GA 调用） */
	void ForwardWaveAttackComboInputToServer() { ServerWaveAttackComboInput(); }

	/** 获取当前 1.5s 连段保留窗口的剩余时间与总时长 (用于 UI 倒计时衰减条) */
	UFUNCTION(BlueprintPure, Category = "Combat|WaveAttack")
	bool GetWaveComboKeepRemainingTime(float& OutTimeRemaining, float& OutTotalDuration) const;

	// -------------------------------------------------------------
	// 连招窗口与连段事件委托
	// -------------------------------------------------------------
	UPROPERTY(BlueprintAssignable, Category = "Combat|WaveAttack")
	FOnWaveComboWindowChanged OnWaveComboWindowChanged;

	UPROPERTY(BlueprintAssignable, Category = "Combat|WaveAttack")
	FOnWaveComboIndexChanged OnWaveComboIndexChanged;

	// -------------------------------------------------------------
	// 预输入管理 (PreInput)
	// -------------------------------------------------------------
	UFUNCTION(BlueprintCallable, Category = "Combat|PreInput")
	void SetCanPreInput(bool bEnable) { bCanPreInput = bEnable; }

	UFUNCTION(BlueprintPure, Category = "Combat|PreInput")
	bool GetCanPreInput() const { return bCanPreInput; }

	UFUNCTION(BlueprintCallable, Category = "Combat|PreInput")
	void SetPreInputTag(const FGameplayTag& InTag) { PreInputTag = InTag; }

	UFUNCTION(BlueprintPure, Category = "Combat|PreInput")
	FGameplayTag GetPreInputTag() const { return PreInputTag; }

	UFUNCTION(BlueprintCallable, Category = "Combat|PreInput")
	void ClearPreInput();

	UFUNCTION(BlueprintCallable, Category = "Combat|PreInput")
	bool TryConsumePreInput();

	// -------------------------------------------------------------
	// 武器攻击扫掠检测状态管理 (Attack Trace State)
	// -------------------------------------------------------------
	/** 获取当前角色独享的扫掠状态（供 ANS 调用） */
	FWeaponTraceState& GetWeaponTraceState() { return WeaponTraceState; }

	/** 获取或解析武器插槽宿主组件（带有效性缓存，避免每帧循环 GetAttachedActors 与 GetComponents） */
	USceneComponent* ResolveAndCacheWeaponSocketComponent(TSubclassOf<AActor> WeaponClass, FName SocketStart, FName SocketEnd);

	/** 获取或刷新挂载 Actor 缓存列表（用于扫掠忽略自身武器） */
	const TArray<TWeakObjectPtr<AActor>>& GetOrCacheAttachedActors();

	/** 主动使武器与挂载缓存失效（换武器/卸装时调用） */
	UFUNCTION(BlueprintCallable, Category = "Combat|Trace")
	void InvalidateWeaponCache();

	/** 重置扫掠状态（攻击窗口开始/结束时调用） */
	UFUNCTION(BlueprintCallable, Category = "Combat|Trace")
	void ResetWeaponTraceState() { WeaponTraceState.Reset(); }

protected:
	// 网络同步与 RPC
	UFUNCTION(Server, Reliable)
	void ServerSwitchAttackMode(int32 NewMode);

	UFUNCTION(Server, Reliable)
	void ServerHeavyAttackEnd();

	/**
	 * 客户端连段切段转发：WaveAttack 的切段事件（Input.WaveAttack GameplayEvent）是纯本地事件不复制，
	 * 服务器侧 GA 实例收不到会卡在当前段——蒙太奇线性播完后按错误段位施加中断 CD 复制回客户端，
	 * 顶掉客户端预测的终段大 CD。切段在客户端成立后经此转发，服务器实例同步跳段，
	 * 终段播完由服务器权威施加终段 CD（与客户端预测的同一激活预测键配对，无缝替换）。
	 */
	UFUNCTION(Server, Reliable)
	void ServerWaveAttackComboInput();

	UFUNCTION()
	void OnRep_CurAtkMode(int32 OldMode);

	UFUNCTION()
	void OnRep_WaveComboIndex(int32 OldIndex);

protected:
	UPROPERTY(ReplicatedUsing = OnRep_CurAtkMode, BlueprintReadOnly, Category = "Combat|Mode")
	int32 CurAtkMode = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Mode")
	int32 ModeCnt = 2;

	// Wave Attack 连段管理
	UPROPERTY(ReplicatedUsing = OnRep_WaveComboIndex, VisibleAnywhere, BlueprintReadOnly, Category = "Combat|WaveAttack")
	int32 WaveComboIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|WaveAttack")
	int32 MaxWaveComboSteps = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|WaveAttack")
	float WaveComboKeepTime = 2.0f;

	FTimerHandle WaveComboTimerHandle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|WaveAttack")
	bool bInWaveComboWindow = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|WaveAttack")
	bool bHasBufferedWaveAttack = false;

	UPROPERTY(VisibleAnywhere, Category = "Combat|PreInput")
	bool bCanPreInput = false;

	UPROPERTY(VisibleAnywhere, Category = "Combat|PreInput")
	FGameplayTag PreInputTag{};

	/** 该角色独享的扫掠上下文状态 */
	UPROPERTY()
	FWeaponTraceState WeaponTraceState;

	UPROPERTY(Transient)
	TWeakObjectPtr<AActor> CachedWeaponActor;

	UPROPERTY(Transient)
	TWeakObjectPtr<USceneComponent> CachedWeaponSocketComponent;

	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<AActor>> CachedAttachedActors;
};
