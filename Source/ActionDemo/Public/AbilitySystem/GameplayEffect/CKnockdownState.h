// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "CBaseGameplayEffect.h"
#include "CKnockdownState.generated.h"

/**
 * 击飞技能锁 GE：Infinite 时长 + Granted Tag CTags.Abilities.State.Knockdown
 * （UCBaseAbility::CanActivateAbility 据此硬闸一切技能激活）
 *
 * 默认载体：ACBaseCharacter 构造函数把 KnockdownStateEffect 默认指向本类，各角色 BP 零配置；
 * 特殊角色仍可在 BP 的 Combat|Launch 分类下覆盖为其他 GE
 *
 * 应用：伤害库击飞分支应用并把句柄记到角色（SetKnockdownEffectHandle）
 * 解锁：起身蒙太奇末尾 UCNotify_KnockupRecover → ClearKnockdownState 按句柄移除；
 *       死亡/复活边沿与 8s 超时 Timer 兜底
 */
UCLASS()
class ACTIONDEMO_API UCKnockdownState : public UCBaseGameplayEffect
{
	GENERATED_BODY()

public:
	UCKnockdownState(const FObjectInitializer& ObjectInitializer);
};
