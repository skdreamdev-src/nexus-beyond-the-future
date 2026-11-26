// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NexusInteractionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNexusInteractionFocusChanged, AActor*, FocusedActor, FText, Prompt);

/**
 *  Finds the best interactable in front of the owner and exposes a prompt.
 *  Scans on a timer (not every frame): sphere overlap -> interface + CanInteract -> facing angle -> line of sight.
 */
UCLASS(ClassGroup=(Nexus), meta=(BlueprintSpawnableComponent))
class UNexusInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UNexusInteractionComponent();

	/** Interacts with the focused actor if it is still valid. Returns true if an interaction happened. */
	UFUNCTION(BlueprintCallable, Category="Interaction")
	bool TryInteract();

	UFUNCTION(BlueprintPure, Category="Interaction")
	AActor* GetFocusedActor() const { return FocusedActor.Get(); }

	/** Re-evaluates the focus immediately */
	void RefreshFocus();

	UPROPERTY(BlueprintAssignable, Category="Interaction")
	FOnNexusInteractionFocusChanged OnFocusChanged;

	/** Search radius from the owner */
	UPROPERTY(EditAnywhere, Category="Interaction", meta=(Units="cm"))
	float InteractionRadius = 240.0f;

	/** Max angle between the owner's facing and the target (degrees) */
	UPROPERTY(EditAnywhere, Category="Interaction", meta=(Units="deg"))
	float MaxFacingAngle = 80.0f;

	UPROPERTY(EditAnywhere, Category="Interaction", meta=(Units="s"))
	float ScanInterval = 0.1f;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	void SetFocus(AActor* NewFocus);

	TWeakObjectPtr<AActor> FocusedActor;
	FText FocusedPrompt;
	FTimerHandle ScanTimer;
};
