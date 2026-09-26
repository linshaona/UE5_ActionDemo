// make by linshao

#include "Notify/CNotify_KnockupRecover.h"

#include "Character/CBaseCharacter.h"
#include "Components/SkeletalMeshComponent.h"

void UCNotify_KnockupRecover::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	ACBaseCharacter* BaseChar = Cast<ACBaseCharacter>(Owner);
	if (!BaseChar)
	{
		return;
	}

	// UE_LOG(LogTemp, Display, TEXT("[Knockup] %s 解锁 Notify 触发,调用 ClearKnockdownState"), *Owner->GetName());

	// ClearKnockdownState 内部有 HasAuthority 守卫：只有服务端真正移除锁 GE，
	// 客户端靠 tag 复制对齐，不在动画通知里本地动状态
	BaseChar->ClearKnockdownState();
}
