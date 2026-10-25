// make by linshao

#include "Components/CThreatComponent.h"

#include "Character/CBaseCharacter.h"
#include "Engine/World.h"

UCThreatComponent::UCThreatComponent()
{
	// 纯服务器数据（写入=伤害库权威端，消费=BT Service 仅服务器），无需复制与 tick
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(false);
}

float UCThreatComponent::GetDecayedValue(const FThreatEntry& Entry, double Now) const
{
	if (ThreatHalfLife <= 0.0f)
	{
		return Entry.Value;
	}
	const double Elapsed = FMath::Max(Now - Entry.LastChangeTime, 0.0);
	return Entry.Value * FMath::Pow(2.0, -Elapsed / ThreatHalfLife);
}

void UCThreatComponent::ReportDamage(AActor* Source, float Amount)
{
	if (!Source || Amount <= 0.0f)
	{
		return;
	}

	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;

	// 旧值先折算到当前时刻再累加（懒衰减：只在该来源再次上榜时结算时间流逝）
	FThreatEntry& Entry = ThreatMap.FindOrAdd(Source);
	Entry.Value = GetDecayedValue(Entry, Now) + Amount;
	Entry.LastChangeTime = Now;
}

AActor* UCThreatComponent::GetPreferredTarget()
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;

	// 遍历折算求最高，顺带清理失效表项（指针无效/死亡/衰减殆尽）
	AActor* TopTarget = nullptr;
	float TopValue = 0.0f;
	for (auto It = ThreatMap.CreateIterator(); It; ++It)
	{
		AActor* Source = It->Key.Get();
		const ACBaseCharacter* SourceCharacter = Cast<ACBaseCharacter>(Source);
		if (!SourceCharacter || !SourceCharacter->GetAlive())
		{
			It.RemoveCurrent();
			continue;
		}

		const float Decayed = GetDecayedValue(It->Value, Now);
		if (Decayed <= 0.01f)
		{
			It.RemoveCurrent();
			continue;
		}

		if (Decayed > TopValue)
		{
			TopValue = Decayed;
			TopTarget = Source;
		}
	}

	if (!TopTarget)
	{
		CurrentThreatTarget = nullptr;
		return nullptr;
	}

	// 滞回：当前目标仍存活时，未过最短锁定 或 新目标未拉开差距则保持
	if (AActor* Current = CurrentThreatTarget.Get())
	{
		const ACBaseCharacter* CurrentCharacter = Cast<ACBaseCharacter>(Current);
		const bool bCurrentValid = CurrentCharacter && CurrentCharacter->GetAlive();
		if (bCurrentValid && Current != TopTarget)
		{
			const bool bLockHolding = Now < LockReleaseTime;
			const FThreatEntry* CurrentEntry = ThreatMap.Find(Current);
			const float CurrentValue = CurrentEntry ? GetDecayedValue(*CurrentEntry, Now) : 0.0f;
			if (bLockHolding || TopValue < CurrentValue * ThreatSwitchRatio)
			{
				return Current;
			}
		}
	}

	CurrentThreatTarget = TopTarget;
	LockReleaseTime = Now + ThreatMinLockTime;
	return TopTarget;
}

void UCThreatComponent::ClearAllThreat()
{
	ThreatMap.Reset();
	CurrentThreatTarget = nullptr;
	LockReleaseTime = 0.0;
}
