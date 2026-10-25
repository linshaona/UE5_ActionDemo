// make by linshao

#include "Damage/CCombatDamageLibrary.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystemComponent.h"
#include "Character/CBaseCharacter.h"
#include "Character/CBaseEnemyCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CCharacterMovementComponent.h"
#include "Components/CThreatComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameplayTags/Tags.h"
#include "Utils/CGameFunctionLibrary.h"

bool UCCombatDamageLibrary::CalcWeaponSpawnTransform(AActor* Avatar, const FName SocketName, const FVector& Offset,
                                                    FVector& OutLocation, FRotator& OutRotation)
{
	OutLocation = FVector::ZeroVector;
	OutRotation = FRotator::ZeroRotator;
	if (!Avatar)
	{
		return false;
	}

	// 插槽优先：武器/手部骨骼插座（存在即用插座位置与朝向）
	if (SocketName != NAME_None)
	{
		USkeletalMeshComponent* MeshComp = Avatar->FindComponentByClass<USkeletalMeshComponent>();
		if (MeshComp && MeshComp->DoesSocketExist(SocketName))
		{
			OutLocation = MeshComp->GetSocketLocation(SocketName);
			OutRotation = MeshComp->GetSocketRotation(SocketName);
			return true;
		}
	}

	// 兜底：角色位置 + 前/右/上偏移组合
	OutRotation = Avatar->GetActorRotation();
	const FVector Forward = Avatar->GetActorForwardVector();
	const FVector Right = Avatar->GetActorRightVector();
	const FVector Up = Avatar->GetActorUpVector();
	OutLocation = Avatar->GetActorLocation()
		+ Forward * Offset.X
		+ Right * Offset.Y
		+ Up * Offset.Z;
	return false;
}

bool UCCombatDamageLibrary::ApplyDamageEffect(const FCDamageEffectParams& DamageParams)
{
	AActor* SourceActor = DamageParams.SourceActor.Get();
	AActor* TargetActor = DamageParams.TargetActor.Get();
	//UE_LOG(LogTemp,Display,TEXT("UCCombatDamageLibrary::ApplyDamageEffect,Call by %s to %s"),*SourceActor->GetName(),*TargetActor->GetName());
	if (!SourceActor || !TargetActor)
	{
		return false;
	}

	// 0. 【联机队伍过滤】统一入口：协作模式下玩家免伤队友，PvP 下仅跨队可伤；单机直接放行
	if (!UCGameFunctionLibrary::CanDamage(SourceActor, TargetActor))
	{
		return false;
	}

	UAbilitySystemComponent* SourceASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(SourceActor);
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetActor);

	if (!SourceASC || !TargetASC)
	{
		return false;
	}

	// 1. 【最高优先级】完美闪避检测 (PerfectDodge)：
	// 若目标处于完美闪避判定窗口，派发完美闪避事件并彻底阻断后续伤害、受击打断与受击动画
	if (TargetASC->HasMatchingGameplayTag(CTags::Abilities::State::PerfectDodge))
	{
		FGameplayEventData Payload;
		Payload.EventTag = CTags::Event::Combat::PerfectDodgeTriggered;
		Payload.Instigator = SourceActor;
		Payload.Target = TargetActor;

		TargetASC->HandleGameplayEvent(CTags::Event::Combat::PerfectDodgeTriggered, &Payload);
		return false;
	}

	// 2. 【次高优先级】普通无敌状态检测 (Invincible)：
	// 若目标处于翻滚无敌帧或起身保护等状态，完全免疫伤害与受击表现
	if (TargetASC->HasMatchingGameplayTag(CTags::Abilities::State::Invincible))
	{
		// UE_LOG(LogTemp, Display, TEXT("[Knockup] %s 无敌窗口生效,本次伤害被拦截"), *TargetActor->GetName());
		return false;
	}

	// 3. 【常规受击结算】创建并装配 EffectContext
	FGameplayEffectContextHandle ContextHandle = SourceASC->MakeEffectContext();
	ContextHandle.AddInstigator(SourceActor, SourceActor);
	if (DamageParams.HitResult.bBlockingHit || DamageParams.HitResult.Time > 0.0f)
	{
		ContextHandle.AddHitResult(DamageParams.HitResult);
	}

	// 2. 如果配置了 DamageEffectClass，则创建并应用伤害 GE
	if (DamageParams.DamageEffectClass)
	{
		FGameplayEffectSpecHandle SpecHandle = SourceASC->MakeOutgoingSpec(
			DamageParams.DamageEffectClass,
			1.0f,
			ContextHandle
		);

		if (SpecHandle.IsValid())
		{
			// 注入 SetByCaller 动态参数
			SpecHandle.Data->SetSetByCallerMagnitude(CTags::Data::Damage::Base, DamageParams.BaseDamage);
			SpecHandle.Data->SetSetByCallerMagnitude(CTags::Data::Damage::ChargeMultiplier, DamageParams.ChargeMultiplier);
			SpecHandle.Data->SetSetByCallerMagnitude(CTags::Data::Damage::Poise, DamageParams.PoiseDamage);
			// 受击等级随 Spec 传递：致死结算(GA_Dead)据此判定大击杀死亡（与 LargeHit 同源判定）
			SpecHandle.Data->SetSetByCallerMagnitude(CTags::Data::Damage::HitReaction, static_cast<float>(DamageParams.HitReaction));

			// 将伤害 GE 应用至受击目标 TargetASC
			SourceASC->ApplyGameplayEffectSpecToTarget(*SpecHandle.Data.Get(), TargetASC);
		}
	}

	// 致死判定：上面的伤害 GE 为瞬时类型，在服务器上内联结算完毕。
	// 若目标已死亡(GA_Dead 已被属性集触发并赋予 Status.Dead)，则跳过后续受击表现——
	// 死亡 Cue 已接管表现层，此刻再播受击蒙太奇会在同一动画槽位上顶掉死亡蒙太奇
	const bool bKillingBlow = TargetASC->HasMatchingGameplayTag(CTags::Status::Dead);

	// 3.5 【击飞免疫】目标带 KnockupImmune tag（GE 授予）时击飞类受击整体降级：击飞位移/技能锁/击飞 Cue
	// 全部不施加，空中 Heavy 升级失效，受击表现退化为 Heavy 级蒙太奇；伤害 GE 照常生效。
	// 只挡击飞不挡伤害，与上方 Invincible（完全免伤）语义不同
	const bool bKnockupImmune = TargetASC->HasMatchingGameplayTag(CTags::Abilities::State::KnockupImmune);

	// 3.6 【空中重受击升级】滞空 (跳跃/下落/击飞浮空中) 目标吃到 Heavy 级受击时，表现与 KnockUp 一致：
	// 服务端就地升级为 KnockUp，走下方击飞分支（位移 + 技能锁 + 击飞 Cue）。
	// 伤害 GE 里的 HitReaction 保持 Heavy 不变——致死大击杀判定（GA_Dead 与 LargeHit 同源）不受表现升级影响
	bool bAirHeavyAsKnockup = false;
	if (!bKnockupImmune && DamageParams.HitReaction == EHitReactionLevel::Heavy)
	{
		if (const ACharacter* TargetCharacter = Cast<ACharacter>(TargetActor))
		{
			const UCharacterMovementComponent* TargetMovement = TargetCharacter->GetCharacterMovement();
			bAirHeavyAsKnockup = TargetMovement && TargetMovement->IsFalling();
		}
	}

	// 击飞类受击 = KnockUp/BlowAway 或空中升级的 Heavy；免疫时受击表现退化为 Heavy——否则受击层会按
	// 击飞级跳过受击蒙太奇（以为击飞 Cue 会接管），免疫目标被打将毫无受击表现
	const bool bKnockupClassHit = DamageParams.HitReaction == EHitReactionLevel::KnockUp
		|| DamageParams.HitReaction == EHitReactionLevel::BlowAway || bAirHeavyAsKnockup;
	const EHitReactionLevel CueHitReaction = (bKnockupImmune && bKnockupClassHit)
		? EHitReactionLevel::Heavy
		: (bAirHeavyAsKnockup ? EHitReactionLevel::KnockUp : DamageParams.HitReaction);

	// 3.8 【攻击硬直保护 / Boss 伪霸体（2026-10-25 用户裁决：默认不可打断，仅窗口内可打断）】
	// 启用者（CBaseEnemyCharacter::bAttackHitArmor，Boss 默认开）攻击期间（Attacking 类 tag 持有）
	// 受击不打断攻击：跳过攻击取消——攻击 GA 与攻击蒙太奇继续，受击蒙太奇（Boss 侧配 UpperBody
	// 槽位）自然叠加在上半身，打断/叠加在表现层无区分，唯一差别就是攻击是否被取消。
	// 仅当攻击蒙太奇处于可打断窗口（UCInterruptibleWindow → Window.Interruptible，通常摆前摇段）
	// 内才可被打断（= 历史行为：取消攻击 + 受击表现）。
	// 例外不受保护：致死一击，以及真击飞（未免疫目标实际进入击飞位移；免疫目标被击飞级打击
	// 只退化为 Heavy 表现，按"默认不可打断"语义仍受保护）。
	// 窗口 loose tag 各端本地维护不复制；取消 GA 是服务器语义，服务器自己播着攻击蒙太奇、
	// 窗口状态本地准确，判定只在服务器做即可
	FGameplayTagContainer AttackCancelTags;
	AttackCancelTags.AddTag(CTags::Action::State::Attacking);
	AttackCancelTags.AddTag(CTags::Action::State::WaveAttacking);
	AttackCancelTags.AddTag(CTags::Action::State::HeavyAttacking);
	const bool bActualKnockup = bKnockupClassHit && !bKnockupImmune;
	const ACBaseEnemyCharacter* EnemyTarget = Cast<ACBaseEnemyCharacter>(TargetActor);
	// 已处于 Knockdown（破韧倒地/击飞倒地锁）时无条件让位、不走保护：破韧那一击的结算顺序是
	// GE 应用（削韧满 → PoiseBreak GA 内联激活、锁已挂上）→ 本取消块，若仍按保护跳过取消，
	// 正在出招的攻击 GA 只能靠倒地蒙太奇 PlayAnimMontage 全停被动终止（动画层巧合，无逻辑保证）
	const bool bHitArmorProtected = !bKillingBlow && !bActualKnockup
		&& !TargetASC->HasMatchingGameplayTag(CTags::Abilities::State::Knockdown)
		&& EnemyTarget && EnemyTarget->IsAttackHitArmorEnabled()
		&& TargetASC->HasAnyMatchingGameplayTags(AttackCancelTags)
		&& !TargetASC->HasMatchingGameplayTag(CTags::Window::Interruptible);

	// 在服务器打断受击目标的攻击动作状态（原无条件取消，2026-10-25 起受硬直保护约束）
	if (!bHitArmorProtected && (TargetActor->HasAuthority() || TargetASC->IsOwnerActorAuthoritative()))
	{
		TargetASC->CancelAbilities(&AttackCancelTags);
	}

	// 3.7 【击飞类受击】服务端：施加向后击飞位移 + 套技能锁 GE（Abilities.State.Knockdown，
	// UCBaseAbility::CanActivateAbility 据此硬闸其他技能）；随后全端发击飞表现 Cue
	// （击飞/起身蒙太奇由 UCGC_Knockup 各端本地播放，无敌由蒙太奇上的 UCInvincibleWindow 承载）。
	// 致死一击交给布娃娃表现，不再击飞；击飞免疫目标整个分支跳过
	if (!bKillingBlow && !bKnockupImmune && bKnockupClassHit)
	{
		if (ACBaseCharacter* BaseTarget = Cast<ACBaseCharacter>(TargetActor))
		{
			// UE_LOG(LogTemp, Display, TEXT("[Knockup] 伤害库进入击飞分支: 目标=%s, HitReaction=%d, 空中Heavy升级=%d, Tier=%d, 派发CueTag=%s"),
			// 	*TargetActor->GetName(), static_cast<int32>(DamageParams.HitReaction),
			// 	bAirHeavyAsKnockup ? 1 : 0,
			// 	static_cast<int32>(DamageParams.KnockupTier), *BaseTarget->GetKnockupCueTag().ToString());

			ApplyKnockupLaunch(TargetActor, SourceActor, DamageParams.KnockupTier);

			// UE_LOG(LogTemp, Display, TEXT("[Knockup] 击飞锁GE类=%s (设计应为无限时长tag锁,若为空/Instant则锁不住技能)"),
			// 	*GetNameSafe(BaseTarget->GetKnockdownStateEffect()));
			if (TSubclassOf<UGameplayEffect> KnockdownGE = BaseTarget->GetKnockdownStateEffect())
			{
			FGameplayEffectSpecHandle KnockdownSpec = TargetASC->MakeOutgoingSpec(KnockdownGE, 1.0f, ContextHandle);
			if (KnockdownSpec.IsValid())
			{
				// 无限时长的锁：句柄记到角色身上，解锁由起身蒙太奇末尾 UCNotify_KnockupRecover 触发，
				// 死亡/复活边沿与超时 Timer 兜底
				const FActiveGameplayEffectHandle KnockdownHandle = TargetASC->ApplyGameplayEffectSpecToSelf(*KnockdownSpec.Data.Get());
				BaseTarget->SetKnockdownEffectHandle(KnockdownHandle);
			}
			}

			FGameplayCueParameters KnockupCueParams;
			KnockupCueParams.EffectCauser = SourceActor;
			KnockupCueParams.Instigator = SourceActor;
			KnockupCueParams.SourceObject = SourceActor;
			KnockupCueParams.RawMagnitude = static_cast<float>(CueHitReaction);
			KnockupCueParams.EffectContext = ContextHandle;
			// [HIT-DBG] 临时诊断
			UE_LOG(LogTemp, Display, TEXT("[HIT-DBG] lib knockup dispatch: target=%s cue=%s tier=%d"),
				*TargetActor->GetName(), *BaseTarget->GetKnockupCueTag().ToString(), static_cast<int32>(DamageParams.KnockupTier));
			// 每角色类型一张击飞 cue：标签由角色自带（C++ 子类构造函数给默认，蓝图可改），伤害库按它派发
			TargetASC->ExecuteGameplayCue(BaseTarget->GetKnockupCueTag(), KnockupCueParams);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[Knockup] 击飞分支目标不是 ACBaseCharacter: %s (class=%s)"),
				*TargetActor->GetName(), *GetNameSafe(TargetActor));
		}
	}
	else if (!bKillingBlow && bKnockupClassHit)
	{
		// UE_LOG(LogTemp, Warning, TEXT("[Knockup] 击飞分支被跳过: bKillingBlow=%d bKnockupImmune=%d (致死一击不击飞/击飞免疫)"),
		//	bKillingBlow ? 1 : 0, bKnockupImmune ? 1 : 0);
	}

	// 4. 触发受击与卡肉表现 GameplayCue (广播给全端: Server, AutonomousProxy, SimulatedProxy)
	if (!bKillingBlow && (DamageParams.HitReaction != EHitReactionLevel::None || DamageParams.HitStopDuration > 0.0f))
	{
		// UE_LOG(LogTemp,Display,TEXT("GameplayCue is activate"))
		FGameplayCueParameters CueParams;
		CueParams.EffectCauser = SourceActor;
		CueParams.Instigator = SourceActor;
		CueParams.SourceObject = SourceActor;
		// 升级后的等级随 Cue 下发：受击表现层 (UCGC_BaseHitReact) 据此确定性跳过击飞类等级的蒙太奇，
		// 避免与击飞蒙太奇互相顶掉（不依赖 IsBeingLaunched 的复制时序）
		CueParams.RawMagnitude = static_cast<float>(CueHitReaction);
		// 将卡肉时长注入 NormalizedMagnitude，交由各端本地表现层执行局部骨骼动画慢放/顿帧
		CueParams.NormalizedMagnitude = DamageParams.HitStopDuration;
		CueParams.EffectContext = ContextHandle;
		// 硬直保护受击：叠加标记随 Cue 下发——受击 Cue 收到后用 Montage_Play(bStopAllMontages=false)
		// 播受击蒙太奇（ACharacter::PlayAnimMontage 默认全停所有蒙太奇、槽位无关，会把攻击蒙太奇
		// 顶掉令攻击 GA 被动终止——这曾是被打即断的真正主体，不是下方的 CancelAbilities）
		if (bHitArmorProtected)
		{
			CueParams.AggregatedTargetTags.AddTag(CTags::Status::HitReactOverlay);
		}
		if (DamageParams.HitResult.bBlockingHit)
		{
			CueParams.Location = DamageParams.HitResult.ImpactPoint;
			CueParams.Normal = DamageParams.HitResult.ImpactNormal;
		}
		else
		{
			CueParams.Location = TargetActor->GetActorLocation();
			CueParams.Normal = (SourceActor->GetActorLocation() - TargetActor->GetActorLocation()).GetSafeNormal2D();
		}

		// 每角色类型一张受击 cue：标签由角色自带（C++ 子类构造函数给默认，蓝图可改），
		// 敌人不再误播玩家受击蒙太奇；非角色目标（可破坏物等）回退通用父标签
		FGameplayTag RoutedHitReactCueTag = CTags::GameplayCue::Combat::HitReact;
		if (const ACBaseCharacter* HitReactTarget = Cast<ACBaseCharacter>(TargetActor))
		{
			const FGameplayTag TargetHitReactCueTag = HitReactTarget->GetHitReactCueTag();
			if (TargetHitReactCueTag.IsValid())
			{
				RoutedHitReactCueTag = TargetHitReactCueTag;
			}
		}

		// [HIT-DBG] 临时诊断
		UE_LOG(LogTemp, Display, TEXT("[HIT-DBG] lib dispatch: target=%s cue=%s reaction=%d hitstop=%.2f"),
			*TargetActor->GetName(), *RoutedHitReactCueTag.ToString(),
			static_cast<int32>(CueHitReaction), DamageParams.HitStopDuration);
		TargetASC->ExecuteGameplayCue(RoutedHitReactCueTag, CueParams);
	}

	// 5. 向受击目标派发 Hit GameplayEvent，保留给其他可能监听 Hit 事件的系统使用
	// （致死一击不派发：目标已死亡，UCHitReact 无需响应）
	if (!bKillingBlow)
	{
		FGameplayEventData TargetHitPayload;
		TargetHitPayload.EventTag = CTags::Event::Combat::Hit;
		TargetHitPayload.Instigator = SourceActor;
		TargetHitPayload.Target = TargetActor;
		TargetHitPayload.EventMagnitude = static_cast<float>(DamageParams.HitReaction);
		TargetHitPayload.ContextHandle = ContextHandle;
		TargetASC->HandleGameplayEvent(CTags::Event::Combat::Hit, &TargetHitPayload);
	}

	// 6. 威胁统计（伤害仇恨）：结算成功记一笔到受击者的威胁组件（指数衰减，Boss 目标选择数据源）。
	// 记参数伤害 Base×Charge 而非 ExecCalc 实际结算值——威胁差异主要来自攻击频率与档位，近似够用；
	// 削韧不计入（2026-10-25 用户裁决）。玩家无威胁组件（Find 返回空）自然跳过
	if (ACBaseEnemyCharacter* ThreatHolder = Cast<ACBaseEnemyCharacter>(TargetActor))
	{
		if (UCThreatComponent* ThreatComponent = ThreatHolder->GetThreatComponent())
		{
			ThreatComponent->ReportDamage(SourceActor, DamageParams.BaseDamage * DamageParams.ChargeMultiplier);
		}
	}

	return true;
}

void UCCombatDamageLibrary::TriggerHitStop(AActor* Attacker, AActor* Victim, float Duration, float TimeDilation)
{
	// 废弃直接修改 Actor->CustomTimeDilation 的物理级卡肉，防止多人网络同步时移动组件出现位置撕裂与拉回
}

bool UCCombatDamageLibrary::IsInAirborneHurtZone(const ACharacter* Target, const FVector& TestPoint)
{
	// 无角色上下文 (可破坏物等) 不过滤，恒可命中
	if (!Target)
	{
		return true;
	}

	const UCharacterMovementComponent* TargetMovement = Target->GetCharacterMovement();
	// 非滞空 (地面/已落地) 全身可命中
	if (!TargetMovement || !TargetMovement->IsFalling())
	{
		return true;
	}

	// 击飞浮空不缩小: 空中追击是击飞设计的核心，浮空目标全身保留受击区
	const ACBaseCharacter* BaseTarget = Cast<ACBaseCharacter>(Target);
	if (BaseTarget && BaseTarget->IsBeingLaunched())
	{
		return true;
	}

	// 跳跃滞空: 受击区 = 胶囊上半段。ActorLocation 即胶囊中心 (半高 96cm，约腰部高度)，
	// 其以上可命中、以下为无敌区；只过滤命中判定，物理胶囊不动
	return TestPoint.Z >= Target->GetActorLocation().Z;
}

void UCCombatDamageLibrary::ApplyKnockupLaunch(AActor* Victim, const AActor* Attacker, const EKnockupTier Tier)
{
	ACBaseCharacter* BaseChar = Cast<ACBaseCharacter>(Victim);
	ACharacter* Char = Cast<ACharacter>(Victim);
	if (!BaseChar || !Char)
	{
		return;
	}

	// 方向默认向后方：优先取 攻击者→受击者 的水平向（受击者向身后飞去），
	// 无攻击者信息时退化为受击者身前朝向的反向
	FVector LaunchDir = FVector::ZeroVector;
	if (Attacker && Attacker != Victim)
	{
		LaunchDir = (Victim->GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D();
	}
	if (LaunchDir.IsNearlyZero())
	{
		LaunchDir = -Victim->GetActorForwardVector().GetSafeNormal2D();
	}
	LaunchDir.Z = 0.0f;
	LaunchDir.Normalize();

	// 力度 = 受击者基础配置 × 攻击方挡位倍率（水平/垂直同乘，只影响位移，不碰伤害/破韧/顿帧）
	const float TierMultiplier = CKnockupTiers::GetMultiplier(Tier);
	const FVector LaunchVelocity = LaunchDir * BaseChar->GetKnockupHorizontalSpeed() * TierMultiplier
		+ FVector::UpVector * BaseChar->GetKnockupZVelocity() * TierMultiplier;

	// UE_LOG(LogTemp, Display, TEXT("[Knockup] %s Launch: 方向=(%.2f,%.2f) 计划速度=(%.0f,%.0f,%.0f) 挡位倍率=%.2f"),
	// 	*Victim->GetName(), LaunchDir.X, LaunchDir.Y,
	// 	LaunchVelocity.X, LaunchVelocity.Y, LaunchVelocity.Z, TierMultiplier);

	Char->LaunchCharacter(LaunchVelocity, true, true);

	// 自主代理同步：客户端移动自权威，必须把初速发给拥有者本地预测，
	// 否则客户端不知道起飞、只能靠服务器位置纠错拉扯（击飞表现为一卡一卡）。
	// 仅客户端拥有的 pawn（RemoteRole=AutonomousProxy）需要；主机/敌人由服务器物理+常规移动复制覆盖
	if (BaseChar->GetRemoteRole() == ROLE_AutonomousProxy)
	{
		BaseChar->ClientKnockupLaunch(LaunchVelocity);
	}

	// 诊断：Launch 后立刻回读 CMC 速度——若实际速度与计划不符，说明有东西在吃水平分量；
	// 状态摘要捕捉击飞开始前就存在的根运动源/蒙太奇标志（如上一招 MotionWarping 残留）
	// if (UCharacterMovementComponent* VictimCMC = Char->GetCharacterMovement())
	// {
	// 	const UCCharacterMovementComponent* ActionCMC = Cast<UCCharacterMovementComponent>(VictimCMC);
	// 	const FString Diag = ActionCMC ? ActionCMC->GetKnockupDiag() : TEXT("(非自定义CMC)");
	// 	UE_LOG(LogTemp, Display, TEXT("[Knockup] %s Launch后: 位置=(%.0f,%.0f,%.0f) 实际CMC速度=(%.0f,%.0f,%.0f) | %s"),
	// 		*Victim->GetName(),
	// 		Char->GetActorLocation().X, Char->GetActorLocation().Y, Char->GetActorLocation().Z,
	// 		VictimCMC->Velocity.X, VictimCMC->Velocity.Y, VictimCMC->Velocity.Z, *Diag);
	// }
}

// 旧版击飞物理函数（ApplyKnockback / ApplyReactionLaunch）已移除：击飞位移统一走
// ApplyKnockupLaunch（方向默认向攻击者后方，力度 = 角色基础配置 × 攻击挡位倍率），
// 击飞蒙太奇表现走 GameplayCue.Combat.Knockup（UCGC_Knockup 各端本地播放）

TArray<AActor*> UCCombatDamageLibrary::ApplyRadialKnockback(AActor* CenterActor, const TArray<AActor*>& Targets,
                                                            const float InnerRadius, const float OuterRadius,
                                                            const float LaunchForceMagnitude, const float RotationAngle)
{
	TArray<AActor*> KnockedActors;
	if (!CenterActor || OuterRadius <= 0.0f)
	{
		return KnockedActors;
	}

	const FVector CenterLocation = CenterActor->GetActorLocation();
	for (AActor* Target : Targets)
	{
		ACharacter* TargetCharacter = Cast<ACharacter>(Target);
		if (!TargetCharacter || Target == CenterActor)
		{
			continue;
		}

		const float Distance = FVector::Dist(CenterLocation, TargetCharacter->GetActorLocation());
		if (Distance > OuterRadius)
		{
			continue;
		}

		// 力度：内圈满额，内圈→外圈线性衰减到 0
		const float LaunchForce = Distance <= InnerRadius
			? LaunchForceMagnitude
			: FMath::GetMappedRangeValueClamped(FVector2D(InnerRadius, OuterRadius), FVector2D(LaunchForceMagnitude, 0.0f), Distance);
		if (LaunchForce <= 0.0f)
		{
			continue;
		}

		// 方向：爆心→目标的水平径向，绕右轴上抬 RotationAngle 形成抛物线击退
		FVector RadialDir = (TargetCharacter->GetActorLocation() - CenterLocation).GetSafeNormal2D();
		if (RadialDir.IsNearlyZero())
		{
			RadialDir = CenterActor->GetActorForwardVector().GetSafeNormal2D();
		}
		const FVector Right = RadialDir.RotateAngleAxis(90.0f, FVector::UpVector);
		const FVector LaunchVelocity = RadialDir.RotateAngleAxis(-RotationAngle, Right) * LaunchForce;

		TargetCharacter->LaunchCharacter(LaunchVelocity, true, true);

		// 自主代理同步：与 ApplyKnockupLaunch 同款，初速镜像给拥有端本地预测，避免位置拉扯
		if (ACBaseCharacter* BaseTarget = Cast<ACBaseCharacter>(TargetCharacter))
		{
			// 爆风击退也是"被外力击飞"：置位击飞态（IsBeingLaunched）。正规击飞由 UCGC_Knockup
			// 表现层各端置位，本路径不走击飞 Cue、服务器侧漏置位——被掀翻腾空者会被
			// UCCombatComponent::NormalAttack 误判为可操作滞空（点攻击打出下落攻击）。
			// 客户端的 ClientKnockupLaunch 内部自带置位（预测），服务器置位保证单机/联机一致；
			// 落地/死亡边沿的既有复位逻辑照常接管
			BaseTarget->BeginLaunchState();

			if (BaseTarget->GetRemoteRole() == ROLE_AutonomousProxy)
			{
				BaseTarget->ClientKnockupLaunch(LaunchVelocity);
			}
		}

		KnockedActors.Add(Target);
	}

	return KnockedActors;
}
