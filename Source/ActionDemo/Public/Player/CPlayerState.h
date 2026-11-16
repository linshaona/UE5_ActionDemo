// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/PlayerState.h"
#include "CPlayerState.generated.h"

class UAttributeSet;

// 喝药 GA 的药水类型（完整定义在 CDrinkPotionAbility.h，固定底层类型 uint8 前置声明即可作为完整类型）
enum class EPotionType : uint8;

/** 药水数量变化（服务端 setter 与客户端 OnRep 都会触发） */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPotionCountChanged, int32, HpPotionCount, int32, ManaPotionCount);

/**
 *
 */
UCLASS()
class ACTIONDEMO_API ACPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()
public:
	ACPlayerState();
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual UAttributeSet* GetAttributeSet() const { return AttributeSet; };
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;

	/** 联机队伍号：协作全员 0；PvP 对抗双方 0/1；敌人恒为 1（解析见 UCGameFunctionLibrary::GetActorTeamId） */
	UFUNCTION(BlueprintPure, Category = "Network")
	int32 GetTeamId() const { return TeamId; }

	/** 服务器：分配队伍号（对局 GameMode 在 PostLogin 时调用） */
	void SetTeamId(const int32 InTeamId) { TeamId = InTeamId; }

	/**
	 * 服务器：重生前清除死亡状态。
	 * ASC 挂在 PlayerState 上跨 pawn 存活，GA_Dead 添加的 Status.Dead LooseTag
	 * 不会随旧 pawn 销毁而消失，重生前必须显式移除（并回满血）
	 */
	void ResetForRespawn();

protected:
	UPROPERTY(VisibleAnywhere, Category="Abilities")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UAttributeSet> AttributeSet;

	/** 联机队伍号（复制），对局 GameMode 分配 */
	UPROPERTY(Replicated, VisibleInstanceOnly, Category = "Network")
	int32 TeamId = 0;

	// -------------------------------------------------------------------
	// 药水（喝药回 HP/Mana）：数量挂 PlayerState 跨 pawn 存活，死亡不丢
	// -------------------------------------------------------------------
public:
	/** 当前 HP 药数量 */
	UFUNCTION(BlueprintPure, Category = "Potion")
	int32 GetHpPotionCount() const { return HpPotionCount; }

	/** 当前 Mana 药数量 */
	UFUNCTION(BlueprintPure, Category = "Potion")
	int32 GetManaPotionCount() const { return ManaPotionCount; }

	/** 药水数量变化（服务端扣减与客户端 OnRep 都会广播，UI 监听此事件刷新） */
	UPROPERTY(BlueprintAssignable, Category = "Potion")
	FOnPotionCountChanged OnPotionCountChanged;

	/** 服务器：喝一口 HP 药，数量>0 时扣 1 并返回 true */
	UFUNCTION(BlueprintCallable, Category = "Potion")
	bool ConsumeHpPotion();

	/** 服务器：喝一口 Mana 药，数量>0 时扣 1 并返回 true */
	UFUNCTION(BlueprintCallable, Category = "Potion")
	bool ConsumeManaPotion();

	/** 服务器：按药水类型统一扣一口（喝药 GA 生效帧调用；C++ 专用入口，数量>0 才扣） */
	bool ConsumePotion(const EPotionType Type);

	/** 服务器：把两种药水补满到 DefaultPotionCount（复活时调用） */
	void RefillPotions();

protected:
	/** 初始/回满的药水数量（BP_PlayerState 类默认值可改） */
	UPROPERTY(EditDefaultsOnly, Category = "Potion")
	int32 DefaultPotionCount = 2;

	/** 当前 HP 药数量（复制） */
	UPROPERTY(ReplicatedUsing = OnRep_HpPotionCount, BlueprintReadOnly, Category = "Potion")
	int32 HpPotionCount = 0;

	/** 当前 Mana 药数量（复制） */
	UPROPERTY(ReplicatedUsing = OnRep_ManaPotionCount, BlueprintReadOnly, Category = "Potion")
	int32 ManaPotionCount = 0;

	UFUNCTION()
	void OnRep_HpPotionCount();

	UFUNCTION()
	void OnRep_ManaPotionCount();

	/** 服务器：统一数量入口，本地手动调 OnRep（standalone/listen server 上 OnRep 不自动执行） */
	void SetHpPotionCount(const int32 NewCount);
	void SetManaPotionCount(const int32 NewCount);
};
