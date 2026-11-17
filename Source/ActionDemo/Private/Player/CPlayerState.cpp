// make by linshao


#include "Player/CPlayerState.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/CAbilitySystemComponent.h"
#include "AbilitySystem/CBaseAttributeSet.h"
#include "AbilitySystem/CPlayerAttributeSet.h"
#include "AbilitySystem/Abilities/Player/CDrinkPotionAbility.h"
#include "GameplayTags/Tags.h"
#include "Net/UnrealNetwork.h"

namespace
{
	FGameplayAttribute GetPotionCountAttribute(EPotionType Type)
	{
		switch (Type)
		{
		case EPotionType::HP:
			return UCPlayerAttributeSet::GetHpPotionCountAttribute();
		case EPotionType::BP:
			return UCPlayerAttributeSet::GetManaPotionCountAttribute();
		default:
			return FGameplayAttribute();
		}
	}
}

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
}

void ACPlayerState::BeginPlay()
{
	Super::BeginPlay();

	AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UCPlayerAttributeSet::GetHpPotionCountAttribute())
		.AddUObject(this, &ThisClass::HandlePotionCountChanged);
	AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UCPlayerAttributeSet::GetManaPotionCountAttribute())
		.AddUObject(this, &ThisClass::HandlePotionCountChanged);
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

}

int32 ACPlayerState::GetHpPotionCount() const
{
	return GetPotionCount(EPotionType::HP);
}

int32 ACPlayerState::GetManaPotionCount() const
{
	return GetPotionCount(EPotionType::BP);
}

int32 ACPlayerState::GetPotionCount(const EPotionType Type) const
{
	const FGameplayAttribute Attribute = GetPotionCountAttribute(Type);
	return Attribute.IsValid() ? FMath::RoundToInt(AbilitySystemComponent->GetNumericAttribute(Attribute)) : 0;
}

bool ACPlayerState::ConsumeHpPotion()
{
	return ConsumePotion(EPotionType::HP);
}

bool ACPlayerState::ConsumeManaPotion()
{
	return ConsumePotion(EPotionType::BP);
}

bool ACPlayerState::ConsumePotion(const EPotionType Type)
{
	if (!HasAuthority())
	{
		return false;
	}

	const FGameplayAttribute Attribute = GetPotionCountAttribute(Type);
	if (!Attribute.IsValid())
	{
		return false;
	}

	const float Count = AbilitySystemComponent->GetNumericAttributeBase(Attribute);
	if (Count < 1.0f)
	{
		return false;
	}

	AbilitySystemComponent->SetNumericAttributeBase(Attribute, Count - 1.0f);
	return true;
}

void ACPlayerState::HandlePotionCountChanged(const FOnAttributeChangeData& ChangeData)
{
	OnPotionCountChanged.Broadcast(GetHpPotionCount(), GetManaPotionCount());
}
