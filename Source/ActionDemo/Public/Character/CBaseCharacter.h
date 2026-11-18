// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "ActiveGameplayEffectHandle.h"
#include "AttributeSet.h"
#include "Engine/TimerHandle.h"
#include "Damage/CDamageTypes.h"
#include "GameFramework/Character.h"
#include "Interfaces/CLockOnTargetInterface.h"
#include "CBaseCharacter.generated.h"

struct FOnAttributeChangeData;
class UGameplayEffect;
class UGameplayAbility;
class UAbilitySystemComponent;
class UWidgetComponent;
class UAnimMontage;
class UMaterialInterface;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FASCInitialized,UAbilitySystemComponent*,ASC,UAttributeSet*,AS);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLaunchStateChanged, bool, bLaunched);
UCLASS()
class ACTIONDEMO_API ACBaseCharacter : public ACharacter,public IAbilitySystemInterface, public ICLockOnTargetInterface
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	//ACBaseCharacter();

	ACBaseCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;	
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	
	UPROPERTY(BlueprintAssignable)
	FASCInitialized OnASCInitialized;

	/** 击飞状态变化广播（服务端置位/落地清除与客户端 OnRep 各触发一次，供表现层/动画层响应） */
	UPROPERTY(BlueprintAssignable)
	FOnLaunchStateChanged OnLaunchStateChanged;
protected:

	virtual void BeginPlay() override;
	virtual void PostInitializeComponents() override;

	/** 服务端重放初始化属性 GE（复活等场景）：GE 修改的属性才会复制到各端 */
	void ApplyInitializeAttributesEffect();
	
	void GiveStartupAbilities();
	void InitializeAttributes() const; 
	
	void OnHealthChanged(const FOnAttributeChangeData& AttributeChangeData);

	/** 血量归零瞬间的本地钩子（服务端与各客户端各触发一次）：供子类做死亡清理/表现 */
	virtual void OnDied() {}

	/** 将 OnHealthChanged 绑定到 ASC 的 Health 属性变化委托上（在 InitAbilityActorInfo 之后调用） */
	void BindHealthChangeListener();
	
	
private:
	// 存活标记：出生即视为存活（死亡时由 OnHealthChanged 置 false）。
	// 输入层守卫依赖该标记，初始必须为 true，防止属性初始化前的窗口期误拦输入
	UPROPERTY(ReplicatedUsing = OnRep_Alive)
	bool bAlive{true};

	/** 击飞状态：由 UCGC_Knockup 表现层各端置位，落地(Landed/OnRep)解除；受击表现层据此静默受击蒙太奇 */
	UPROPERTY(ReplicatedUsing = OnRep_IsBeingLaunched)
	bool bIsBeingLaunched{false};

	/** 统一状态翻转入口：跳过重复值并广播 OnLaunchStateChanged */
	void SetBeingLaunched(bool bNewLaunched);

	/** 锁定标记（Screen 空间跟随头顶，默认隐藏；WidgetClass 可在各角色蓝图中换成 WBP 子类） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UI", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UWidgetComponent> LockOnWidget;

	/** 锁定标记锚定目标名：骨骼或插槽二选一填名字即可（挂接时先按插槽解析、无则按骨骼，
	 *  标记钉在目标原点）。默认 spine_03 在役四套骨架（UE4 Mannequin/Paragon Boris、Crunch、
	 *  Wraith）均已验证同名骨骼；改角色骨架命名不同/想挂动画插槽时在 BP 的 Class Defaults 改此值。
	 *  留空或骨架上不存在 = 保持胶囊锚点并打日志 */
	UPROPERTY(EditDefaultsOnly, Category = "LockOn")
	FName LockOnAnchorName = TEXT("spine_03");

	/** Mesh 的标准相对变换（PostInitializeComponents 时捕获 authored 姿态）。复活恢复用它而非死亡时保存的值：
	 *  死亡时保存的值可能是旧值/世界坐标（重复死亡、复活早于布娃娃定时器等竞态），套用会把 Mesh 顶到半空 */
	FTransform MeshCanonicalRelativeTransform;

	UPROPERTY(EditDefaultsOnly,Category = "Abilities")
	TArray<TSubclassOf<UGameplayAbility>> StartupAbilities;
	
	UPROPERTY(EditDefaultsOnly,Category = "Effects")
	TSubclassOf<UGameplayEffect> InitializeAttributesEffect;
	
	UPROPERTY(EditDefaultsOnly,Category = "Effects")
	TSubclassOf<UGameplayEffect> ResetAttributesEffect;
	
public:
	bool GetAlive() const {return bAlive;} ;
	void SetAlive(const bool&Value){bAlive=Value;}
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual UAttributeSet* GetAttributeSet() const {return nullptr;};

	/** 获取锁定标记组件（各角色蓝图可调整位置与 WidgetClass） */
	UFUNCTION(BlueprintPure, Category="LockOn")
	UWidgetComponent* GetLockOnWidget() const { return LockOnWidget; }

	//~ ICLockOnTargetInterface：锁定标记显隐（仅锁定者本地调用，标记本身各客户端独立显示）
	virtual void SetLockOnWidgetVisible(bool bVisible) override;
	virtual bool IsLockOnWidgetVisible() const override;

	/** 开启布娃娃物理并关闭胶囊体碰撞（死亡表现，各端可本地调用，由死亡 GameplayCue 触发） */
	void EnableRagdollPhysics();

	/** 从布娃娃恢复：还原碰撞/动画/移动状态与死亡前姿态（原地复活用，配合起身蒙太奇） */
	void RecoverFromRagdoll();

	/** 击飞状态查询（浮空期间受击表现层跳过受击蒙太奇，避免顶掉位移表现） */
	UFUNCTION(BlueprintPure, Category="Combat|Launch")
	bool IsBeingLaunched() const { return bIsBeingLaunched; }

	/** 置位击飞状态（UCGC_Knockup 表现层各端调用；死亡目标忽略） */
	void BeginLaunchState();

	/** 记录击飞技能锁 GE 句柄（仅服务端生效）并启动超时兜底 Timer（正常流程由起身蒙太奇末尾 UCNotify_KnockupRecover 解锁） */
	void SetKnockdownEffectHandle(const FActiveGameplayEffectHandle& Handle);

	/** 解除击飞技能锁（仅服务端生效）：移除锁 GE、清兜底 Timer；无锁时空操作。起身 Notify/死亡/复活/超时统一入口 */
	void ClearKnockdownState();

	//~ 击飞表现：蒙太奇配置在每角色类型的 UCGC_Knockup cue 资产中（GC_Combat_Knockup_Player/Enemy
	//~ /未来的 Boss），伤害库按角色的 KnockupCueTag 派发；cue 各端播放时把蒙太奇回写到下方
	//~ 运行时缓存，落地跳段与 UCNotify_PlayGetup 读的都是"正在播的"而非配置
	/** 击飞表现 Cue 标签（每角色类型一张 cue 资产；C++ 子类构造函数给默认，蓝图可改） */
	UFUNCTION(BlueprintPure, Category = "Combat|Launch")
	FGameplayTag GetKnockupCueTag() const { return KnockupCueTag; }

	/** 受击表现 Cue 标签（每角色类型一张 cue 资产；C++ 子类构造函数给默认，蓝图可改） */
	UFUNCTION(BlueprintPure, Category = "Combat|HitReact")
	FGameplayTag GetHitReactCueTag() const { return HitReactCueTag; }

	/** 死亡表现 Cue 标签（每角色类型一张 cue 资产；C++ 子类构造函数给默认，蓝图可改） */
	UFUNCTION(BlueprintPure, Category = "Combat|Death")
	FGameplayTag GetDeathCueTag() const { return DeathCueTag; }

	/** 各端缓存本次击飞表现（UCGC_Knockup 播放时回写，非配置项） */
	void CacheLaunchedMontages(UAnimMontage* InMontage, UAnimMontage* InGetupMontage);

	/** 当前击飞蒙太奇（运行时缓存，落地跳 End 段用） */
	UFUNCTION(BlueprintPure, Category = "Combat|Launch")
	UAnimMontage* GetActiveKnockupMontage() const { return ActiveKnockupMontage; }

	/** 当前起身蒙太奇（运行时缓存，End 段末尾 UCNotify_PlayGetup 播放用） */
	UFUNCTION(BlueprintPure, Category = "Combat|Launch")
	UAnimMontage* GetActiveKnockupGetupMontage() const { return ActiveKnockupGetupMontage; }

	/** 击飞向后水平初速（方向 = 攻击者→受击者 水平向，即受击者向身后飞去） */
	UFUNCTION(BlueprintPure, Category = "Combat|Launch")
	virtual float GetKnockupHorizontalSpeed() const;

	/** 击飞垂直初速（与水平分量合成向后抛飞弧线） */
	UFUNCTION(BlueprintPure, Category = "Combat|Launch")
	virtual float GetKnockupZVelocity() const;

	/** 击飞技能锁 GE（授予 Abilities.State.Knockdown；需配置为 Infinite 时长，解锁由 UCNotify_KnockupRecover 在起身蒙太奇末尾触发） */
	UFUNCTION(BlueprintPure, Category = "Combat|Launch")
	TSubclassOf<UGameplayEffect> GetKnockdownStateEffect() const { return KnockdownStateEffect; }

protected:
	/** 击飞表现 Cue 标签（每角色类型一张 cue 资产；ACPlayerCharacter 默认 Player，ACBaseEnemyCharacter 默认 Enemy） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Launch")
	FGameplayTag KnockupCueTag;

	/** 受击表现 Cue 标签（每角色类型一张 cue 资产；ACPlayerCharacter 默认 Player，ACBaseEnemyCharacter 默认 Enemy） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|HitReact")
	FGameplayTag HitReactCueTag;

	/** 死亡表现 Cue 标签（每角色类型一张 cue 资产；ACBaseEnemyCharacter 默认 Enemy，CBossEnemy 默认 Area1.Boss，玩家沿用父标签 GC_Death） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Death")
	FGameplayTag DeathCueTag;

	/** 当前击飞蒙太奇运行时缓存（UCGC_Knockup 各端播放时回写，死亡边沿清空；非配置项） */
	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveKnockupMontage;

	/** 当前起身蒙太奇运行时缓存（同上） */
	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveKnockupGetupMontage;

	/** 击飞向后水平初速 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Launch", meta = (ForceUnits = "cm/s"))
	float KnockupHorizontalSpeed = 500.f;

	/** 击飞垂直初速 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Launch", meta = (ForceUnits = "cm/s"))
	float KnockupZVelocity = 650.f;

	/** 击飞技能锁 GE（如 GE_KnockdownState：Infinite 时长 + OwnedTags = Abilities.State.Knockdown，解锁见 ClearKnockdownState） */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Launch")
	TSubclassOf<UGameplayEffect> KnockdownStateEffect;

	/** 击飞起飞时暂存的空中刹车值：BrakingDecelerationFalling 被临时清零以保留水平击飞分量（否则轨迹退化成原地直上直下）；落地/模拟端同步/死亡复活等所有退出路径恢复，保证普通跳跃手感不变 */
	float PreLaunchBrakingDeceleration = 0.f;

	/** 击飞起飞时暂存的空中操控值：AirControl 被临时清零，滞空期玩家/AI 输入不再偏转击飞轨迹（否则
	 * AirControl=0.35 会拧弯抛物线，且滞空有输入时 CalcVelocity 的 MaxWalkSpeed 硬钳会把高挡位
	 * 击飞水平速从 750 压到 500）；与 PreLaunchBrakingDeceleration 同一套进入/退出路径 */
	float PreLaunchAirControl = 0.f;

	/** 击飞技能锁 GE 的活动句柄（服务端专用，起身 Notify 与兜底路径据此移除）。
	 *  用数组而非单句柄：连续击飞会重复施加 GLock GE，单槽位会让旧句柄被覆盖而永久残留，
	 *  叠加到一定次数后 HasMatchingGameplayTag(Knockdown) 恒为 true，冲刺/攻击/跳跃全部被
	 *  UCBaseAbility::CanActivateAbility 硬闸掉（表现为"击飞 N 次后再也动不了"） */
	TArray<FActiveGameplayEffectHandle> KnockdownEffectHandles;

	/** 击飞锁超时兜底 Timer（只在蒙太奇异常中断导致 Notify 丢失时触发，正常流程走不到）。
	 *  同样要求每次击飞独立计时，否则新击飞会重置旧 Timer、把前面积累的锁 GE 漏掉不清理 */
	FTimerHandle KnockdownUnlockTimerHandle;

	//~ 破韧倒地成员

	/** 破韧倒地表现 Cue 标签（每角色类型一张 cue 资产；ACPlayerCharacter 默认 Player，ACBaseEnemyCharacter 默认 Enemy） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat|Knockdown")
	FGameplayTag KnockdownCueTag;

	/** 本次破韧倒地蒙太奇运行时缓存（UCGC_Knockdown 各端播放时回写；非配置项） */
	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveKnockdownMontage;

	/** 本次破韧倒地时长运行时缓存（秒）：GA 权威值随 cue 参数（NormalizedMagnitude）全端下发，
	 *  BeginKnockdownPresentation 各端本地记录；起身定时器/韧性条回充动画共用（单一事实源）。
	 *  非倒地状态 = -1（无有效值，UI 回退兜底配置） */
	UPROPERTY(Transient)
	float ActiveKnockdownDuration{-1.0f};

	/** 破韧倒地移动锁标记（各端本地；幂等守卫，防止死亡边沿与起身定时器重复配对） */
	bool bKnockdownMovementLocked{false};

	/** 破韧倒地轮廓兜底材质运行时缓存（UCGC_Knockdown 无蒙太奇兜底时回写；起身/死亡/复活边沿清除，非配置项） */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> ActiveKnockdownOverlay;

	/** 进入破韧轮廓前原本挂载的 Overlay 材质（如狂暴 EnrageOverlay），结束时还原避免误清 */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> PreKnockdownOverlay;

	/** 破韧起身表现定时器（各端本地：到期跳倒地蒙太奇 End 段（起身）并解除移动锁；服务器解锁/复位由 GA 定时驱动，不依赖本定时器） */
	FTimerHandle KnockdownGetupTimerHandle;

	/** 起身定时器回调：跳倒地蒙太奇 End 段（起身）并解除移动锁 */
	void OnKnockdownGetupTimer();

	/** 清除破韧倒地轮廓兜底表现（幂等）：起身定时器到期/死亡/复活边沿调用 */
	void ClearKnockdownOverlay();

	/** 击飞落地：击飞蒙太奇从滞空 Loop 段跳到落地 End 段（服务器/拥有者在 Landed 触发，模拟端在 OnRep 触发） */
	void FinishKnockupMontage();

public:
	/** 击飞落地（服务端与拥有者客户端各触发一次）：削减残余水平速度并解除状态 */
	virtual void Landed(const FHitResult& Hit) override;

	//~ 破韧倒地 (Poise Break Knockdown)：削韧累加至 MaxPoise 触发的地面倒地，与击飞共用 KnockdownState 锁 GE。
	//~ 服务器逻辑（锁/破韧瞬间韧性清零/解锁）由 GA_PoiseBreak 权威驱动；表现（倒地蒙太奇+移动锁）
	//~ 由 UCGC_Knockdown cue 各端本地执行，起身时机 = 各端本地定时器到期跳蒙太奇 End 段（起身即倒地蒙太奇的 End 段，无独立起身蒙太奇）

	/** 破韧倒地表现 Cue 标签（每角色类型一张 cue 资产；C++ 子类构造函数给默认，蓝图可改） */
	UFUNCTION(BlueprintPure, Category = "Combat|Knockdown")
	FGameplayTag GetKnockdownCueTag() const { return KnockdownCueTag; }

	/** 破韧倒地表现开始（UCGC_Knockdown 各端本地调用）：锁移动 + 播倒地蒙太奇（Loop 段自循环）+ 起身定时器到期跳 End 段起身并解锁移动。
	 *  倒地时长由 GA_PoiseBreak（服务器权威配置）随 cue 参数下发，不在角色上配置；
	 *  DownMontage 为空且 OutlineOverlay 有效时改用彩色轮廓兜底代替动画（同样由起身定时器到期清除） */
	void BeginKnockdownPresentation(UAnimMontage* DownMontage, float Duration, UMaterialInterface* OutlineOverlay = nullptr);

	/** 本次破韧倒地时长（秒）：cue 各端本地记录的 GA 权威值；未在倒地态返回 -1。
	 *  韧性条回充动画用它对齐起身时机（回满 = 起身） */
	UFUNCTION(BlueprintPure, Category = "Combat|Knockdown")
	float GetActiveKnockdownDuration() const { return ActiveKnockdownDuration; }

	/** 本端破韧倒地表现的进度，未播放时返回 -1 */
	float GetKnockdownPresentationProgress() const;

	/** 解除破韧倒地移动锁（幂等，各端本地）：起身定时器到期/死亡/复活边沿调用 */
	void EndKnockdownMovementLock();

	/** 服务器→拥有者客户端：同步击飞初速供本地 LaunchCharacter 预测。客户端移动自权威，
	 不发这个客户端根本不知道起飞速度，只能靠服务器位置纠错拉扯（表现为击飞一卡一卡） */
	UFUNCTION(Client, Reliable)
	void ClientKnockupLaunch(const FVector_NetQuantize10& LaunchVelocity);

protected:
	

//NetWork relate

	
	
	
	UFUNCTION()
	void OnRep_Alive();

	UFUNCTION()
	void OnRep_IsBeingLaunched();
};
