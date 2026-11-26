// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NexusPatrolRoute.generated.h"

/**
 *  Ordered patrol waypoints (actor-local, editable with in-viewport widgets).
 *  Assign to an enemy's PatrolRoute; the AI loops through the points.
 */
UCLASS()
class ANexusPatrolRoute : public AActor
{
	GENERATED_BODY()

public:

	ANexusPatrolRoute();

	int32 NumPoints() const { return Waypoints.Num(); }

	/** World-space waypoint (index wraps) */
	FVector GetPoint(int32 Index) const;

	/** Index of the waypoint closest to a world location, or INDEX_NONE */
	int32 FindNearestIndex(const FVector& WorldLocation) const;

	UPROPERTY(EditAnywhere, Category="Patrol", meta=(MakeEditWidget=true))
	TArray<FVector> Waypoints;

	/** Seconds to pause at each waypoint */
	UPROPERTY(EditAnywhere, Category="Patrol", meta=(Units="s"))
	float WaitTime = 1.5f;

#if WITH_EDITOR
	virtual void OnConstruction(const FTransform& Transform) override;
#endif
};
