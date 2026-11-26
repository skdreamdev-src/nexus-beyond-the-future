// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "NexusShowcaseDirector.generated.h"

class ACameraActor;

/**
 *  Captures a sequence of screenshots from CameraActors tagged "ShowcaseCam" (ordered by their
 *  second tag, e.g. "Shot_01_Front"). Used for model turnaround sheets, visual QA of the level
 *  and real in-engine portfolio screenshots.
 *
 *  Runs when the level starts with -NexusShowcase. -NexusShowcaseQuit exits when done.
 *  Images are written to Saved/Screenshots/<platform>/Showcase_<tag>.png
 */
UCLASS()
class ANexusShowcaseDirector : public AActor
{
	GENERATED_BODY()

public:

	ANexusShowcaseDirector();

	/** Seconds to wait on each camera before capturing (lets TAA and streaming settle) */
	UPROPERTY(EditAnywhere, Category="Showcase")
	float SettleTime = 2.0f;

	/** Include the HUD/UI in captures */
	UPROPERTY(EditAnywhere, Category="Showcase")
	bool bCaptureUI = false;

	/** Run even without the command-line switch */
	UPROPERTY(EditAnywhere, Category="Showcase")
	bool bAutoRun = false;

protected:

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:

	void Finish();

	UPROPERTY(Transient) TArray<TObjectPtr<ACameraActor>> Cameras;
	int32 Index = -1;
	float Elapsed = 0.0f;
	bool bCaptured = false;
	bool bQuitWhenDone = false;
};

/** Spectator-only game mode for showcase/turnaround maps */
UCLASS()
class ANexusShowcaseGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	ANexusShowcaseGameMode();
};
