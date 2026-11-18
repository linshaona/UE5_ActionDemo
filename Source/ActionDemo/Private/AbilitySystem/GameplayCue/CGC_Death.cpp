// make by linshao

#include "AbilitySystem/GameplayCue/CGC_Death.h"

#include "Character/CBaseCharacter.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"
#include "GameplayTags/Tags.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"

UCGC_Death::UCGC_Death()
{
}

UAnimMontage* UCGC_Death::ResolveDeathMontage(const bool bLargeDeath) const
{
	UAnimMontage* Montage = bLargeDeath ? LargeDeathMontage.Get() : NormalDeathMontage.Get();
	if (!Montage)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CGC_Death] 死亡蒙太奇未配置(%s)，请在 GC_Death 蓝图中赋值"),
			bLargeDeath ? TEXT("Large") : TEXT("Normal"));
	}

	return Montage;
}

bool UCGC_Death::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	// OnExecute 会在服务器与所有客户端本地各执行一次，无需按 Role 区分
	ACBaseCharacter* TargetCharacter = Cast<ACBaseCharacter>(MyTarget);
	if (!TargetCharacter)
	{
		return false;
	}

	// 0. 死亡瞬间粒子/音效表现
	{
		FVector SpawnLoc = TargetCharacter->GetActorLocation();
		if (DeathVFXSocket != NAME_None && TargetCharacter->GetMesh() && TargetCharacter->GetMesh()->DoesSocketExist(DeathVFXSocket))
		{
			SpawnLoc = TargetCharacter->GetMesh()->GetSocketLocation(DeathVFXSocket);
		}
		SpawnLoc += DeathVFXOffset;

		if (DeathVFX)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				TargetCharacter->GetWorld(), DeathVFX, SpawnLoc, TargetCharacter->GetActorRotation());
		}
		if (DeathSound)
		{
			UGameplayStatics::PlaySoundAtLocation(TargetCharacter, DeathSound, SpawnLoc);
		}
	}

	// 1. RawMagnitude 编码死亡类型 (0=普通, >=1=大击杀)，大击杀蒙太奇缺失时回退普通
	const bool bLargeDeath = Parameters.RawMagnitude >= 1.0f;

	UAnimMontage* MontageToPlay = ResolveDeathMontage(bLargeDeath);
	if (!MontageToPlay && bLargeDeath)
	{
		MontageToPlay = ResolveDeathMontage(false);
	}

	// 2. 本端本地播放死亡蒙太奇
	float MontageDuration = 0.0f;
	if (MontageToPlay)
	{
		MontageDuration = TargetCharacter->PlayAnimMontage(MontageToPlay, 1.0f);
		if (MontageDuration < 0.0f)
		{
			UE_LOG(LogTemp, Warning, TEXT("[CGC_Death] %s 播放失败（AnimInstance 无效或蒙太奇不兼容当前角色）"), *GetNameSafe(MontageToPlay));
			MontageDuration = 0.0f;
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[CGC_Death] 未找到可用的死亡蒙太奇，跳过动画直接进布娃娃"));
	}

	// 3. NormalizedMagnitude > 0 表示进入布娃娃：
	//    在蒙太奇结束前提前切入——蒙太奇一停 Mesh 会 blend 回 AnimBP 的站立 Idle（没有死亡态），
	//    等完整时长到点再切物理会出现"先站起来再瘫倒"；死亡动画最后十几帧本就是倒地姿态，
	//    让布娃娃提前接管即可无缝衔接。蒙太奇缺失/播放失败时给短暂延迟兜底。
	constexpr float RagdollLeadTime = 0.4f;
	const float RagdollDelay = MontageDuration > 0.0f
		? FMath::Max(MontageDuration - RagdollLeadTime, 0.0f)
		: 0.75f;
	if (Parameters.NormalizedMagnitude > 0.0f && !bDestroyAfterDeath)
	{
		FTimerHandle RagdollTimerHandle;
		TargetCharacter->GetWorldTimerManager().SetTimer(
			RagdollTimerHandle,
			FTimerDelegate::CreateWeakLambda(TargetCharacter, [TargetCharacter]()
			{
				if (IsValid(TargetCharacter))
				{
					TargetCharacter->EnableRagdollPhysics();
				}
			}),
			RagdollDelay,
			false
		);
	}

	// 4. 播到 DestroyAtMontageRatio 比例即销毁角色（仅服务器执行 Destroy，各端本地在销毁前一瞬生成消散粒子掩护闪没）
	if (bDestroyAfterDeath)
	{
		const float DestroyDelayTime = MontageDuration > 0.0f
			? MontageDuration * DestroyAtMontageRatio + DestroyDelay
			: FMath::Max(DestroyDelay, 0.5f);

		if (CorpseDissolveVFX)
		{
			const float DissolveTime = FMath::Max(DestroyDelayTime - 0.06f, 0.01f);
			UNiagaraSystem* DissolveAsset = CorpseDissolveVFX.Get();
			FTimerHandle DissolveTimerHandle;
			TargetCharacter->GetWorldTimerManager().SetTimer(
				DissolveTimerHandle,
				FTimerDelegate::CreateWeakLambda(TargetCharacter, [TargetCharacter, DissolveAsset]()
				{
					if (IsValid(TargetCharacter) && DissolveAsset)
					{
						const FVector CorpseLoc = TargetCharacter->GetMesh()
							? TargetCharacter->GetMesh()->GetComponentLocation()
							: TargetCharacter->GetActorLocation();
						UNiagaraFunctionLibrary::SpawnSystemAtLocation(
							TargetCharacter->GetWorld(), DissolveAsset, CorpseLoc, TargetCharacter->GetActorRotation());
					}
				}),
				DissolveTime,
				false
			);
		}

		if (MyTarget->HasAuthority())
		{
			FTimerHandle DestroyTimerHandle;
			TargetCharacter->GetWorldTimerManager().SetTimer(
				DestroyTimerHandle,
				FTimerDelegate::CreateWeakLambda(TargetCharacter, [TargetCharacter]()
				{
					if (IsValid(TargetCharacter))
					{
						TargetCharacter->Destroy();
					}
				}),
				DestroyDelayTime,
				false
			);
		}
	}

	return true;
}
