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

	// 1. 生成点计算（共享 helper：插槽优先取插座位置与朝向 → 角色位置+前右上偏移兜底）；
	//    bUseActorForward：插座只定位置、朝向覆盖为角色 ActorRotation（动画骨骼插座朝向不可预期的兜底）
	FVector SpawnLocation;
	FRotator SpawnRotation;
	UCCombatDamageLibrary::CalcWeaponSpawnTransform(OwnerActor, SpawnSocketName, SpawnOffset, SpawnLocation, SpawnRotation);
	if (bUseActorForward && SpawnSocketName != NAME_None)
	{
		SpawnRotation = OwnerActor->GetActorRotation();
	}

	// 2. 反查施放者当前激活的攻击 GA（IRemoteDamageProvider）：伤害参数包 / 数量覆盖 / 瞄准点覆盖。
	//    敌人攻击 GA 被 Attacking 状态锁串行化，同一时刻唯一，反查不会拿错；
	//    无 GA 的演出蒙太奇查不到 Provider，弹体走 BP 默认值自举。
	//    GetRemoteSpawnCount / GetRemoteAimLocation 是接口 BlueprintNativeEvent——C++ 只能走
	//    Execute_ 分发，直接虚调会命中 UHT 生成的断言桩（Do not directly call Event functions in Interfaces）
	bool bHaveInjectedParams = false;
	FCDamageEffectParams InjectedParams;
	int32 OverrideSpawnCount = -1;
	FVector OverrideAimLocation = FVector::ZeroVector;
	bool bHasOverrideAim = false;
	if (bQueryActiveGAParams)
	{
		if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor))
		{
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
				InjectedParams = Provider->GetRemoteDamageParams();
				OverrideSpawnCount = IRemoteDamageProvider::Execute_GetRemoteSpawnCount(AbilityInstance);
				bHasOverrideAim = IRemoteDamageProvider::Execute_GetRemoteAimLocation(AbilityInstance, OverrideAimLocation);
				bHaveInjectedParams = true;
				break;
			}
			}
		}
	}

	// 3. 瞄准点覆盖：激活 GA 报告了瞄准点时，初向改指 (瞄准点 - 生成点)——BT 把瞄准位置写进
	//    黑板键、GA 开启 bAimAtBlackboardLocation 即可让任意插座/角色朝向让位于战术指向；
	//    必须在调试可视化之前完成，箭头才如实反映最终弹道
	if (bHasOverrideAim)
	{
		const FVector Dir = OverrideAimLocation - SpawnLocation;
		if (!Dir.IsNearlyZero())
		{
			SpawnRotation = Dir.Rotation();
		}
	}

	// 4. 调试可视化：生成点盒形线框 + 朝向箭头 + 标注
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

	// 5. GAS 事件模式：只发事件由监听 GA 生成（动态参数场景），本通知到此为止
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

	// 6. 直出模式：仅权威端生成（弹体 bReplicates，客户端经复制看表现）
	if (!SpawnClass.Get() || !OwnerActor->HasAuthority()) return;

	UWorld* World = OwnerActor->GetWorld();
	if (!World) return;

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = OwnerActor;
	SpawnParams.Instigator = Cast<APawn>(OwnerActor);
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 7. 批量生成：生效数量 = GA 实时覆盖(>=1) > 通知静态 SpawnCount；N>1 时第 i 发初向绕 Z 轴
	//    在 ±SpawnFanHalfAngle 内等角张开（扇形），各发等待点排成弧线悬停阵、各自独立锁定起飞；
	//    同帧互相重叠不引爆（触碰预检仅认存活角色）
	const int32 Count = FMath::Max(1, OverrideSpawnCount >= 1 ? OverrideSpawnCount : SpawnCount);
	for (int32 SpawnIndex = 0; SpawnIndex < Count; ++SpawnIndex)
	{
		FRotator ActorRotation = SpawnRotation;
		if (Count > 1)
		{
			const float Alpha = static_cast<float>(SpawnIndex) / static_cast<float>(Count - 1);
			ActorRotation.Yaw += FMath::Lerp(-SpawnFanHalfAngle, SpawnFanHalfAngle, Alpha);
		}

		ACRemoteDamageActor* SpawnedActor = World->SpawnActor<ACRemoteDamageActor>(SpawnClass, SpawnLocation, ActorRotation, SpawnParams);
		if (!SpawnedActor) continue;

		if (bHaveInjectedParams)
		{
			SpawnedActor->InitializeRemoteDamage(InjectedParams);
		}
	}
}
