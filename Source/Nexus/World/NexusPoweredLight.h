// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NexusPoweredLight.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 *  A district light wired to the power network: dark (or amber emergency) until enough nodes are
 *  active, then flickers on. Makes restoring each station visibly change the world.
 *  The power travels: lights near the restored station come on first and the rest follow outwards.
 *  Movable, shadowless point light: cheap on the target integrated GPU.
 */
UCLASS()
class ANexusPoweredLight : public AActor
{
	GENERATED_BODY()

public:

	ANexusPoweredLight();

	/** Number of active power nodes required before this light turns on */
	UPROPERTY(EditAnywhere, Category="Power", meta=(ClampMin=1, ClampMax=3))
	int32 RequiredActiveNodes = 1;

	/** Emergency lights glow amber while unpowered */
	UPROPERTY(EditAnywhere, Category="Power")
	bool bEmergencyWhileUnpowered = false;

	UPROPERTY(EditAnywhere, Category="Power")
	FLinearColor PoweredColor = FLinearColor(0.25f, 0.5f, 1.0f);

	UPROPERTY(EditAnywhere, Category="Power", meta=(Units="cd"))
	float PoweredIntensity = 40.0f;

	UPROPERTY(EditAnywhere, Category="Power", meta=(Units="cm"))
	float Radius = 900.0f;

	UPROPERTY(EditAnywhere, Category="Power")
	bool bShowFixture = true;

	/** How fast the power spreads out from the restored station. 0 = every light starts at once */
	UPROPERTY(EditAnywhere, Category="Power|Wave", meta=(ClampMin=0, Units="cm/s"))
	float PowerWaveSpeed = 6000.0f;

	/** Lights further away than the wave gets in this time start together at this time */
	UPROPERTY(EditAnywhere, Category="Power|Wave", meta=(ClampMin=0, Units="s"))
	float MaxPowerWaveDelay = 2.0f;

	/** Loudness of the relay clunk as this light catches. 0 = silent */
	UPROPERTY(EditAnywhere, Category="Power|Wave", meta=(ClampMin=0, ClampMax=1))
	float RelayClunkVolume = 0.5f;

	/** Seconds the wave needs for Distance, 0 to MaxDelay (a speed of 0 or less means no wave) */
	static float ComputeWaveDelay(float Distance, float Speed, float MaxDelay);

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION()
	void HandleProgress(int32 Activated, int32 Total);

	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> Fixture;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UPointLightComponent> Light;

private:

	void ApplyLevel(float Level, bool bEmergency);

	/** The relay clunk, if the player is near enough to hear it and no other light has just made one */
	void PlayRelayClunk();

	bool bPowered = false;
	/** The wave has arrived and the light has started to flicker on */
	bool bCaught = false;
	/** Seconds since the power arrived; negative while the wave is still on its way */
	float PowerUpElapsed = -1.0f;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FixtureMaterial;
};
