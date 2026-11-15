// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/CBaseAbility.h"
#include "Damage/CDamageTypes.h"
#include "GameplayTagContainer.h"
#include "CWaveAttack.generated.h"

class UAnimMontage;
class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitGameplayEvent;
class UGameplayEffect;
class UCCombatComponent;

/**
 * 4段攻击单步配置结构体
 * 支持为每一段攻击独立配置蒙太奇/Section、播放速率、伤害、削韧、顿帧时长、受击反馈及额外CD
 */
USTRUCT(BlueprintType)
struct FWaveAttackStepConfig
{
	GENERATED_BODY()

	/** 本段攻击使用的蒙太奇（若配置了 GA 的 SharedAttackMontage 且此处为空，则自动使用 SharedAttackMontage） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack")
	TObjectPtr<UAnimMontage> AttackMontage = nullptr;

	/** 蒙太奇中的 Section 名称（若为 NAME_None 且使用单蒙太奇，将自动默认匹配段数索引如 "0", "1", "2", "3"） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack")
	FName SectionName = NAME_None;

	/** 动画播放速率 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack")
	float PlayRate = 1.0f;

	/** 基础动作值伤害 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack")
	float BaseDamage = 15.0f;

	/** 削韧破防值 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack")
	float PoiseDamage = 10.0f;

	/** 卡肉顿帧时长 (秒) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack")
	float HitStopDuration = 0.05f;

	/** 受击硬直等级 (轻/中/重/击倒/击飞) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack")
	EHitReactionLevel HitReactionLevel = EHitReactionLevel::Light;

	/** 击飞强度挡位（仅本段受击等级为 KnockUp/BlowAway 时显示） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack", meta = (EditCondition = "HitReactionLevel == EHitReactionLevel::KnockUp || HitReactionLevel == EHitReactionLevel::BlowAway", EditConditionHides))
	EKnockupTier KnockupTier = EKnockupTier::Medium;

	/** 相比 BaseCooldown 的额外技能冷却时间（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack")
	float ExtraCooldown = 0.0f;

	// -------------------------------------------------------------
	// 剑气弹道配置 (Sword Wave Projectile)
	// -------------------------------------------------------------
	/** 是否在当前段数生成并向前发射剑气 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack|SwordWave")
	bool bSpawnSwordWave = false;

	/** 生成的剑气 Actor 类 (如 ACSwrdWaveActor 或派生蓝图 BP_SwrdWaveActor) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack|SwordWave", meta = (EditCondition = "bSpawnSwordWave"))
	TSubclassOf<class ACSwrdWaveActor> SwordWaveClass = nullptr;

	/** 发射剑气的角色骨骼/武器插槽名称 (若为空，则在角色身前 SpawnOffset 处发射) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack|SwordWave", meta = (EditCondition = "bSpawnSwordWave"))
	FName SwordWaveSocketName = NAME_None;

	/** 剑气相对角色/插槽的世界位置生成偏移 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack|SwordWave", meta = (EditCondition = "bSpawnSwordWave"))
	FVector SwordWaveSpawnOffset = FVector(100.0f, 0.0f, 0.0f);

	/** 剑气飞行动作值伤害覆盖 (<= 0 则自动沿用 BaseDamage) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack|SwordWave", meta = (EditCondition = "bSpawnSwordWave"))
	float SwordWaveDamageOverride = 0.0f;

	/** 剑气命中敌人回复能量数值覆盖 (<= 0 则沿用 SwordWave 自身的默认配置) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack|SwordWave", meta = (EditCondition = "bSpawnSwordWave"))
	float SwordWaveEnergyRestoreOverride = 0.0f;

	/** 剑气能量回复 GE 类覆盖 (若为空，则沿用 SwordWave 自身配置或采用直接修改属性兜底) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack|SwordWave", meta = (EditCondition = "bSpawnSwordWave"))
	TSubclassOf<UGameplayEffect> SwordWaveEnergyRestoreGEClass = nullptr;

	/** 近战挥刀命中敌人时的能量回复数值 (0 表示不通过近战斩击回能，仅靠剑气回能；>0 则近战命中时也回能) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack")
	float MeleeEnergyRestoreAmount = 0.0f;

	/** 生成剑气时是否在世界中绘制生成位置与朝向的立方体 Debug 线框 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack|SwordWave|Debug", meta = (EditCondition = "bSpawnSwordWave"))
	bool bDrawSpawnDebug = true;

	/** 剑气生成 Debug 立方体半尺寸 (Extent) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack|SwordWave|Debug", meta = (EditCondition = "bSpawnSwordWave && bDrawSpawnDebug"))
	FVector SpawnDebugBoxExtent = FVector(20.0f, 110.0f, 35.0f);

	/** 剑气生成 Debug 立方体颜色 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack|SwordWave|Debug", meta = (EditCondition = "bSpawnSwordWave && bDrawSpawnDebug"))
	FColor SpawnDebugBoxColor = FColor(0, 255, 255, 255);

	/** 剑气生成 Debug 绘制显示时间 (秒) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveAttack|SwordWave|Debug", meta = (EditCondition = "bSpawnSwordWave && bDrawSpawnDebug"))
	float SpawnDebugDuration = 1.5f;
};

/**
 * 4段连段攻击单 GA (Single Gameplay Ability Multi-Step Combo System)
 *
 * 核心机制：
 *  1. 单一 GA 负责全套 4 段攻击的驱动，生命周期与连段状态解耦。
 *  2. 支持单蒙太奇多分段 (Shared Montage with Sections "0", "1", "2", "3") 或独立多蒙太奇。
 *  3. 开启 bRetriggerInstancedAbility，支持连段窗口期内随时无缝重新触发下一段！
 *  4. 连段计数 (WaveComboIndex) 与保留计时器 (WaveComboKeepTimer) 由 UCCombatComponent 持久化维护。
 *  5. 支持在任何时刻被闪避 (CDodge) 或受击 (CHitReact) 优雅打断，并在连段保留时间内无缝接续下一段。
 *  6. 冷却仅在"连段链终结"时施加 (SetByCaller 动态时长 = BaseCooldown + 段位 ExtraCooldown)，激活瞬间绝不挂CD：
 *     终结段正常播完 → 整体大CD；连段保留窗口到期未续招 → 按最后执行段的中断CD。
 *  7. 集成 Motion Warping 自动吸附转向与精确武器攻击扫掠检测。
 *  8. 联机对齐：切段事件为纯本地事件，客户端切段成立后经 CombatComponent::ServerWaveAttackComboInput
 *     转发服务器实例同步跳段——服务器实例不跳段会按错误段位施加中断 CD 并复制回客户端，
 *     顶掉客户端预测的终段 CD（客户端 CD 无法正常结算的根因）。
 *  9. 每段扣费：首段由 ActivateAbility 的 CommitAbility 扣（引擎 Cost GE，带预测）；连段内切段在
 *     JumpToNextStep 复用同一份 Cost GE 统一扣费——两侧 CheckCost 预判，不足则续招失败打断连段
 *     （当前段播完走保留窗口，到期施加中断CD）；实扣仅由服务器权威实例 ApplyCost 完成
 *     （切段无独立预测键，客户端裸扣会双倍扣费，Mana 经属性复制回客户端）。
 */
UCLASS()
class ACTIONDEMO_API UCWaveAttack : public UCBaseAbility
{
	GENERATED_BODY()

public:
	UCWaveAttack();

	/** 连段保留窗口到期（玩家未续招）时由 UCCombatComponent 回调：按最后执行段施加连段中断冷却 */
	void ApplyWindowExpiredCooldown();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual const FGameplayTagContainer* GetCooldownTags() const override;

	// -------------------------------------------------------------
	// 4段攻击配置列表 (Index 0 ~ 3 对应 Attack 1 ~ 4)
	// -------------------------------------------------------------
	/** 全局通用连段蒙太奇 (当 AttackConfigs 中的 AttackMontage 为空时自动回退使用此蒙太奇) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "WaveAttack|Configs")
	TObjectPtr<UAnimMontage> SharedAttackMontage = nullptr;

	/** 4段攻击的具体参数配置列表 (若为空或未指定 SectionName，将自动使用 SharedAttackMontage 中 Section "0", "1", "2", "3") */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "WaveAttack|Configs")
	TArray<FWaveAttackStepConfig> AttackConfigs;

	// -------------------------------------------------------------
	// 动态冷却配置 (SetByCaller)
	// -------------------------------------------------------------
	/** 基础技能冷却时长 (秒) */
	UPROPERTY(EditDefaultsOnly, Category = "WaveAttack|Cooldown")
	float BaseCooldown = 0.0f;

	/** 冷却标签 */
	UPROPERTY(EditDefaultsOnly, Category = "WaveAttack|Cooldown")
	FGameplayTag CooldownTag;

	/** 用于施加冷却的 GameplayEffect (配置 Duration Policy + SetByCallerMagnitude Tag: CTags.Data.Cooldown.Duration，若未配置则使用基类 CooldownGameplayEffectClass) */
	UPROPERTY(EditDefaultsOnly, Category = "WaveAttack|Cooldown")
	TSubclassOf<UGameplayEffect> CustomCooldownGEClass;

	// -------------------------------------------------------------
	// 伤害与打击感配置
	// -------------------------------------------------------------
	/** 命中目标时施加的基础伤害 GE 类 (统一配置使用 UCDamageExecutionCalculation 的 GE_Damage) */
	UPROPERTY(EditDefaultsOnly, Category = "WaveAttack|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	/** 命中事件标签（与 UCBaseAttackTraceWindow 保持一致） */
	UPROPERTY(EditDefaultsOnly, Category = "WaveAttack|Hit")
	FGameplayTag HitEventTag;

	/** 命中目标时的回调虚函数 (C++与蓝图均可扩展打击感、卡肉顿帧等) */
	UFUNCTION(BlueprintNativeEvent, Category = "WaveAttack|Hit")
	void OnAttackHit(const FGameplayEventData& Payload);
	virtual void OnAttackHit_Implementation(const FGameplayEventData& Payload);

	UFUNCTION()
	void OnHitEventReceived(FGameplayEventData Payload);

	/** 剑气生成触发事件回调 (由 AnimNotify 发送 CTags::Event::Combat::SpawnSwordWave 触发) */
	UFUNCTION()
	void OnSpawnSwordWaveEventReceived(FGameplayEventData Payload);

	/** 执行当前段数的剑气生成与发射 */
	UFUNCTION(BlueprintCallable, Category = "WaveAttack|SwordWave")
	virtual void SpawnSwordWave();

	// -------------------------------------------------------------
	// Motion Warping 自动转向配置
	// -------------------------------------------------------------
	/** 是否在激活技能时自动计算并更新 Motion Warping 目标 (朝向) */
	UPROPERTY(EditDefaultsOnly, Category = "WaveAttack|MotionWarping")
	bool bEnableCombatMotionWarping = true;

	/** 蒙太奇中配置的平移+旋转 Warp Target 标识名称 (用于突进吸附) */
	UPROPERTY(EditDefaultsOnly, Category = "WaveAttack|MotionWarping", meta = (EditCondition = "bEnableCombatMotionWarping"))
	FName WarpTargetName = FName("CombatTarget");

	/** 最大有效吸附距离 (锁定目标在此距离内才吸附到身前，超出则取消位移吸附保持原生 Root Motion) */
	UPROPERTY(EditDefaultsOnly, Category = "WaveAttack|MotionWarping", meta = (EditCondition = "bEnableCombatMotionWarping"))
	float MaxWarpDistance = 250.0f;

	/** 吸附落点停在敌人身前的偏移距离 (防止贴脸穿模) */
	UPROPERTY(EditDefaultsOnly, Category = "WaveAttack|MotionWarping", meta = (EditCondition = "bEnableCombatMotionWarping"))
	float WarpTargetOffsetDistance = 100.0f;

	// -------------------------------------------------------------
	// Motion Warping 参数只读访问 (DebugActor 吸附圈的唯一数据源，勿再自存一份)
	// -------------------------------------------------------------
public:
	bool IsCombatMotionWarpingEnabled() const { return bEnableCombatMotionWarping; }
	FName GetCombatWarpTargetName() const { return WarpTargetName; }
	float GetCombatMaxWarpDistance() const { return MaxWarpDistance; }
	float GetCombatWarpTargetOffset() const { return WarpTargetOffsetDistance; }

protected:
	// -------------------------------------------------------------
	// 连招切段驱动
	// -------------------------------------------------------------
	/** 跳转/推进至下一段攻击 (支持单蒙太奇 JumpToSection 或多蒙太奇切换) */
	UFUNCTION(BlueprintCallable, Category = "WaveAttack")
	void JumpToNextStep();

	UFUNCTION()
	void OnComboInputReceived(FGameplayEventData Payload);

	// -------------------------------------------------------------
	// 蒙太奇播放回调
	// -------------------------------------------------------------
	UFUNCTION()
	void OnMontageCompleted();

	UFUNCTION()
	void OnMontageInterrupted();

	UFUNCTION()
	void OnMontageCancelled();

protected:
	/** 本次 GA 激活所执行的具体段数 Index (0 ~ 3) */
	UPROPERTY(BlueprintReadOnly, Category = "WaveAttack|State")
	int32 CurrentExecutingIndex = 0;

private:
	/** 终结段段号 (AttackConfigs 末位，未配置则默认第4段 index=3) */
	int32 GetFinalStepIndex() const;

	/** 指定段号是否为终结段 */
	bool IsFinalStepIndex(int32 InIndex) const;

	/** 连段链终结时施加冷却：BaseCooldown + AttackConfigs[StepIndex].ExtraCooldown (SetByCaller 动态时长) */
	void ApplyChainCooldownByIndex(int32 StepIndex);

	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> WaitHitEventTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> WaitComboEventTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> WaitSpawnSwordWaveTask;
};
