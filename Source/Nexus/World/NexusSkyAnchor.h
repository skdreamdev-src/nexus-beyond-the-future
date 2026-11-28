// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NexusSkyAnchor.generated.h"

class UMaterialInstanceDynamic;

/**
 *  Keeps the far sky at infinity (ADR-025). The sky dome and the planet are real meshes a few kilometres away; on the
 *  campaign's 300-400 m sectors the planet would drift and grow as the player walks (about 1 degree per 100 m) and a
 *  player could walk toward the dome's edge. Every frame, after the camera has moved, the followers are placed at
 *  the camera plus the offset they had from this anchor when play began, so their direction and size never change.
 *
 *  It also gives the planet its light: SunDirection (world space, toward the sun) goes to the planet's materials,
 *  and the planet turns slowly on its own axis (its clouds drift in the material).
 */
UCLASS()
class ANexusSkyAnchor : public AActor
{
	GENERATED_BODY()

public:

	ANexusSkyAnchor();

	/** Meshes that stay at a fixed offset from the camera (the sky dome and the planet) */
	UPROPERTY(EditAnywhere, Category="Sky")
	TArray<TObjectPtr<AActor>> Followers;

	/** The planet among the followers: gets SunDirection and the slow spin */
	UPROPERTY(EditAnywhere, Category="Sky")
	TObjectPtr<AActor> Planet;

	/** World-space direction from the planet toward its sun */
	UPROPERTY(EditAnywhere, Category="Sky")
	FVector SunDirection = FVector(-0.42f, 0.89f, 0.15f);

	/** The planet's rotation about its own axis, degrees per second (a day would be far slower; this reads as alive) */
	UPROPERTY(EditAnywhere, Category="Sky")
	float PlanetSpinDegreesPerSecond = 0.25f;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:

	TArray<FVector> Offsets;
	FVector PlanetAxis = FVector::UpVector;
};
