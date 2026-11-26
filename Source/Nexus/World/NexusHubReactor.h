// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NexusHubReactor.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;

/**
 *  Monumental reactor at the centre of the power chamber hub (spec ENV-06).
 *  Wired to the power network: it idles dimly, steps up with each restored station
 *  and only reaches full brightness at 3/3. The halo rings turn faster as power returns.
 *  Event driven (objective delegate); the tick only animates the rings and the ramp.
 */
UCLASS()
class ANexusHubReactor : public AActor
{
	GENERATED_BODY()

public:

	ANexusHubReactor();

	/** Brightness while no station is active (0..1) */
	UPROPERTY(EditAnywhere, Category="Power", meta=(ClampMin=0, ClampMax=1))
	float DormantLevel = 0.1f;

	/** Seconds to ramp between power levels */
	UPROPERTY(EditAnywhere, Category="Power", meta=(ClampMin=0.1))
	float RampTime = 1.6f;

	UPROPERTY(EditAnywhere, Category="Power")
	FLinearColor EnergyColor = FLinearColor(0.05f, 0.258f, 0.776f);

	/** Halo ring rotation at full power (deg/s); the upper ring turns the other way */
	UPROPERTY(EditAnywhere, Category="Power")
	float RingSpeed = 24.0f;

	/** Showcase/menu stages only: a value >= 0 holds this level instead of following the power network */
	UPROPERTY(EditAnywhere, Category="Power", meta=(ClampMax=1))
	float DisplayLevelOverride = -1.0f;

	/** Level the reactor is heading for, from the share of active stations */
	float GetTargetLevel() const { return TargetLevel; }

	/** Current displayed level (ramps toward the target) */
	float GetLevel() const { return Level; }

	/** Maps a station count to a reactor level: dim until all are active, full at 3/3 */
	static float LevelForProgress(int32 Activated, int32 Total, float Dormant);

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION()
	void HandleProgress(int32 Activated, int32 Total);

	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> BaseMesh;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> GlassMesh;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> CoreMesh;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> RingLower;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> RingUpper;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UPointLightComponent> CoreLight;

private:

	void ApplyLevel(float InLevel);

	float Level = 0.0f;
	float TargetLevel = 0.0f;
	float SurgeTime = 0.0f;

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CoreMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GlassMaterial;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> TrimMaterials;
};
