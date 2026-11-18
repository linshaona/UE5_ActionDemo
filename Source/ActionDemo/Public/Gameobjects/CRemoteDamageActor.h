// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Damage/CDamageTypes.h"
#include "CRemoteDamageActor.generated.h"

class UPrimitiveComponent;
class UNiagaraSystem;
class USoundBase;
class UGameplayEffect;

/**
 * 远程命中策略（弹体命中有效目标后的去留）
 */
UENUM(BlueprintType)
enum class ERemoteHitPolicy : uint8
{
	/** 命中首个有效目标即结算并销毁（子弹语义） */
	SingleHit   UMETA(DisplayName = "SingleHit (单发命中即毁)"),
	/** 穿透继续飞行，逐目标结算一次；MaxPierceCount>0 时限数（剑气语义） */
	Piercing    UMETA(DisplayName = "Piercing (穿透逐目标结算)"),
};

/**
 * 远程伤害判定 Actor 基类 (Remote Damage Actor Base)
 *
 * 统一收编原 ACProjectile / ACSwrdWaveActor 各自复制的判定管线：
 * "和子弹一样的伤害判定"由此一处提供，派生类只负责形态（碰撞体/运动/外观）与命中候选收集。
 *
 * 管线（全部基类承担，子类不再复制）：
 * 1. 【注入/自举】InitializeRemoteDamage 统一注入伤害参数包（登记 Instigator + 忽略源与附属）；
 *    未经注入时 BeginPlay 按本类 BP 资产默认值自举（SourceActor 取 Instigator）——
 *    直出 Notify 模式的参数源（同 ACShockwaveActor 的自举约定）。
 * 2. 【过滤】CanSettleDamageTo：权威端守卫 → 忽略源/附属 → 仅存活角色 → CanDamage 阵营过滤
 *    → 滞空受击区（可关）→ 命中去重登记（穿透/多段形态防同目标重复结算）。
 * 3. 【结算】SettleDamageTo：组装 HitResult 兜底 → ModifyTargetParams 钩子 →
 *    UCCombatDamageLibrary::ApplyDamageEffect 统一结算 → OnDamageSettled 收益钩子 → 全端命中表现广播。
 * 4. 【命中策略】HandlePostHit：SingleHit 命中即毁 / Piercing 逐目标结算直至穿透上限。
 * 5. 【撞墙】HandleBlocked：bPlayFXOnBlocked 控制是否播命中表现后销毁。
 * 6. 【表现】MulticastImpactFX（NetMulticast + Reliable）：服务器结算/撞墙时广播命中点，
 *    各端本地播放特效音效——修联机客户端只看到弹体凭空消失、无弹着点的问题。
 *
 * 派生类职责：ctor 建碰撞 primitive + 运动组件、绑 Overlap/Hit 事件后把候选喂给本管线、
 * 覆写 GetDamagePrimitive 返回碰撞体（供登记 Ignore）、按需覆写三个虚钩子。
 */
UCLASS(Abstract)
class ACTIONDEMO_API ACRemoteDamageActor : public AActor
{
	GENERATED_BODY()

public:
	ACRemoteDamageActor();

	/**
	 * 统一初始化并注入伤害参数（Spawn 后同帧调用；同时登记发起者并忽略其自身与附属 Actor）
	 * @param InParams 伤害参数包（包含发起者、伤害值、削韧、受击硬直等）
	 */
	UFUNCTION(BlueprintCallable, Category = "RemoteDamage|Init")
	void InitializeRemoteDamage(const FCDamageEffectParams& InParams);

protected:
	virtual void BeginPlay() override;

	// -------------------------------------------------------------
	// 判定管线（子类命中候选进入这里，不再自行复制过滤/结算逻辑）
	// -------------------------------------------------------------

	/**
	 * 判定管线入口：全部通过返回 true 并登记去重（穿透形态防同目标重复结算）。
	 * 链路：权威端 → 忽略源/Instigator/附属 → 仅存活角色 → CanDamage 阵营 → 滞空受击区(可关) → 去重登记
	 * @param Target 命中候选目标
	 * @param TestPoint 判定点（扫掠命中点/弹体中心；滞空受击区按它过滤）
	 */
	virtual bool CanSettleDamageTo(AActor* Target, const FVector& TestPoint);

	/**
	 * 对命中目标执行统一伤害结算与全端命中表现（不负责销毁，销毁走 HandlePostHit）
	 * @return 是否成功施加伤害（ApplyDamageEffect 结果；无敌/免伤目标返回 false 但表现照播）
	 */
	bool SettleDamageTo(AActor* Target, const FHitResult& HitResult);

	/** 命中后策略：SingleHit 销毁自身；Piercing 计穿透数、达上限销毁 */
	void HandlePostHit();

	/**
	 * 撞墙/阻挡销毁入口（子类 OnHit 直接转发进来）
	 * @param Blocker 阻挡物（发起者自身/附属不触发销毁）
	 * @param Hit 阻挡命中结果（含真实命中点/法线）
	 */
	void HandleBlocked(AActor* Blocker, const FHitResult& Hit);

	/** 结算成功后的额外收益钩子（剑气命中回能等派生行为覆写这里） */
	virtual void OnDamageSettled(AActor* Target, const FHitResult& HitResult) {}

	/** 结算前参数修改钩子（按目标距离降挡等派生行为覆写这里） */
	virtual void ModifyTargetParams(FCDamageEffectParams& Params, AActor* Target) {}

	/** 参与判定的碰撞 primitive（登记 IgnoreActorWhenMoving 用）；无碰撞体形态返回 nullptr */
	virtual UPrimitiveComponent* GetDamagePrimitive() const { return nullptr; }

	/** 本地命中表现执行（由 MulticastImpactFX 在各端调起；bBlockedWorld 区分命中角色 vs 命中墙体） */
	virtual void PlayImpactFX(const FVector& HitPoint, const FVector& HitNormal, bool bBlockedWorld = false);

	/** 命中表现全端广播：服务器/单机本地立即执行，联机客户端经复制同步弹着点 */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastImpactFX(FVector_NetQuantize HitLocation, FVector_NetQuantizeNormal HitNormal, bool bBlockedWorld = false);

	/** 是否需要忽略的目标（发起者/Instigator/发起者附属 Actor） */
	bool IsActorIgnored(AActor* Target) const;

	// -------------------------------------------------------------
	// 伤害配置（BeginPlay 自举数据源；直出 Notify 模式下在派生类 BP 资产默认值上配置）
	// 外部 InitializeRemoteDamage 注入的参数包优先级高于这里的默认值
	// -------------------------------------------------------------
	/** 动作值基础伤害 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RemoteDamage|Damage")
	float BaseDamage = 10.0f;

	/** 削韧破防值 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RemoteDamage|Damage")
	float PoiseDamage = 10.0f;

	/** 攻击卡肉/顿帧时间 (秒) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RemoteDamage|Damage")
	float HitStopDuration = 0.05f;

	/** 受击硬直等级 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RemoteDamage|Damage")
	EHitReactionLevel HitReactionLevel = EHitReactionLevel::Light;

	/** 击飞强度挡位（仅受击等级为 KnockUp/BlowAway 时生效） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RemoteDamage|Damage",
		meta = (EditCondition = "HitReactionLevel == EHitReactionLevel::KnockUp || HitReactionLevel == EHitReactionLevel::BlowAway", EditConditionHides))
	EKnockupTier KnockupTier = EKnockupTier::Medium;

	/** 伤害结算应用的 GameplayEffect 类 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RemoteDamage|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass = nullptr;

	// -------------------------------------------------------------
	// 判定与命中策略
	// -------------------------------------------------------------
	/** 是否启用滞空受击区过滤（跳跃滞空目标腰部以下无敌；子弹类开、宽体穿波类关） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RemoteDamage|Hit")
	bool bCheckAirborneHurtZone = true;

	/** 命中策略：SingleHit 命中首个有效目标即结算销毁；Piercing 穿透逐目标结算 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RemoteDamage|Hit")
	ERemoteHitPolicy HitPolicy = ERemoteHitPolicy::SingleHit;

	/** 最大穿透目标数（<=0 表示无限穿透直至射程终点；仅 Piercing 生效） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RemoteDamage|Hit",
		meta = (EditCondition = "HitPolicy == ERemoteHitPolicy::Piercing", EditConditionHides))
	int32 MaxPierceCount = 0;

	/** 撞墙/阻挡时是否播命中表现（子弹类开；剑气维持历史行为=关） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RemoteDamage|Hit")
	bool bPlayFXOnBlocked = true;

	// -------------------------------------------------------------
	// 生命周期与打击反馈
	// -------------------------------------------------------------
	/** 存活最长时间 (秒，超时自动销毁；<=0 表示不设超时) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|Flight")
	float FlightLifeSpan = 3.0f;

	/** 发射/出生瞬间在生成点按初向播放的枪口/出手特效（全端 BeginPlay 自动触发，对齐动态瞄准朝向，可选） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|VFX")
	TObjectPtr<UNiagaraSystem> MuzzleVFX = nullptr;

	/** 命中角色时生成的粒子特效（可选） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|VFX")
	TObjectPtr<UNiagaraSystem> HitImpactVFX = nullptr;

	/** 撞墙/场景几何体阻挡时生成的粒子特效（为空时自动回退 HitImpactVFX，可选） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|VFX")
	TObjectPtr<UNiagaraSystem> BlockedImpactVFX = nullptr;

	/** 发射/出生瞬间播放的音效（可选） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|SFX")
	TObjectPtr<USoundBase> MuzzleSound = nullptr;

	/** 命中角色时播放的音效（可选） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|SFX")
	TObjectPtr<USoundBase> HitImpactSound = nullptr;

	/** 撞墙阻挡时播放的音效（为空时自动回退 HitImpactSound，可选） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RemoteDamage|SFX")
	TObjectPtr<USoundBase> BlockedImpactSound = nullptr;

protected:
	/** 伤害描述参数包（外部注入优先；未注入时 BeginPlay 按上方默认值自举） */
	UPROPERTY(BlueprintReadOnly, Category = "RemoteDamage|Damage")
	FCDamageEffectParams DamageEffectParams;

	/** 已命中过的 Actor 列表（防同目标多帧重复结算） */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> HitActors;

	/** 当前已穿透命中的目标计数 */
	int32 CurrentPierceCount = 0;

	/** 是否已被外部 InitializeRemoteDamage 注入过（true 则 BeginPlay 跳过自举） */
	bool bInitialized = false;
};
