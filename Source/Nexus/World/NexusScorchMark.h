// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NexusScorchMark.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UCLASS()
class ANexusScorchMark : public AActor
{
	GENERATED_BODY()

public:
	ANexusScorchMark();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category="Scorch") TObjectPtr<UStaticMeshComponent> ScorchMesh;

	UPROPERTY(EditAnywhere, Category="Scorch", meta=(Units="s", ClampMin="0.1", ClampMax="10.0"))
	float FadeDuration = 3.0f;

private:
	float ElapsedTime = 0.0f;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ScorchMaterial;
};
