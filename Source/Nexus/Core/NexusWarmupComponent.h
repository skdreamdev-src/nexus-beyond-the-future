// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NexusWarmupComponent.generated.h"

/**
 *  Holds the screen black after a map loads until the scene can actually be drawn, then fades in.
 *
 *  In packaged builds UE 5.8 creates a primitive's render proxy only once its precached pipeline states (PSOs) are
 *  compiled. On the target iGPU that takes about 10 s after each map load, so without this gate the player sees
 *  an empty or half-built world (measured 2026-11-26: 0 of 582 district primitives drawn 6 s after load). In the
 *  editor the pipelines are already cached and the gate opens within a frame or two.
 *
 *  Lives on a local player controller. Optionally pauses the game while waiting, so AI and timers do not run
 *  while the player cannot see. See ADR-020.
 */
UCLASS(ClassGroup=(Nexus))
class UNexusWarmupComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UNexusWarmupComponent();

	/** Seconds of fade-in once the scene is ready */
	UPROPERTY(EditAnywhere, Category="Warmup")
	float FadeInTime = 1.5f;

	/** Pause the game while warming up (gameplay maps) */
	UPROPERTY(EditAnywhere, Category="Warmup")
	bool bPauseWhileWarming = false;

	/** The pipeline queue must stay empty this long before the gate opens */
	UPROPERTY(EditAnywhere, Category="Warmup")
	float StableTime = 0.5f;

	/** Open the gate anyway after this long */
	UPROPERTY(EditAnywhere, Category="Warmup")
	float MaxWait = 30.0f;

	bool IsSceneReady() const { return bReady; }

	/** Real seconds the gate held the screen, and the largest pipeline queue seen (for the autopilot report) */
	float GetWarmupSeconds() const { return WarmupSeconds; }
	uint32 GetPeakRequests() const { return PeakRequests; }
	bool TimedOut() const { return bTimedOut; }

	/** Runs the callback when the gate opens, or right away if it is already open */
	void WhenSceneReady(const FSimpleDelegate& Callback);

	/** True when no pipeline-state precache request is pending */
	static bool ArePipelinesReady();

protected:

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	void OpenGate(bool bInTimedOut);

	FSimpleMulticastDelegate OnSceneReady;

	double StartTime = 0.0;
	double LastTime = 0.0;
	float Stable = 0.0f;
	uint32 PeakRequests = 0;
	float WarmupSeconds = 0.0f;
	bool bReady = false;
	bool bTimedOut = false;
	bool bPausedByWarmup = false;
};
