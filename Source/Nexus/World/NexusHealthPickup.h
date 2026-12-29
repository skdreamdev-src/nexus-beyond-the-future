// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NexusHealthPickup.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class ANexusCharacter;

/**
 *  Health pack (spec PR-05): a white hard case with a red cross that bobs and spins over a small glow ring.
 *  The player picks it up by walking through it. It heals HealAmount and is consumed once.
 *  At full health it is left in place and retried while the player stays inside the trigger.
 */
UCLASS()
class ANexusHealthPickup : public AActor
{
	GENERATED_BODY()

public:

	ANexusHealthPickup();

	UPROPERTY(EditAnywhere, Category="Pickup", meta=(ClampMin=0))
	float HealAmount = 4.0f;

	/** Beacon: at or below this share of the hero's health the glow starts to beat, stronger the lower the health */
	UPROPERTY(EditAnywhere, Category="Pickup|Beacon", meta=(ClampMin=0, ClampMax=1))
	float BeaconHealthFraction = 0.5f;

	/** Glow at the top of a beat, as a multiple of the resting glow, when the hero is almost dead */
	UPROPERTY(EditAnywhere, Category="Pickup|Beacon", meta=(ClampMin=1))
	float BeaconPeakScale = 4.0f;

	/** Beats per second; kept slow on purpose, a call and not a strobe */
	UPROPERTY(EditAnywhere, Category="Pickup|Beacon", meta=(ClampMin=0, ClampMax=2))
	float BeaconBeatsPerSecond = 1.1f;

	/** How strongly the pack calls: 0 above Threshold or when dead, rising to 1 as the health share nears 0 */
	static float ComputeBeaconUrgency(float HealthFraction, float Threshold);

	/** Moves the glow towards the beat for this health share (called from Tick) */
	void UpdateBeacon(float HealthFraction, float DeltaSeconds);

	UFUNCTION(BlueprintPure, Category="Pickup")
	bool IsConsumed() const { return bConsumed; }

	/** Heals the character if it is alive and injured and the pack is unused; returns true if the pack was used */
	bool TryConsume(ANexusCharacter* Character);

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<USceneComponent> Root;   // at floor level
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<USphereComponent> Trigger;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> CaseMesh;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> RingMesh;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UPointLightComponent> Glow;

private:

	void RetryOverlapping();

	bool bConsumed = false;
	float Phase = 0.0f;
	float RestingGlow = 0.0f;     // the light's own intensity, read at BeginPlay
	float BeaconUrgency = 0.0f;   // eased
	float BeaconPhase = 0.0f;     // in beats
	float BeaconPeak = 0.0f;      // brightest glow so far, for the log
	FTimerHandle RetryTimer;
};
