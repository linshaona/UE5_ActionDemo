// make by linshao

#include "AbilitySystem/Abilities/CBasePoiseBreak.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/CBaseAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/GameplayEffect/CKnockdownRecover.h"
#include "Character/CBaseCharacter.h"
#include "GameplayEffect.h"
#include "GameplayTags/Tags.h"

UCBasePoiseBreak::UCBasePoiseBreak()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	// 纯服务器逻辑（锁 GE/复位/解锁全在服务端，表现经 cue 下发到各端本地）：无需镜像到拥有端
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

	// 通过 GameplayEvent 激活：属性集在服务端检测到削韧累加至 MaxPoise 时派发 Event.Combat.PoiseBreak
	FAbilityTriggerData PoiseBreakTrigger;
	PoiseBreakTrigger.TriggerTag = CTags::Event::Combat::PoiseBreak;
	PoiseBreakTrigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(PoiseBreakTrigger);
}

void UCBasePoiseBreak::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	// [POISE-DBG] GA 激活成功打点
	UE_LOG(LogTemp, Warning, TEXT("[POISE-DBG] %s ACTIVATED on [%s]"), *GetName(), *GetNameSafe(GetAvatarActorFromActorInfo()));

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	ACBaseCharacter* Avatar = Cast<ACBaseCharacter>(GetAvatarActorFromActorInfo());

	// 已死亡/目标异常：死亡流程已接管（GA_Dead），不倒地
	if (!ASC || !Avatar || !Avatar->GetAlive())
	{
		UE_LOG(LogTemp, Warning, TEXT("[POISE-DBG] %s early-exit: asc=%d avatar=%d alive=%d"),
			*GetName(), ASC != nullptr, Avatar != nullptr, Avatar ? Avatar->GetAlive() : -1);
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 双保险：属性集已按 Knockdown tag 去重（击飞/倒地锁内不再派发事件），这里再挡并发漏网
	if (ASC->HasMatchingGameplayTag(CTags::Abilities::State::Knockdown))
	{
		UE_LOG(LogTemp, Warning, TEXT("[POISE-DBG] %s early-exit: already knockdown"), *GetName());
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 1. 套无限时长倒地锁（与击飞共用 KnockdownStateEffect 配置：授予 Abilities.State.Knockdown，
	//    UCBaseAbility 据此硬闸其他技能；句柄记角色 + 8s 超时兜底）
	if (TSubclassOf<UGameplayEffect> LockGE = Avatar->GetKnockdownStateEffect())
	{
		const FGameplayEffectSpecHandle LockSpec = ASC->MakeOutgoingSpec(LockGE, 1.0f, ASC->MakeEffectContext());
		if (LockSpec.IsValid())
		{
			Avatar->SetKnockdownEffectHandle(ASC->ApplyGameplayEffectSpecToSelf(*LockSpec.Data.Get()));
			UE_LOG(LogTemp, Warning, TEXT("[POISE-DBG] [%s] Knockdown lock GE applied (class=%s)"),
				*GetNameSafe(Avatar), *LockGE->GetName());
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[POISE-DBG] [%s] KnockdownStateEffect 未配置！锁挂不上"), *GetNameSafe(Avatar));
	}

	// 1.5 角色差异钩子（锁挂上后）：敌人子类在此冻结 BT/AI 移动
	OnKnockdownStarted(Avatar);

	// 2. 破韧瞬间清零韧性累加：UCKnockdownRecover 为 Instant GE，注入 -MaxPoise——累加值已饱和至
	//    MaxPoise（钳制上限），减去 Max 后恰好清零；走 GE 才复制到各端，UI 韧性条随之立即回满。
	//    锁内削韧被 ExecCalc 跳过，倒地期间不累加，起身满条重来
	{
		const FGameplayEffectSpecHandle RecoverSpec = ASC->MakeOutgoingSpec(UCKnockdownRecover::StaticClass(), 1.0f, ASC->MakeEffectContext());
		if (RecoverSpec.IsValid())
		{
			RecoverSpec.Data->SetSetByCallerMagnitude(CTags::Data::Poise::Recover,
				-ASC->GetNumericAttribute(UCBaseAttributeSet::GetMaxPoiseAttribute()));
			ASC->ApplyGameplayEffectSpecToSelf(*RecoverSpec.Data.Get());
		}
	}

	// 3. 广播破韧倒地表现 cue（全端本地执行：锁移动 + 播倒地蒙太奇 + 起身定时器）
	FGameplayCueParameters CueParams;
	if (TriggerEventData)
	{
		CueParams.EffectContext = TriggerEventData->ContextHandle;
		// 事件携带的 Instigator 为 const，cue 参数容器为非 const 弱指针（CDead 同款 const_cast）
		CueParams.Instigator = const_cast<AActor*>(TriggerEventData->Instigator.Get());
		CueParams.EffectCauser = CueParams.Instigator;
	}
	CueParams.NormalizedMagnitude = KnockdownDuration;
	// [POISE-DBG] 派发前打点：tag 与参数都打出来（cue OnExecute 未执行时用这行区分"派发断"还是"路由断"）
	UE_LOG(LogTemp, Warning, TEXT("[POISE-DBG] [%s] ExecuteGameplayCue tag=%s (valid=%d) duration=%.2f"),
		*GetNameSafe(Avatar), *Avatar->GetKnockdownCueTag().ToString(),
		Avatar->GetKnockdownCueTag().IsValid(), KnockdownDuration);
	ASC->ExecuteGameplayCue(Avatar->GetKnockdownCueTag(), CueParams);

	// 4. 倒地计时：到期解锁（起身蒙太奇由各端本地定时器播放，服务器不依赖动画 notify，
	//    专用服务器无动画推进也能准时解锁）
	WaitKnockdownTask = UAbilityTask_WaitDelay::WaitDelay(this, FMath::Max(KnockdownDuration, 0.1f));
	if (WaitKnockdownTask)
	{
		WaitKnockdownTask->OnFinish.AddDynamic(this, &UCBasePoiseBreak::OnKnockdownDurationElapsed);
		WaitKnockdownTask->ReadyForActivation();
	}
	else
	{
		// 任务创建失败：立即收尾，锁由 8s 超时兜底 Timer 解除
		OnKnockdownEnded(Avatar);
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
	}
}

void UCBasePoiseBreak::OnKnockdownDurationElapsed()
{
	const FGameplayAbilitySpecHandle Handle = CurrentSpecHandle;
	const FGameplayAbilityActorInfo* ActorInfo = CurrentActorInfo;
	const FGameplayAbilityActivationInfo ActivationInfo = CurrentActivationInfo;

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	ACBaseCharacter* Avatar = Cast<ACBaseCharacter>(GetAvatarActorFromActorInfo());

	if (!ASC || !Avatar)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (Avatar->GetAlive())
	{
		// 韧性已在破韧激活瞬间经 UCKnockdownRecover 清零，起身无需再动；这里只解锁：
		// 移除 Knockdown 锁 GE、清 8s 超时兜底。与各端本地起身定时器同配置时长，
		// 能力在起身动画初期即恢复（起身可被进攻取消，动作游戏常规手感）
		Avatar->ClearKnockdownState();
	}

	// 角色差异钩子（解锁后）：敌人子类在此恢复 BT/AI（死亡时不恢复——死亡流程接管）
	OnKnockdownEnded(Avatar);

	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}
