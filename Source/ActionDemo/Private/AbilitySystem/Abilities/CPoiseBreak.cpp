// make by linshao

#include "AbilitySystem/Abilities/CPoiseBreak.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/CBaseAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/GameplayEffect/CKnockdownRecover.h"
#include "Character/CBaseCharacter.h"
#include "GameplayEffect.h"
#include "GameplayTags/Tags.h"

UCPoiseBreak::UCPoiseBreak()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	// 纯服务器逻辑（锁 GE/复位/解锁全在服务端，表现经 cue 下发到各端本地）：无需镜像到拥有端
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

	// 通过 GameplayEvent 激活：属性集在服务端检测到韧性被扣至 0 时派发 Event.Combat.PoiseBreak
	FAbilityTriggerData PoiseBreakTrigger;
	PoiseBreakTrigger.TriggerTag = CTags::Event::Combat::PoiseBreak;
	PoiseBreakTrigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(PoiseBreakTrigger);
}

void UCPoiseBreak::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	ACBaseCharacter* Avatar = Cast<ACBaseCharacter>(GetAvatarActorFromActorInfo());

	// 已死亡/目标异常：死亡流程已接管（GA_Dead），不倒地
	if (!ASC || !Avatar || !Avatar->GetAlive())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 双保险：属性集已按 Knockdown tag 去重（击飞/倒地锁内不再派发事件），这里再挡并发漏网
	if (ASC->HasMatchingGameplayTag(CTags::Abilities::State::Knockdown))
	{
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
		}
	}

	// 2. 广播破韧倒地表现 cue（全端本地执行：锁移动 + 播倒地蒙太奇 + 起身定时器）
	FGameplayCueParameters CueParams;
	if (TriggerEventData)
	{
		CueParams.EffectContext = TriggerEventData->ContextHandle;
		// 事件携带的 Instigator 为 const，cue 参数容器为非 const 弱指针（CDead 同款 const_cast）
		CueParams.Instigator = const_cast<AActor*>(TriggerEventData->Instigator.Get());
		CueParams.EffectCauser = CueParams.Instigator;
	}
	CueParams.NormalizedMagnitude = KnockdownDuration;
	ASC->ExecuteGameplayCue(Avatar->GetKnockdownCueTag(), CueParams);

	// 3. 倒地计时：到期复位韧性并解锁（起身蒙太奇由各端本地定时器播放，服务器不依赖动画 notify，
	//    专用服务器无动画推进也能准时解锁）
	WaitKnockdownTask = UAbilityTask_WaitDelay::WaitDelay(this, FMath::Max(KnockdownDuration, 0.1f));
	if (WaitKnockdownTask)
	{
		WaitKnockdownTask->OnFinish.AddDynamic(this, &ThisClass::OnKnockdownDurationElapsed);
		WaitKnockdownTask->ReadyForActivation();
	}
	else
	{
		// 任务创建失败：立即收尾，锁由 8s 超时兜底 Timer 解除
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
	}
}

void UCPoiseBreak::OnKnockdownDurationElapsed()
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
		// 韧性复位必须经 GE：SetNumericAttributeBase 只改服务端本地，客户端韧性变化收不到（同复活流程约束）。
		// UCKnockdownRecover 为 Instant GE：Additive + SetByCaller(Data.Poise.Recover)，注入 MaxPoise——
		// 当前韧性非负，加上 Max 后由属性集 PreAttributeChange 的 [0, MaxPoise] 钳制恰好回满
		const FGameplayEffectSpecHandle RecoverSpec = ASC->MakeOutgoingSpec(UCKnockdownRecover::StaticClass(), 1.0f, ASC->MakeEffectContext());
		if (RecoverSpec.IsValid())
		{
			RecoverSpec.Data->SetSetByCallerMagnitude(CTags::Data::Poise::Recover,
				ASC->GetNumericAttribute(UCBaseAttributeSet::GetMaxPoiseAttribute()));
			ASC->ApplyGameplayEffectSpecToSelf(*RecoverSpec.Data.Get());
		}

		// 解锁：移除 Knockdown 锁 GE、清 8s 超时兜底。与各端本地起身定时器同配置时长，
		// 能力在起身动画初期即恢复（起身可被进攻取消，动作游戏常规手感）
		Avatar->ClearKnockdownState();
	}

	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}
