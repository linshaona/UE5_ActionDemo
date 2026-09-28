// make by linshao

#include "AbilitySystem/GameplayCue/CGC_Knockdown.h"

#include "Character/CBaseCharacter.h"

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

	// 各端本地：锁移动 + 播倒地蒙太奇 + 起身定时器（内部有死亡守卫与移动锁幂等守卫）
	BaseChar->BeginKnockdownPresentation(KnockdownMontage, KnockdownGetupMontage, Duration);
	return true;
}
