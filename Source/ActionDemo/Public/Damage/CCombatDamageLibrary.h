// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Damage/CDamageTypes.h"
#include "CCombatDamageLibrary.generated.h"

class ACharacter;

/**
 * 战斗伤害与打击反馈统一分发静态库 (Combat Damage & Feedback Dispatcher)
 */
UCLASS()
class ACTIONDEMO_API UCCombatDamageLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * 武器/弹道生成点计算（插槽优先 → 角色位置 + 前右上偏移兜底）
	 * 原本在远程 GA 与生成 Notify 中各自复制的同款逻辑收编于此。
	 * @param Avatar 施放者（角色/敌人）
	 * @param SocketName 生成插槽名（NAME_None 直接走偏移兜底）
	 * @param Offset 插槽不存在/未配置时的世界偏移（X前/Y右/Z上）
	 * @param OutLocation 生成位置
	 * @param OutRotation 生成朝向（插槽存在=插槽朝向，否则=角色朝向）
	 * @return 是否命中插槽（true=插槽生成；false=偏移兜底）
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Spawn")
	static bool CalcWeaponSpawnTransform(AActor* Avatar, const FName SocketName, const FVector& Offset,
	                                     FVector& OutLocation, FRotator& OutRotation);

	/**
	 * 统一向目标施加伤害（组装 GAS Spec、注入动作值/蓄力倍率、触发卡肉顿帧）
	 * @param DamageParams 伤害描述参数结构体
	 * @return 是否成功施加伤害
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Damage")
	static bool ApplyDamageEffect(const FCDamageEffectParams& DamageParams);

	/**
	 * 触发攻击双方的卡肉顿帧 (HitStop)
	 * @param Attacker 攻击发起者
	 * @param Victim 被命中受击者
	 * @param Duration 顿帧持续时长（秒）
	 * @param TimeDilation 顿帧期间的时间膨胀系数（默认 0.05）
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Feedback")
	static void TriggerHitStop(AActor* Attacker, AActor* Victim, float Duration, float TimeDilation = 0.05f);

	// 注：击飞表现与状态收编在 UCCombatDamageLibrary::ApplyKnockupLaunch + UCGC_Knockup——
	// KnockUp/BlowAway 命中时服务端施加向后位移（力度 = 受击者基础速度 × 攻击挡位倍率，
	// 水平/垂直同乘）并套无限时长技能锁 GE（Abilities.State.Knockdown）：解锁由起身蒙太奇
	// 末尾的 UCNotify_KnockupRecover 服务端触发，死亡/复活/超时 Timer 兜底清理；全端由
	// 角色 KnockupCueTag 指向的 cue（每类型一张）播放击飞蒙太奇；无敌由蒙太奇上的 UCInvincibleWindow 精确承载
	UFUNCTION(BlueprintCallable, Category = "Combat|Feedback")
	static void ApplyKnockupLaunch(AActor* Victim, const AActor* Attacker, EKnockupTier Tier = EKnockupTier::Medium);

	/**
	 * 爆点径向击退：以 CenterActor 为爆心，对目标按距离施加径向位移——内圈满力度，
	 * 内圈→外圈线性衰减到 0，超出外圈不作用；径向方向上抬 RotationAngle 形成抛物线击退。
	 * 适用于非击飞类受击等级的径向推动（击飞类位移统一由 ApplyKnockupLaunch 挡位体系承担），
	 * 自主代理同步与 ApplyKnockupLaunch 同款（ClientKnockupLaunch 镜像初速）。
	 * @return 实际被推动的目标列表
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Damage")
	static TArray<AActor*> ApplyRadialKnockback(AActor* CenterActor, const TArray<AActor*>& Targets,
	                                            float InnerRadius, float OuterRadius,
	                                            float LaunchForceMagnitude, float RotationAngle = 45.0f);

	/**
	 * 跳跃滞空受击区精查：跳跃滞空 (非击飞) 的目标只有胶囊上半段 (约腰部以上) 可被命中，
	 * 腰部以下为无敌区。物理胶囊不缩，由命中检测端 (近战扫掠/投射物 Overlap) 用命中点做二次过滤。
	 * @param Target 被检目标 (非角色/空指针时不过滤，恒可命中)
	 * @param TestPoint 命中检测点 (扫掠命中点 / 弹体中心)
	 * @return true=该点落在可受击区 (或目标不适用缩小规则)
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat|Damage")
	static bool IsInAirborneHurtZone(const ACharacter* Target, const FVector& TestPoint);
};
