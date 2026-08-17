// make by linshao


#include "Utils/CGameFunctionLibrary.h"

#include "Engine/OverlapResult.h"
#include "Utils/UCustomDefinition.h"

FVector UCGameFunctionLibrary::GetActorCenterPoint(AActor* Actor)
{
	if (!Actor) return FVector::ZeroVector;

	FVector Origin;
	FVector BoxExtent;

	Actor->GetActorBounds(
		true,
		Origin,
		BoxExtent
	);
	return Origin;

}

TArray<FTargetCandidate> UCGameFunctionLibrary::GetValidTargetCandidates(AActor* OwningPlayer, float SearchRadius)
{
	if (!OwningPlayer) return TArray<FTargetCandidate>();
	TArray<FTargetCandidate> Candidates;

	APlayerController* PC = ResolveOwningPlayerController(OwningPlayer);
	if (PC == nullptr) return TArray<FTargetCandidate>();

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(OwningPlayer);

	//进行overlap检测
	FCollisionShape Sphere = FCollisionShape::MakeSphere(SearchRadius);
	OwningPlayer->GetWorld()->OverlapMultiByChannel(
		Overlaps,
		OwningPlayer->GetActorLocation(),
		FQuat::Identity,
		ECC_Enemy,
		Sphere,
		QueryParams
	);

	int32 ViewportWidth, ViewportHeight;
	PC->GetViewportSize(ViewportWidth, ViewportHeight);//将屏幕转换为二维坐标

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		if (!Actor || !Actor->ActorHasTag(EnemyTag))continue;

		FVector2D ScreenPos;
		FVector ActorPos = UCGameFunctionLibrary::GetActorCenterPoint(Actor);
		if (PC->ProjectWorldLocationToScreen(ActorPos, ScreenPos))
		{
			if (ScreenPos.X >= 0 && ScreenPos.Y >= 0 && ScreenPos.X < ViewportWidth && ScreenPos.Y < ViewportHeight)
			{
				//获取相机，进行射线检测，判断是否有阻挡
				FHitResult Hit;
				FVector CameraLoc;
				FRotator CameraRot;
				PC->GetPlayerViewPoint(CameraLoc, CameraRot);

				FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(TargetingTrace), true, OwningPlayer) ;

				//在visiblity上进行line射线检测,前者返回bool类型，检测到的对象存放在Hit中
				if (!OwningPlayer->GetWorld()->LineTraceSingleByChannel(Hit,CameraLoc,ActorPos,ECC_Visibility,TraceParams)
					|| Hit.GetActor()== Actor)
				{
					Candidates.Add(FTargetCandidate(Actor, 0.0f, ScreenPos));
				}
			}
		}
	}

	return Candidates;
}
