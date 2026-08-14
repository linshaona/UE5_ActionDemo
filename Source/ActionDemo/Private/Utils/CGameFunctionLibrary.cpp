// make by linshao


#include "Utils/CGameFunctionLibrary.h"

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
