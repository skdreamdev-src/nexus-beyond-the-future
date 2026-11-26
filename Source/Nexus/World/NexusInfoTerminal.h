// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NexusInteractable.h"
#include "NexusInfoTerminal.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class USphereComponent;
class UMaterialInstanceDynamic;

/**
 *  Readable terminal: shows a title and body text on the HUD. Delivers the briefing
 *  (bIsBriefing advances the objective) and optional data logs counted on the end screen.
 */
UCLASS()
class ANexusInfoTerminal : public AActor, public INexusInteractable
{
	GENERATED_BODY()

public:

	ANexusInfoTerminal();

	// INexusInteractable
	virtual bool CanInteract(const AActor* InteractingActor) const override { return true; }
	virtual FText GetInteractionPrompt() const override;
	virtual void Interact(AActor* InteractingActor) override;
	virtual FVector GetInteractionFocusPoint() const override;
	virtual FVector GetApproachLocation() const override;
	virtual void SetInteractionHighlight(bool bHighlighted) override;

	bool HasBeenRead() const { return bHasBeenRead; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Terminal")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Terminal", meta=(MultiLine=true))
	FText Body;

	/** Reading this terminal completes the "access the terminal" objective */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Terminal")
	bool bIsBriefing = false;

	/** Counted as a collectible data log on the end screen */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Terminal")
	bool bIsDataLog = true;

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> BodyMesh;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> ScreenMesh;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UPointLightComponent> ScreenLight;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<USphereComponent> InteractionVolume;

private:

	void UpdateScreen();

	bool bHasBeenRead = false;
	bool bHighlighted = false;

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ScreenMaterial;
};
