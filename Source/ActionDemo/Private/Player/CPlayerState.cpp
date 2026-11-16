// make by linshao


#include "Player/CPlayerState.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/CAbilitySystemComponent.h"
#include "AbilitySystem/CBaseAttributeSet.h"
#include "AbilitySystem/CPlayerAttributeSet.h"
#include "AbilitySystem/Abilities/Player/CDrinkPotionAbility.h"
#include "GameplayTags/Tags.h"
#include "Net/UnrealNetwork.h"

ACPlayerState::ACPlayerState()
{
	SetNetUpdateFrequency(100.0f);
	
	AbilitySystemComponent = CreateDefaultSubobject<UCAbilitySystemComponent>("AbilitySystemComponent");
	AbilitySystemComponent -> SetIsReplicated(true);
	
	//客户端的表现形式设置
	AbilitySystemComponent -> SetReplicationMode(EGameplayEffectReplicationMode::Mixed);


	AttributeSet = CreateDefaultSubobject<UCPlayerAttributeSet>("AttributeSet");
}

UAbilitySystemComponent* ACPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void ACPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ACPlayerState, TeamId);
	DOREPLIFETIME(ACPlayerState, HpPotionCount);
	DOREPLIFETIME(ACPlayerState, ManaPotionCount);
}

void ACPlayerState::BeginPlay()
{
	Super::BeginPlay();

	// 开局按可配置默认值发药（在客户端不执行，数量以服务器复制为准）
	RefillPotions();
}

void ACPlayerState::ResetForRespawn()
{
	if (!HasAuthority() || !AbilitySystemComponent)
	{
		return;
	}

	// UE_LOG(LogTemp, Display, TEXT("[REV-DBG][Server] ResetForRespawn (tag clear + health refill), PS=%s"), *GetNameSafe(this));

	// 清除死亡标签（GA_Dead 以 LooseTag 标记，跨 pawn 存活，需显式移除以解锁技能与输入）
	// 带复制状态：服务端清零后随复制同步清掉各端的计数
	AbilitySystemComponent->RemoveLooseGameplayTag(CTags::Status::Dead, 1, EGameplayTagReplicationState::TagAndCountToAll);

	// 回满血（重生后的新 pawn PossessedBy 还会再走一次 InitializeAttributes 兜底）
	if (UCBaseAttributeSet* BaseAS = Cast<UCBaseAttributeSet>(AttributeSet))
	{
		// const float HealthBefore = BaseAS->GetHealth();
		const float MaxHealth = BaseAS->GetMaxHealth();
		if (MaxHealth > 0.0f)
		{
			AbilitySystemComponent->SetNumericAttributeBase(UCBaseAttributeSet::GetHealthAttribute(), MaxHealth);
		}
		// UE_LOG(LogTemp, Display, TEXT("[REV-DBG][Server] ResetForRespawn HP %.1f -> %.1f (Max %.1f), DeadTag left=%d"),
		// 	HealthBefore, BaseAS->GetHealth(), MaxHealth, AbilitySystemComponent->GetTagCount(CTags::Status::Dead));
	}

	// 复活时药水回满（魂类原素瓶规则：single 的 RequestPlayerRespawn 与 coop 检查点复活都经复活原语 RespawnAtTransform 走到这里）
	RefillPotions();
}

bool ACPlayerState::ConsumeHpPotion()
{
	if (!HasAuthority() || HpPotionCount <= 0)
	{
		return false;
	}
	SetHpPotionCount(HpPotionCount - 1);
	return true;
}

bool ACPlayerState::ConsumeManaPotion()
{
	if (!HasAuthority() || ManaPotionCount <= 0)
	{
		return false;
	}
	SetManaPotionCount(ManaPotionCount - 1);
	return true;
}

bool ACPlayerState::ConsumePotion(const EPotionType Type)
{
	switch (Type)
	{
	case EPotionType::HP:
		return ConsumeHpPotion();
	case EPotionType::BP:
		return ConsumeManaPotion();
	default:
		return false;
	}
}

void ACPlayerState::RefillPotions()
{
	if (!HasAuthority())
	{
		return;
	}
	SetHpPotionCount(DefaultPotionCount);
	SetManaPotionCount(DefaultPotionCount);
}

void ACPlayerState::SetHpPotionCount(const int32 NewCount)
{
	if (HpPotionCount == NewCount)
	{
		return;
	}
	HpPotionCount = NewCount;
	// standalone/listen server 上属性改动不触发 OnRep，手动调用保证 UI 广播
	OnRep_HpPotionCount();
}

void ACPlayerState::SetManaPotionCount(const int32 NewCount)
{
	if (ManaPotionCount == NewCount)
	{
		return;
	}
	ManaPotionCount = NewCount;
	OnRep_ManaPotionCount();
}

void ACPlayerState::OnRep_HpPotionCount()
{
	OnPotionCountChanged.Broadcast(HpPotionCount, ManaPotionCount);
}

void ACPlayerState::OnRep_ManaPotionCount()
{
	OnPotionCountChanged.Broadcast(HpPotionCount, ManaPotionCount);
}

