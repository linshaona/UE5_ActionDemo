// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/PlayerState.h"
#include "CPlayerState.generated.h"

class UAttributeSet;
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
};
