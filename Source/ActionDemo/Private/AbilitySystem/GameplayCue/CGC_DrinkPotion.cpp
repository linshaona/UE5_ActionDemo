// make by linshao

#include "AbilitySystem/GameplayCue/CGC_DrinkPotion.h"

#include "GameplayTags/Tags.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

UCGC_DrinkPotion::UCGC_DrinkPotion()
{
}

bool UCGC_DrinkPotion::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	// 双播防护：服务器由 GA 自身的 PlayMontageAndWait 任务本地播放（保完成/打断回调），
	// 本 cue 只负责客户端（自主代理+模拟代理）——Authority 一律跳过
	if (!MyTarget || MyTarget->HasAuthority())
	{
		return false;
	}

	// MyTarget 解析兜底：正常应已是角色 avatar；异常路由时回退 EffectCauser（GA 派发时已
	// 把角色 avatar 塞进 EffectCauser/Instigator 双字段——HitReact 同款）
	ACharacter* TargetChar = Cast<ACharacter>(MyTarget);
	if (!TargetChar)
	{
		TargetChar = Cast<ACharacter>(Parameters.EffectCauser.Get());
	}
	if (!TargetChar)
	{
		TargetChar = Cast<ACharacter>(Parameters.Instigator.Get());
	}
	if (!TargetChar || !TargetChar->GetMesh())
	{
		return false;
	}

	// 蒙太奇经 cue 参数 SourceObject 携带（GA 激活时注入；两张药 GA 共用一张蒙太奇）
	const UObject* CueSource = Parameters.GetSourceObject();
	UAnimMontage* Montage = CueSource ? Cast<UAnimMontage>(const_cast<UObject*>(CueSource)) : nullptr;
	if (!Montage)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CGC_DrinkPotion] SourceObject 未携带蒙太奇，target=%s"), *GetNameSafe(MyTarget));
		return false;
	}

	// 各端本地播放：DefaultSlot 全身，受击 PlayAnimMontage 全停顶替=可被打断（语义与
	// GA 任务的 PlayMontageAndWait 版一致）；结束回调不需要——服务器 GA 由任务回调收尾
	USkeletalMeshComponent* Mesh = TargetChar->GetMesh();
	if (UAnimInstance* Anim = Mesh->GetAnimInstance())
	{
		return Anim->Montage_Play(Montage, 1.0f) > 0.0f;
	}

	return false;
}
