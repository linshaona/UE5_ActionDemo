// make by linshao

#include "AbilitySystem/GameplayCue/CGC_Knockup.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Character/CBaseCharacter.h"
#include "Damage/CDamageTypes.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"

bool UCGC_Knockup::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	ACBaseCharacter* BaseChar = Cast<ACBaseCharacter>(MyTarget);
	ACharacter* TargetCharacter = Cast<ACharacter>(MyTarget);
	if (!BaseChar || !TargetCharacter)
	{
		UE_LOG(LogTemp, Warning, TEXT("[KnockupCue] OnExecute 目标转换失败: %s"), *GetNameSafe(MyTarget));
		return false;
	}

	// UE_LOG(LogTemp, Display, TEXT("[KnockupCue] OnExecute 执行: 目标=%s, cue配置击飞蒙太奇=%s, 起身蒙太奇=%s"),
	// 	*MyTarget->GetName(), *GetNameSafe(KnockupMontage), *GetNameSafe(KnockupGetupMontage));

	// 击飞瞬间粒子/音效表现
	{
		const FVector SpawnLoc = TargetCharacter->GetActorLocation() + KnockupVFXOffset;
		if (KnockupVFX)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				TargetCharacter->GetWorld(), KnockupVFX, SpawnLoc, TargetCharacter->GetActorRotation());
		}
		if (KnockupSound)
		{
			UGameplayStatics::PlaySoundAtLocation(TargetCharacter, KnockupSound, SpawnLoc);
		}
	}

	// 各端本地置位击飞状态（服务器值随后复制对齐；落地由 Landed/OnRep 解除并触发跳落地段，
	// 受击表现层据此静默受击蒙太奇）。死亡目标忽略——致死一击不派发本 Cue
	BaseChar->BeginLaunchState();

	if (UAnimMontage* Montage = GetKnockupMontage(MyTarget))
	{
		// 诊断：dump 分段与 notify 布局——定位 PlayGetup/无敌窗口 notify 的实际触发时间，
		// 以及 Loop 段是否自循环（NextSection 应等于自身）
		// for (const FCompositeSection& Section : Montage->CompositeSections)
		// {
		// 	UE_LOG(LogTemp, Display, TEXT("[KnockupCue] 蒙太奇[%s] 分段[%s] 起点=%.2f 下一段=%s"),
		// 		*Montage->GetName(), *Section.SectionName.ToString(),
		// 		Section.GetTime(), *Section.NextSectionName.ToString());
		// }
		// for (const FAnimNotifyEvent& Notify : Montage->Notifies)
		// {
		// 	const FString NotifyClassName = Notify.Notify
		// 		? Notify.Notify->GetName()
		// 		: (Notify.NotifyStateClass ? Notify.NotifyStateClass->GetName() : Notify.NotifyName.ToString());
		// 	UE_LOG(LogTemp, Display, TEXT("[KnockupCue] 蒙太奇[%s] Notify[%s] 触发=%.2f 时长=%.2f (蒙太奇总长=%.2f)"),
		// 		*Montage->GetName(), *NotifyClassName, Notify.GetTriggerTime(), Notify.Duration, Montage->GetPlayLength());
		// }

		// 蒙太奇引用回写到角色运行时缓存：落地跳段(ACBaseCharacter::FinishKnockupMontage)与
		// 起身 Notify(UCNotify_PlayGetup) 读的是"正在播的"，不依赖任何角色侧配置
		BaseChar->CacheLaunchedMontages(Montage, KnockupGetupMontage);

		// Start 段起飞；Start→Loop 与 Loop→Loop 衔接在蒙太奇资产内，滞空任意时长停留在 Loop
		// UE_LOG(LogTemp, Display, TEXT("[KnockupCue] 播放击飞蒙太奇[%s]的 Start 段"), *Montage->GetName());
		TargetCharacter->PlayAnimMontage(Montage, 1.0f, CKnockupSections::Start);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[KnockupCue] GetKnockupMontage 返回空,跳过蒙太奇播放: 目标=%s"), *MyTarget->GetName());
	}

	return true;
}

UAnimMontage* UCGC_Knockup::GetKnockupMontage_Implementation(AActor* TargetActor) const
{
	// 本类型 cue 资产自己持有的蒙太奇（每角色类型一张 cue，各自配置）；
	// 参数保留以维持 BlueprintNativeEvent 签名，BP 子类覆盖时可按目标分支
	(void)TargetActor;
	return KnockupMontage;
}
