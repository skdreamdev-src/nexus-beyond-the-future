// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "NexusMenuGameMode.generated.h"

class UNexusMainMenuWidget;
class UAudioComponent;

/** Main menu map game mode: no playable pawn, a slowly drifting cinematic camera and the menu UI */
UCLASS()
class ANexusMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	ANexusMenuGameMode();
};

/** Shows the main menu and frames the scene through the camera tagged "MenuCamera" */
UCLASS()
class ANexusMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:

	ANexusMenuPlayerController();

	UNexusMainMenuWidget* GetMenuWidget() const { return MenuWidget; }

protected:

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:

	/** Keeps the backdrop black until the scene can be drawn, then fades in */
	UPROPERTY(VisibleAnywhere, Category="NEXUS")
	TObjectPtr<class UNexusWarmupComponent> Warmup;

	UPROPERTY(Transient) TObjectPtr<UNexusMainMenuWidget> MenuWidget;
	UPROPERTY(Transient) TObjectPtr<AActor> MenuCamera;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Music;

	FTransform CameraStart;
	float Elapsed = 0.0f;
};
