// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NexusInteractable.h"
#include "NexusTypes.h"
#include "NexusPowerNode.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class USphereComponent;
class UAudioComponent;
class UMaterialInstanceDynamic;
class ANexusPowerNode;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNexusPowerNodeActivated, ANexusPowerNode*, Node);

/**
 *  One reusable power station. Place three instances and give each a NodeName.
 *  Inactive (dim amber core) -> Activating (short power-up sequence) -> Active (cyan core, spinning rings).
 *  Activates exactly once and reports to UNexusObjectiveSubsystem when the sequence finishes.
 */
UCLASS()
class ANexusPowerNode : public AActor, public INexusInteractable
{
	GENERATED_BODY()

public:

	ANexusPowerNode();

	// INexusInteractable
	virtual bool CanInteract(const AActor* InteractingActor) const override;
	virtual FText GetInteractionPrompt() const override;
	virtual void Interact(AActor* InteractingActor) override;
	virtual FVector GetInteractionFocusPoint() const override;
	virtual FVector GetApproachLocation() const override;
	virtual void SetInteractionHighlight(bool bHighlighted) override;

	UFUNCTION(BlueprintPure, Category="Power Node")
	ENexusPowerNodeState GetState() const { return State; }

	UFUNCTION(BlueprintPure, Category="Power Node")
	FText GetNodeName() const { return NodeName; }

	/** Skips the power-up sequence (tests, debug) */
	void ActivateImmediately(AActor* InteractingActor);

	UPROPERTY(BlueprintAssignable, Category="Power Node")
	FOnNexusPowerNodeActivated OnActivated;

	/** Display name used in prompts and banners */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Power Node")
	FText NodeName;

	UPROPERTY(EditAnywhere, Category="Power Node", meta=(Units="s", ClampMin=0))
	float ActivationDuration = 1.6f;

	UPROPERTY(EditAnywhere, Category="Power Node")
	FLinearColor InactiveColor = FLinearColor(1.0f, 0.35f, 0.04f);

	/** Energy azure (docs/art/STYLE_GUIDE.md, measured #3F8BE4) */
	UPROPERTY(EditAnywhere, Category="Power Node")
	FLinearColor ActiveColor = FLinearColor(0.06f, 0.30f, 0.95f);

	/** How far the core light and core glow spike above their active level the moment the node comes online (1 = no surge) */
	UPROPERTY(EditAnywhere, Category="Power Node|Online Surge", meta=(ClampMin=1, UIMax=4))
	float OnlineSurgeScale = 2.0f;

	/** How long the online surge takes to settle back to the active level (eases out) */
	UPROPERTY(EditAnywhere, Category="Power Node|Online Surge", meta=(Units="s", ClampMin=0))
	float OnlineSurgeDuration = 0.5f;

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> CoreMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> RingUpper;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> RingLower;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> ScreenMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> GlassMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> ConsoleMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UPointLightComponent> CoreLight;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USphereComponent> InteractionVolume;

private:

	void ApplyVisuals(float PowerAlpha);
	void FinishActivation();

	ENexusPowerNodeState State = ENexusPowerNodeState::Inactive;
	float ActivationElapsed = 0.0f;
	float ActiveElapsed = 0.0f;
	float SurgePeakIntensity = 0.0f;
	bool bSurgeLogged = false;
	bool bHighlighted = false;

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CoreMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ScreenMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CapMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GlassMaterial;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> HumAudio;
	TWeakObjectPtr<AActor> ActivatingInstigator;
};
