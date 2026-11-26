// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "NexusInteractable.generated.h"

UINTERFACE(MinimalAPI, NotBlueprintable)
class UNexusInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 *  Contract for anything the player can use with the Interact input (power nodes, terminals).
 *  Interactables must own a primitive with object type WorldDynamic that is query-enabled
 *  so UNexusInteractionComponent's overlap query can find them.
 */
class INexusInteractable
{
	GENERATED_BODY()

public:

	/** True if Interact() would do something right now */
	virtual bool CanInteract(const AActor* InteractingActor) const = 0;

	/** Short verb phrase for the prompt, e.g. "Activate Power Node Alpha" */
	virtual FText GetInteractionPrompt() const = 0;

	/** Performs the interaction. Implementations must validate state again (input may arrive late). */
	virtual void Interact(AActor* InteractingActor) = 0;

	/** World point the player must be able to see to interact */
	virtual FVector GetInteractionFocusPoint() const = 0;

	/** Ground position a navigating agent should walk to before interacting */
	virtual FVector GetApproachLocation() const = 0;

	/** Visual focus feedback (outline/glow) */
	virtual void SetInteractionHighlight(bool bHighlighted) {}
};
