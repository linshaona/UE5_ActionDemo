// make by linshao

#include "AbilitySystem/Abilities/Enemy/CEnemyMultiShotAttack.h"

int32 UCEnemyMultiShotAttack::GetRemoteSpawnCount_Implementation() const
{
	// 每次触发在区间内随机抽取（直出通知按此值批量生成）
	return FMath::RandRange(SpawnCountMin, FMath::Max(SpawnCountMin, SpawnCountMax));
}

void UCEnemyMultiShotAttack::OnSpawnProjectile_Implementation(const FGameplayEventData& Payload)
{
	FVector SpawnLocation;
	FRotator SpawnRotation;
	if (!ResolveSpawnTransform(SpawnLocation, SpawnRotation)) return;

	const int32 Count = FMath::Clamp(GetRemoteSpawnCount_Implementation(), 1, 8);
	const float Half = FMath::Clamp(SpawnFanHalfAngle, 0.0f, 180.0f);
	for (int32 i = 0; i < Count; ++i)
	{
		// 与 UCSpawnRemoteDamageNotify 的等角扇形同式：N 发均布 [-Half, +Half]，1 发不偏转
		FRotator Rot = SpawnRotation;
		if (Count > 1)
		{
			Rot.Yaw += FMath::Lerp(-Half, Half, static_cast<float>(i) / static_cast<float>(Count - 1));
		}
		SpawnSingleProjectile(SpawnLocation, Rot);
	}
}
