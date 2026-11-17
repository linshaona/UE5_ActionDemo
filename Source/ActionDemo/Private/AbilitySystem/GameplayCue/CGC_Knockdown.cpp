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

	// [POISE-DBG] cue 执行成功打点（OnExecute 只有失败才打日志，成功路径静默——补一条便于排查表现层）
	UE_LOG(LogTemp, Warning, TEXT("[POISE-DBG] [KnockdownCue] OnExecute OK: target=%s montage=%s outline=%s duration=%.2f"),
		*GetNameSafe(MyTarget),
		KnockdownMontage ? *KnockdownMontage->GetName() : TEXT("None"),
		OutlineOverlay ? *OutlineOverlay->GetName() : TEXT("None"),
		Duration);

	// 各端本地：锁移动 + 播倒地蒙太奇 + 起身定时器（到期跳蒙太奇 End 段起身；内部有死亡守卫与移动锁幂等守卫）。
	// 蒙太奇缺失时退化为 OutlineOverlay 彩色轮廓兜底（代替动画），同样由起身定时器清除
	BaseChar->BeginKnockdownPresentation(KnockdownMontage, Duration, OutlineOverlay);
	return true;
}
