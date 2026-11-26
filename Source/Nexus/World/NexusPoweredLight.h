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
	FLinearColor PoweredColor = FLinearColor(0.35f, 0.8f, 1.0f);

	UPROPERTY(EditAnywhere, Category="Power", meta=(Units="cd"))
	float PoweredIntensity = 40.0f;

	UPROPERTY(EditAnywhere, Category="Power", meta=(Units="cm"))
	float Radius = 900.0f;

	UPROPERTY(EditAnywhere, Category="Power")
	bool bShowFixture = true;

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

	bool bPowered = false;
	float PowerUpElapsed = -1.0f;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FixtureMaterial;
};
