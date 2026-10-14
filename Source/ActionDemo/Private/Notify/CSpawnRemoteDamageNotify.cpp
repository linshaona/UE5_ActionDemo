// make by linshao

#include "Notify/CSpawnRemoteDamageNotify.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/GameplayAbility.h"
#include "GameplayAbilitySpec.h"
#include "Gameobjects/CRemoteDamageActor.h"
#include "AbilitySystem/IRemoteDamageProvider.h"
#include "Damage/CCombatDamageLibrary.h"
#include "GameplayTags/Tags.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

UCSpawnRemoteDamageNotify::UCSpawnRemoteDamageNotify()
{
	// GAS 模式默认沿用投射物生成事件 Tag（监听 GA 与存量链路一致）
	EventTag = CTags::Event::Combat::SpawnProjectile;

#if WITH_EDITORONLY_DATA
	NotifyColor = FColor(255, 215, 0, 255); // 金色 (Gold)
#endif
}

FString UCSpawnRemoteDamageNotify::GetNotifyName_Implementation() const
{
	return TEXT("Spawn Remote Damage Actor");
}

void UCSpawnRemoteDamageNotify::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	if (!MeshComp) return;

	AActor* OwnerActor = MeshComp->GetOwner();
	if (!OwnerActor) return;

	// 1. 生成点计算（共享 helper：插槽优先取插座位姿 → 角色位置+前右上偏移兜底）
	FVector SpawnLocation;
	FRotator SpawnRotation;
	UCCombatDamageLibrary::CalcWeaponSpawnTransform(OwnerActor, SpawnSocketName, SpawnOffset, SpawnLocation, SpawnRotation);

	// 2. 调试可视化：生成点盒形线框 + 朝向箭头 + 标注
	if (bDrawDebug && MeshComp->GetWorld())
	{
		UWorld* World = MeshComp->GetWorld();
		const FQuat BoxQuat = SpawnRotation.Quaternion();

		DrawDebugBox(World, SpawnLocation, DebugBoxExtent, BoxQuat, DebugColor, false, DebugDrawDuration, 0, DebugLineThickness);
		DrawDebugDirectionalArrow(
			World,
			SpawnLocation,
			SpawnLocation + SpawnRotation.Vector() * (DebugBoxExtent.X + 80.0f),
			15.0f,
			DebugColor,
			false,
			DebugDrawDuration,
			0,
			DebugLineThickness
		);
		DrawDebugString(
			World,
			SpawnLocation + FVector(0.0f, 0.0f, DebugBoxExtent.Z + 15.0f),
			FString::Printf(TEXT("Spawn Remote Damage (Socket: %s)"), *SpawnSocketName.ToString()),
			nullptr,
			DebugColor,
			DebugDrawDuration,
			true,
			1.1f
		);
	}

	// 3. GAS 事件模式：只发事件由监听 GA 生成（动态参数场景），本通知到此为止
	if (bUseGASInstead)
	{
		UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor);
		if (ASC && EventTag.IsValid())
		{
			FGameplayEventData Payload;
			Payload.EventTag = EventTag;
			Payload.Instigator = OwnerActor;
			Payload.Target = OwnerActor;
			Payload.ContextHandle = ASC->MakeEffectContext();

			ASC->HandleGameplayEvent(EventTag, &Payload);
		}
		return;
	}

	// 4. 直出模式：仅权威端生成（弹体 bReplicates，客户端经复制看表现）
	if (!SpawnClass.Get() || !OwnerActor->HasAuthority()) return;

	UWorld* World = OwnerActor->GetWorld();
	if (!World) return;

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = OwnerActor;
	SpawnParams.Instigator = Cast<APawn>(OwnerActor);
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ACRemoteDamageActor* SpawnedActor = World->SpawnActor<ACRemoteDamageActor>(SpawnClass, SpawnLocation, SpawnRotation, SpawnParams);
	if (!SpawnedActor) return;

	// 5. 参数注入：反查施放者当前激活的攻击 GA（IRemoteDamageProvider）取参数包。
	//    敌人攻击 GA 被 Attacking 状态锁串行化，同一时刻唯一；无 GA 的演出蒙太奇
	//    （如 BossIntro CG 直播 PlayAnimMontage）查不到 Provider，弹体走 BP 默认值自举
	if (!bQueryActiveGAParams) return;

	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor);
	if (!ASC) return;

	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		if (!Spec.IsActive()) continue;

		UGameplayAbility* AbilityInstance = Spec.GetPrimaryInstance();
		if (!AbilityInstance)
		{
			AbilityInstance = Spec.Ability.Get();
		}
		if (IRemoteDamageProvider* Provider = Cast<IRemoteDamageProvider>(AbilityInstance))
		{
			SpawnedActor->InitializeRemoteDamage(Provider->GetRemoteDamageParams());
			break;
		}
	}
}
