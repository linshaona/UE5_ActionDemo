// Fill out your copyright notice in the Description page of Project Settings.


#include "ActionDemo/Public/Character/CBaseCharacter.h"

#include "AbilitySystemComponent.h"
#include "GameplayAbilitySpec.h"
#include "MaterialStatsCommon.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"


/*// Sets default values
ACBaseCharacter::ACBaseCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	
	
}*/

ACBaseCharacter::ACBaseCharacter(const FObjectInitializer& ObjectInitializer): Super(ObjectInitializer)
{
	
	PrimaryActorTick.bCanEverTick = false;
	
	//更新和刷新骨骼变化
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	
}


void ACBaseCharacter::BeginPlay()
{
	Super::BeginPlay();
	

}

void ACBaseCharacter::GiveStartupAbilities()
{
	if (!IsValid(GetAbilitySystemComponent())) return;

	for (const auto& Ability : StartupAbilities)
	{
		if (Ability)
		{
			FGameplayAbilitySpec AbilitySpec = FGameplayAbilitySpec(Ability);
			GetAbilitySystemComponent()->GiveAbility(AbilitySpec);
			// UE_LOG(LogTemp, Display, TEXT("[%s] Granted Startup Ability: %s"), *GetName(), *Ability->GetName());
		}
	}
	// UE_LOG(LogTemp, Display, TEXT("[%s] GiveStartupAbilities completed (Total: %d)"), *GetName(), StartupAbilities.Num());
}

void ACBaseCharacter::InitializeAttributes() const
{
	if (!IsValid(GetAbilitySystemComponent())) return;
	
	if (!IsValid(InitializeAttributesEffect))
	{
		// UE_LOG(LogTemp, Warning, TEXT("[%s] InitializeAttributesEffect 未配置，跳过属性初始化！"), *GetName());
		return;
	}
	
	FGameplayEffectContextHandle ContextHandle = GetAbilitySystemComponent()->MakeEffectContext();
	FGameplayEffectSpecHandle SpecHandle = GetAbilitySystemComponent()->MakeOutgoingSpec(InitializeAttributesEffect,1.0f,ContextHandle);
	GetAbilitySystemComponent()->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

void ACBaseCharacter::OnHealthChanged(const FOnAttributeChangeData& AttributeChangeData)
{
	if (AttributeChangeData.NewValue <= 0.0f)
	{
		//HandleDeath();
	}
}


void ACBaseCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}


void ACBaseCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
}

void ACBaseCharacter::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	DOREPLIFETIME(ACBaseCharacter, bAlive);
}

UAbilitySystemComponent* ACBaseCharacter::GetAbilitySystemComponent() const
{
	return nullptr;
}



void ACBaseCharacter::OnRep_Alive()
{
	//TO DO 增加死亡表现
}

