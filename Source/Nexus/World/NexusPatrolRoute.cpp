// NEXUS: Beyond the Future

#include "NexusPatrolRoute.h"
#include "Components/BillboardComponent.h"
#include "DrawDebugHelpers.h"

ANexusPatrolRoute::ANexusPatrolRoute()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
#if WITH_EDITORONLY_DATA
	if (UBillboardComponent* Billboard = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Billboard")))
	{
		Billboard->SetupAttachment(RootComponent);
	}
#endif
	SetHidden(true);
}

FVector ANexusPatrolRoute::GetPoint(int32 Index) const
{
	if (Waypoints.Num() == 0)
	{
		return GetActorLocation();
	}
	const int32 Wrapped = ((Index % Waypoints.Num()) + Waypoints.Num()) % Waypoints.Num();
	return GetActorTransform().TransformPosition(Waypoints[Wrapped]);
}

int32 ANexusPatrolRoute::FindNearestIndex(const FVector& WorldLocation) const
{
	int32 Best = INDEX_NONE;
	float BestDistSq = TNumericLimits<float>::Max();
	for (int32 i = 0; i < Waypoints.Num(); ++i)
	{
		const float DistSq = FVector::DistSquared(GetPoint(i), WorldLocation);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = i;
		}
	}
	return Best;
}

#if WITH_EDITOR
void ANexusPatrolRoute::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// Visualize the loop in the editor viewport
	if (UWorld* World = GetWorld(); World && !World->IsGameWorld())
	{
		for (int32 i = 0; i < Waypoints.Num(); ++i)
		{
			DrawDebugLine(World, GetPoint(i), GetPoint(i + 1), FColor::Orange, false, 3.0f, 0, 4.0f);
		}
	}
}
#endif
