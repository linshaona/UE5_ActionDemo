// make by linshao

#include "Gameobjects/CRemoteDamageActor.h"

#include "Components/PrimitiveComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "GameplayEffect.h"
#include "Damage/CCombatDamageLibrary.h"
#include "Character/CBaseCharacter.h"
#include "Utils/CGameFunctionLibrary.h"

ACRemoteDamageActor::ACRemoteDamageActor()
{
	PrimaryActorTick.bCanEverTick = false;

	// 复制 Actor：服务器生成与结算，客户端经复制看表现（含 MulticastImpactFX 命中广播）
	bReplicates = true;
}

void ACRemoteDamageActor::BeginPlay()
{
	Super::BeginPlay();

	// 直出/兜底模式自举：未经 InitializeRemoteDamage 注入时，按本类 BP 资产默认值组装参数包，
	// SourceActor 取 Instigator（生成时由 Notify/GA 通过 SpawnParams.Instigator 指定）
	if (!bInitialized)
	{
		DamageEffectParams.SourceActor = GetInstigator();
		DamageEffectParams.BaseDamage = BaseDamage;
		DamageEffectParams.ChargeMultiplier = 1.0f;
		DamageEffectParams.PoiseDamage = PoiseDamage;
		DamageEffectParams.HitStopDuration = HitStopDuration;
		DamageEffectParams.HitReaction = HitReactionLevel;
		DamageEffectParams.KnockupTier = KnockupTier;
		DamageEffectParams.DamageEffectClass = DamageEffectClass;
		bInitialized = true;
	}

	// 发射枪口/出手表现（复制 Actor 在各端出生即执行，天然对齐动态瞄准与扇形散射初向）
	if (MuzzleVFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), MuzzleVFX, GetActorLocation(), GetActorRotation());
	}
	if (MuzzleSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, MuzzleSound, GetActorLocation(), FRotator::ZeroRotator);
	}

	// 存活上限（超时自动销毁；<=0 不设限）
	if (FlightLifeSpan > 0.0f)
	{
		SetLifeSpan(FlightLifeSpan);
	}
}

void ACRemoteDamageActor::InitializeRemoteDamage(const FCDamageEffectParams& InParams)
{
	DamageEffectParams = InParams;

	// 注入包未携带伤害 GE 类时回落本资产默认值：GA 实例(InstancedPerActor)的属性是首次激活时刻的
	// CDO 快照、此后不刷新——GA 资产后补的 GE 类对存活中的旧实例恒为空，此处兜底避免"注入空类
	// 顶掉弹体 BP 自配的合法 GE"导致零伤害（伤害数值同理不过通常同源不踩）
	if (!DamageEffectParams.DamageEffectClass)
	{
		DamageEffectParams.DamageEffectClass = DamageEffectClass;
	}

	bInitialized = true;

	if (InParams.SourceActor.IsValid())
	{
		AActor* SourceActor = InParams.SourceActor.Get();
		SetInstigator(Cast<APawn>(SourceActor));

		if (UPrimitiveComponent* DamagePrimitive = GetDamagePrimitive())
		{
			DamagePrimitive->IgnoreActorWhenMoving(SourceActor, true);

			// 忽略发起者身上挂载的武器等 Actor
			TArray<AActor*> AttachedActors;
			SourceActor->GetAttachedActors(AttachedActors);
			for (AActor* Attached : AttachedActors)
			{
				DamagePrimitive->IgnoreActorWhenMoving(Attached, true);
			}
		}
	}
}

bool ACRemoteDamageActor::IsActorIgnored(AActor* Target) const
{
	// 场景阻挡可能没有关联 Actor，此时仍按正常阻挡处理。
	if (!Target) return false;

	AActor* SourceActor = DamageEffectParams.SourceActor.Get();
	if (Target == SourceActor || Target == GetInstigator()) return true;
	if (SourceActor && Target->IsAttachedTo(SourceActor)) return true;
	return false;
}

bool ACRemoteDamageActor::CanSettleDamageTo(AActor* Target, const FVector& TestPoint)
{
	if (!Target || Target == this) return false;

	// 仅在权威端（服务器 / 单机）进行伤害判定，避免客户端重复结算
	if (!HasAuthority()) return false;

	// 忽略伤害发起者自身及其附属 Actor
	if (IsActorIgnored(Target)) return false;

	// 仅对存活角色结算伤害（排除物理道具等非角色动态物）
	const ACBaseCharacter* TargetCharacter = Cast<ACBaseCharacter>(Target);
	if (!TargetCharacter || !TargetCharacter->GetAlive()) return false;

	// 联机队伍过滤：协作不伤友军、PvP 仅跨队可伤（拒绝的目标不消耗去重/穿透）
	if (!UCGameFunctionLibrary::CanDamage(DamageEffectParams.SourceActor.Get(), Target)) return false;

	// 滞空受击区过滤（可关）：跳跃滞空目标腰部以下无敌区直接穿过，不消耗去重/穿透
	if (bCheckAirborneHurtZone)
	{
		if (!UCCombatDamageLibrary::IsInAirborneHurtZone(Cast<ACharacter>(Target), TestPoint))
		{
			return false;
		}
	}

	// 命中去重：本实体已结算过的目标跳过（穿透/多段形态防同目标多帧重复伤害）。
	// 通过全部过滤即登记——同剑气原行为：阵营拒绝不登记、无敌目标结算失败也占一次命中
	if (HitActors.Contains(Target)) return false;
	HitActors.Add(Target);

	return true;
}

bool ACRemoteDamageActor::SettleDamageTo(AActor* Target, const FHitResult& HitResult)
{
	if (!Target) return false;

	// 组装碰撞命中结果（Overlap 的 SweepResult 可能不含命中点，兜底用碰撞体中心）
	FHitResult Hit = HitResult;
	if (!Hit.bBlockingHit)
	{
		const UPrimitiveComponent* DamagePrimitive = GetDamagePrimitive();
		Hit.ImpactPoint = DamagePrimitive ? DamagePrimitive->GetComponentLocation() : GetActorLocation();
		Hit.ImpactNormal = -GetActorForwardVector();
		Hit.HitObjectHandle = FActorInstanceHandle(Target);
	}

	// 组装完整伤害参数包并分发给统一伤害库
	FCDamageEffectParams TargetParams = DamageEffectParams;
	TargetParams.TargetActor = Target;
	TargetParams.HitResult = Hit;
	ModifyTargetParams(TargetParams, Target);

	const bool bApplied = UCCombatDamageLibrary::ApplyDamageEffect(TargetParams);
	if (bApplied)
	{
		OnDamageSettled(Target, Hit);
	}

	// 命中表现全端广播（服务器/单机本地立即执行；联机客户端同步弹着点特效音效）
	MulticastImpactFX(FVector(Hit.ImpactPoint), FVector(Hit.ImpactNormal), /*bBlockedWorld=*/false);

	return bApplied;
}

void ACRemoteDamageActor::HandlePostHit()
{
	if (HitPolicy == ERemoteHitPolicy::Piercing)
	{
		++CurrentPierceCount;

		// 穿透上限：达到最大穿透数即销毁（历史行为：不播消散特效）
		if (MaxPierceCount > 0 && CurrentPierceCount >= MaxPierceCount)
		{
			Destroy();
		}
	}
	else
	{
		// 单发：命中首个有效目标结算后销毁
		Destroy();
	}
}

void ACRemoteDamageActor::HandleBlocked(AActor* Blocker, const FHitResult& Hit)
{
	// 仅权威端结算销毁；客户端经复制看到实体消失
	if (!HasAuthority()) return;

	// 忽略自身与发起者（弹体贴着发起者/武器滑行不应误判撞墙）
	if (IsActorIgnored(Blocker)) return;

	if (bPlayFXOnBlocked)
	{
		MulticastImpactFX(FVector(Hit.ImpactPoint), FVector(Hit.ImpactNormal), /*bBlockedWorld=*/true);
	}

	Destroy();
}

void ACRemoteDamageActor::PlayImpactFX(const FVector& HitPoint, const FVector& HitNormal, const bool bBlockedWorld)
{
	const FVector EffectPoint = HitPoint.IsZero() ? GetActorLocation() : FVector(HitPoint);
	const FRotator EffectRotation = HitNormal.IsNearlyZero()
		? (-GetActorForwardVector()).Rotation()
		: FVector(HitNormal).Rotation();

	UNiagaraSystem* ChosenVFX = (bBlockedWorld && BlockedImpactVFX) ? BlockedImpactVFX.Get() : HitImpactVFX.Get();
	if (ChosenVFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), ChosenVFX, EffectPoint, EffectRotation);
	}

	USoundBase* ChosenSound = (bBlockedWorld && BlockedImpactSound) ? BlockedImpactSound.Get() : HitImpactSound.Get();
	if (ChosenSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ChosenSound, EffectPoint, FRotator::ZeroRotator);
	}
}

void ACRemoteDamageActor::MulticastImpactFX_Implementation(FVector_NetQuantize HitLocation,
                                                           FVector_NetQuantizeNormal HitNormal,
                                                           bool bBlockedWorld)
{
	PlayImpactFX(FVector(HitLocation), FVector(HitNormal), bBlockedWorld);
}
