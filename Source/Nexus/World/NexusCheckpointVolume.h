// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NexusCheckpointVolume.generated.h"

class UBoxComponent;
class UArrowComponent;

/**
 *  Sets the player's respawn point when entered (actor location/rotation, snapped to the floor).
 *  Adapted from the template's CombatCheckpointVolume.
 */
UCLASS()
class ANexusCheckpointVolume : public AActor
{
	GENERATED_BODY()

public:

	ANexusCheckpointVolume();

	/** Optional banner when first reached */
	UPROPERTY(EditAnywhere, Category="Checkpoint")
	bool bAnnounce = true;

protected:

	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UBoxComponent> Box;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UArrowComponent> SpawnDirection;

private:

	bool bReached = false;
};
