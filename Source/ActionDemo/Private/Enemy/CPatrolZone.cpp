// make by linshao

#include "Enemy/CPatrolZone.h"

#include "NavigationSystem.h"

bool ACPatrolZone::GetRandomNavigablePoint(UNavigationSystemV1* NavSys, FNavLocation& OutPoint) const
{
	if (!NavSys)
	{
		return false;
	}

	const FBox ZoneBounds = GetComponentsBoundingBox(true);
	if (!ZoneBounds.IsValid)
	{
		return false;
	}

	// 垂直方向不参与随机：采样取包围盒中垂面高度、投影搜索范围用全高+余量，保证覆盖整个笔刷高度
	const FVector ZoneExtents = ZoneBounds.GetExtent();
	const FVector QueryExtent(NavMeshSnapExtent, NavMeshSnapExtent, ZoneExtents.Z + NavMeshSnapExtent);

	for (int32 Attempt = 0; Attempt < MaxSampleAttempts; ++Attempt)
	{
		const FVector RandomXY = FMath::RandPointInBox(ZoneBounds);
		const FVector Sample(RandomXY.X, RandomXY.Y, ZoneBounds.GetCenter().Z);

		if (!EncompassesPoint(Sample))
		{
			continue;
		}

		FNavLocation Projected;
		if (NavSys->ProjectPointToNavigation(Sample, Projected, QueryExtent))
		{
			OutPoint = Projected;
			return true;
		}
	}

	return false;
}

float ACPatrolZone::GetDistanceOutside(const FVector& Point) const
{
	if (EncompassesPoint(Point))
	{
		return 0.0f;
	}

	const FBox ZoneBounds = GetComponentsBoundingBox(true);
	return ZoneBounds.IsValid
		? FMath::Sqrt(ZoneBounds.ComputeSquaredDistanceToPoint(Point))
		: FVector::Dist(Point, GetActorLocation());
}
