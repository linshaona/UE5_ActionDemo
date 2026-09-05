// make by linshao



#include "Character/CBaseEnemyCharacter.h"

#include "AbilitySystem/CAbilitySystemComponent.h"
#include "AbilitySystem/CBaseAttributeSet.h"
#include "Components/CCombatComponent.h"
#include "Enemy/CBaseEnemyController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Utils/UCustomDefinition.h"


// Sets default values
ACBaseEnemyCharacter::ACBaseEnemyCharacter()
{
	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.

	bReplicates = true;

	Tags.Add(EnemyTag);

	PrimaryActorTick.bCanEverTick = false;

	// 旋转朝向配置：不跟随控制器旋转，跟随移动方向旋转
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	if (GetCharacterMovement())
	{
		GetCharacterMovement()->bOrientRotationToMovement = true;
		GetCharacterMovement()->RotationRate = FRotator(0.f, 600.f, 0.f);
	}

	AbilitySystemComponent = CreateDefaultSubobject<UCAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	// Full：AI 敌人不属于任何客户端（无 Owner 连接），Minimal/Mixed 只会把 GE/属性同步给 owning client，
	// 远端客户端将拿不到敌人血量与 Dead 标签（HUD 血条、锁定死亡判定失效）；Full 对全端复制完整信息
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Full);

	AttributeSet = CreateDefaultSubobject<UCBaseAttributeSet>("AttributeSet");//这里后面换成敌人的attributeset

	CombatComp = CreateDefaultSubobject<UCCombatComponent>(TEXT("CombatComponent"));
}

UAbilitySystemComponent* ACBaseEnemyCharacter::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

UAttributeSet* ACBaseEnemyCharacter::GetAttributeSet() const
{
	return AttributeSet;
}

void ACBaseEnemyCharacter::OnDied()
{
	Super::OnDied();

	// 尸体定时销毁（服务端权威，Destroy 复制到各端），防止布娃娃尸体无限堆积
	if (HasAuthority() && CorpseLifeSpan > 0.0f)
	{
		SetLifeSpan(CorpseLifeSpan);
	}
}

void ACBaseEnemyCharacter::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	
}


void ACBaseEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (IsValid(AbilitySystemComponent))
	{
		// 1. 绑定 ActorInfo（AI 敌人 OwnerActor 和 AvatarActor 均为 this）
		AbilitySystemComponent->InitAbilityActorInfo(this, this);

		// 监听生命值变化以维护存活标记
		BindHealthChangeListener();

		// 2. 广播初始化委托供 UI / 蓝图绑定
		OnASCInitialized.Broadcast(AbilitySystemComponent, AttributeSet);

		// 3. 仅在服务端初始化属性与初始技能
		if (HasAuthority())
		{
			InitializeAttributes();
			GiveStartupAbilities();
		}
	}
}


void ACBaseEnemyCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}


void ACBaseEnemyCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
}


