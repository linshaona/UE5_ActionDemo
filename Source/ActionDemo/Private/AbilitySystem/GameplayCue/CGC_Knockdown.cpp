// make by linshao

#include "AbilitySystem/GameplayCue/CGC_Knockdown.h"

#include "Camera/CameraShakeBase.h"
#include "Character/CBaseCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"

bool UCGC_Knockdown::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	ACBaseCharacter* BaseChar = Cast<ACBaseCharacter>(MyTarget);
	if (!BaseChar)
	{
		UE_LOG(LogTemp, Warning, TEXT("[KnockdownCue] OnExecute 目标转换失败: %s"), *GetNameSafe(MyTarget));
		return false;
	}

	// 倒地时长：GA_PoiseBreak 随参数下发（服务器权威值）；参数缺失时用本资产兜底值
	float Duration = Parameters.NormalizedMagnitude;
	if (Duration <= 0.0f)
	{
		Duration = FallbackDuration;
	}

	// 破韧瞬间粒子/音效/震屏反馈
	{
		FVector SpawnLoc = BaseChar->GetActorLocation();
		if (KnockdownVFXSocket != NAME_None && BaseChar->GetMesh() && BaseChar->GetMesh()->DoesSocketExist(KnockdownVFXSocket))
		{
			SpawnLoc = BaseChar->GetMesh()->GetSocketLocation(KnockdownVFXSocket);
		}
		SpawnLoc += KnockdownVFXOffset;

		if (KnockdownVFX)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				BaseChar->GetWorld(), KnockdownVFX, SpawnLoc, BaseChar->GetActorRotation(), KnockdownVFXScale, true, true);
		}
		if (KnockdownSound)
		{
			UGameplayStatics::PlaySoundAtLocation(BaseChar, KnockdownSound, SpawnLoc);
		}
		if (KnockdownCameraShake && KnockdownShakeOuterRadius > 0.0f)
		{
			UGameplayStatics::PlayWorldCameraShake(
				BaseChar, KnockdownCameraShake, SpawnLoc, 300.0f, KnockdownShakeOuterRadius, 1.0f);
		}
	}

	// 各端本地：锁移动 + 播倒地蒙太奇 + 起身定时器（到期跳蒙太奇 End 段起身；内部有死亡守卫与移动锁幂等守卫）。
	// 蒙太奇缺失时退化为 OutlineOverlay 彩色轮廓兜底（代替动画），同样由起身定时器清除
	BaseChar->BeginKnockdownPresentation(KnockdownMontage, Duration, OutlineOverlay);
	return true;
}
