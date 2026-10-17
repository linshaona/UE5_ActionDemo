// make by linshao

#include "AbilitySystem/GameplayCue/CGC_Death.h"

#include "Character/CBaseCharacter.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"
#include "GameplayTags/Tags.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"

UCGC_Death::UCGC_Death()
{
	// 绑定 GameplayCue 标签 (以 GameplayCue. 开头)
	//GameplayCueTag = CTags::GameplayCue::Combat::Dead;

	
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

	/* [DEATH-DBG] 临时诊断：确认各端是否执行、目标角色与网络角色
	UE_LOG(LogTemp, Display, TEXT("[DEATH-DBG] OnExecute world=%s target=%s NetMode=%d LocalRole=%d Raw=%.1f Norm=%.1f"),
		MyTarget && MyTarget->GetWorld() ? *MyTarget->GetWorld()->GetName() : TEXT("NoWorld"),
		*GetNameSafe(MyTarget),
		static_cast<int32>(MyTarget->GetNetMode()),
		static_cast<int32>(MyTarget->GetLocalRole()),
		Parameters.RawMagnitude,
		Parameters.NormalizedMagnitude);
	*/

	// [DEATH-DBG] 临时诊断
	UE_LOG(LogTemp, Display, TEXT("[DEATH-DBG] GC OnExecute: target=%s Raw=%.1f Norm=%.1f destroy=%d"),
		*GetNameSafe(MyTarget), Parameters.RawMagnitude, Parameters.NormalizedMagnitude, bDestroyAfterDeath ? 1 : 0);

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
		/* [DEATH-DBG] 播放前状态采样
		UAnimInstance* PreAnimInst = TargetCharacter->GetMesh() ? TargetCharacter->GetMesh()->GetAnimInstance() : nullptr;
		UE_LOG(LogTemp, Display, TEXT("[DEATH-DBG] world=%s play %s | AnimInst=%s AnyMontageBefore=%d GlobalAnimRateScale=%.2f"),
			MyTarget->GetWorld() ? *MyTarget->GetWorld()->GetName() : TEXT("NoWorld"),
			*GetNameSafe(MontageToPlay),
			PreAnimInst ? TEXT("Valid") : TEXT("NULL"),
			(PreAnimInst && PreAnimInst->IsAnyMontagePlaying()) ? 1 : 0,
			TargetCharacter->GetMesh() ? TargetCharacter->GetMesh()->GlobalAnimRateScale : -1.0f);
		*/

		MontageDuration = TargetCharacter->PlayAnimMontage(MontageToPlay, 1.0f);
		// [DEATH-DBG] 临时诊断
		UE_LOG(LogTemp, Display, TEXT("[DEATH-DBG] play %s dur=%.2f"), *GetNameSafe(MontageToPlay), MontageDuration);
		if (MontageDuration < 0.0f)
		{
			UE_LOG(LogTemp, Warning, TEXT("[CGC_Death] %s 播放失败（AnimInstance 无效或蒙太奇不兼容当前角色）"), *GetNameSafe(MontageToPlay));
			MontageDuration = 0.0f;
		}

		/* [DEATH-DBG] 播放后 ~3.5s 内每 0.25s 采样蒙太奇推进状态（是否被停止/冻结/顶掉）
		if (UAnimInstance* DbgAnimInst = TargetCharacter->GetMesh()->GetAnimInstance())
		{
			TWeakObjectPtr<ACBaseCharacter> CharWeak(TargetCharacter);
			TWeakObjectPtr<UAnimInstance> InstWeak(DbgAnimInst);
			TWeakObjectPtr<UAnimMontage> MontWeak(MontageToPlay);
			TSharedRef<int32> TickCount = MakeShared<int32>(0);

			FTimerHandle DbgTimerHandle;
			TargetCharacter->GetWorldTimerManager().SetTimer(
				DbgTimerHandle,
				FTimerDelegate::CreateWeakLambda(TargetCharacter, [CharWeak, InstWeak, MontWeak, TickCount]()
				{
					if (!CharWeak.IsValid() || !InstWeak.IsValid() || ++(*TickCount) > 14) return;

					USkeletalMeshComponent* DbgMesh = CharWeak->GetMesh();
					UAnimInstance* CurInst = DbgMesh ? DbgMesh->GetAnimInstance() : nullptr;
					const bool bSameInst = (CurInst == InstWeak.Get());

					const UAnimMontage* ActiveMontage = InstWeak->GetCurrentActiveMontage();
					UE_LOG(LogTemp, Display, TEXT("[DEATH-DBG] t+%.2fs [%s NM=%d LR=%d] any=%d this=%d active=%s pos=%.2f rate=%.2f gars=%.2f meshTick=%d instSame=%d"),
						(*TickCount) * 0.25f,
						*CharWeak->GetName(),
						static_cast<int32>(CharWeak->GetNetMode()),
						static_cast<int32>(CharWeak->GetLocalRole()),
						InstWeak->IsAnyMontagePlaying() ? 1 : 0,
						(MontWeak.IsValid() && InstWeak->Montage_IsPlaying(MontWeak.Get())) ? 1 : 0,
						*GetNameSafe(ActiveMontage),
						MontWeak.IsValid() ? InstWeak->Montage_GetPosition(MontWeak.Get()) : -1.0f,
						MontWeak.IsValid() ? InstWeak->Montage_GetPlayRate(MontWeak.Get()) : -1.0f,
						DbgMesh ? DbgMesh->GlobalAnimRateScale : -1.0f,
						DbgMesh && DbgMesh->IsComponentTickEnabled() ? 1 : 0,
						bSameInst ? 1 : 0);
				}),
				0.25f,
				true
			);
		}
		*/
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

	// 4. 播到 DestroyAtMontageRatio 比例即销毁角色（仅服务器执行，Destroy 经复制清理各端；敌人尸体不残留）。
	//    默认 0.9：蒙太奇尾段常是落地回稳帧，满长播完 Mesh 会 blend 回站立 Idle（AnimBP 无死亡态），
	//    提前销毁切掉尾段。无蒙太奇/播放失败时给兜底延迟，避免原地闪没
	if (bDestroyAfterDeath && MyTarget->HasAuthority())
	{
		const float DestroyDelayTime = MontageDuration > 0.0f
			? MontageDuration * DestroyAtMontageRatio + DestroyDelay
			: FMath::Max(DestroyDelay, 0.5f);
		// [DEATH-DBG] 临时诊断
		UE_LOG(LogTemp, Display, TEXT("[DEATH-DBG] destroy timer %.2fs (montage=%.2f)"), DestroyDelayTime, MontageDuration);
		FTimerHandle DestroyTimerHandle;
		TargetCharacter->GetWorldTimerManager().SetTimer(
			DestroyTimerHandle,
			FTimerDelegate::CreateWeakLambda(TargetCharacter, [TargetCharacter]()
			{
				if (IsValid(TargetCharacter))
				{
					// [DEATH-DBG] 临时诊断
					UE_LOG(LogTemp, Display, TEXT("[DEATH-DBG] destroy fired: %s"), *GetNameSafe(TargetCharacter));
					TargetCharacter->Destroy();
				}
			}),
			DestroyDelayTime,
			false
		);
	}

	return true;
}
