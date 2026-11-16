// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/CBaseAbility.h"
#include "CDrinkPotionAbility.generated.h"

class UAnimMontage;
class UStaticMesh;
class UGameplayEffect;
class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitGameplayEvent;

/** 药水类型（BP = 蓝瓶，对应 SM_BPBottle / GE_DrinkManaPotion） */
UENUM(BlueprintType)
enum class EPotionType : uint8
{
	HP UMETA(DisplayName = "HP 药"),
	BP UMETA(DisplayName = "BP 药")
};

/**
 * 喝药 GA 基类（GA_DrinkHpPotion / GA_DrinkManaPotion 共用，资产只做差异化配置）
 *
 * 流程（ServerOnly，服务器单点结算，客户端不跑本 GA 图）：
 *  1. 激活即推送药瓶表现状态（复制到各端 OnRep 应用到药瓶组件）+ 挂喝药减速（bDrinkingPotion）
 *  2. PlayMontageAndWait 播喝药蒙太奇（自动复制全端可见；UCShowPotionNotifyState 控制药瓶显隐）
 *  3. 生效帧事件 Event.Potion.Apply（蒙太奇内 UCNotify_SendGameplayEvent 发出）→ 服务器验库存
 *     扣药 + 施回复 GE——被打断/取消则事件未发 = 不扣药不加血（魂类语义）
 *  4. 蒙太奇完成/被打断/被取消 → EndAbility 清减速（速度经 CMC 插值自然回弹）
 *
 * 互斥：ctor 挂 Status.Drinking（Owned+Blocked），喝药期间连按/换键拒绝再激活；
 * CanActivateAbility 另有硬闸直查 ASC 标签兜底（BP 子类编辑容器会整体覆盖 ctor 默认值，
 * 与 UCBaseEnemyAttack 的 Attacking 互斥同款手法）
 */
UCLASS()
class ACTIONDEMO_API UCDrinkPotionAbility : public UCBaseAbility
{
	GENERATED_BODY()

public:
	UCDrinkPotionAbility();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	                             const FGameplayAbilityActorInfo* ActorInfo,
	                             const FGameplayAbilityActivationInfo ActivationInfo,
	                             const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle,
	                        const FGameplayAbilityActorInfo* ActorInfo,
	                        const FGameplayAbilityActivationInfo ActivationInfo,
	                        bool bReplicateEndAbility,
	                        bool bWasCancelled) override;

protected:
	/** 生效帧事件回调：服务器扣库存 + 施回复 GE */
	UFUNCTION()
	void OnApplyEventReceived(FGameplayEventData Payload);

	/** 服务器结算：扣库存（失败静默跳过）+ 施回复 GE */
	void ApplyPotionEffect();

	// 蒙太奇状态回调
	UFUNCTION()
	void OnMontageCompleted();

	UFUNCTION()
	void OnMontageInterrupted();

	UFUNCTION()
	void OnMontageCancelled();

	UFUNCTION()
	void OnMontageBlendOut();

public:
	/** 药水类型（决定扣哪份库存） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Potion")
	EPotionType PotionType = EPotionType::HP;

	/** 药瓶模型（激活时推送给角色复制，各端 OnRep 应用到药瓶组件） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Potion")
	TObjectPtr<UStaticMesh> BottleMesh;

	/** 药瓶相对 hand_l_Drink socket 的微调变换（不同瓶型握感差异） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Potion")
	FTransform BottleRelativeTransform = FTransform::Identity;

	/** 生效时施加的回复 GE（GE_DrinkHpPotion / GE_DrinkManaPotion；回复量在 GE/CT_Potion 侧配置） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Potion")
	TSubclassOf<UGameplayEffect> HealEffectClass;

	/** 喝药蒙太奇（两资产共用 AM_DrinkPotion1；DefaultSlot 全身——受击 PlayAnimMontage 全停顶替=可被打断） */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Potion")
	TObjectPtr<UAnimMontage> MontageToPlay;

private:
	/** 生效帧是否已结算（WaitGameplayEvent OnlyTriggerOnce 之外的双保险） */
	bool bPotionApplied = false;

	UPROPERTY()
	TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;

	UPROPERTY()
	TObjectPtr<UAbilityTask_WaitGameplayEvent> WaitApplyEventTask;
};
