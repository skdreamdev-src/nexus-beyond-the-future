// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "Tasks/Task.h"
#include "NexusCaptureSubsystem.generated.h"

struct FNexusSoundEvent;
class UAudioComponent;
class IImageWrapperModule;
class FFrameGrabber;

/**
 *  Trailer recorder (ADR-023). With -NexusRecord=<folder> the game runs on a fixed game-time step (30 per second by
 *  default) and every frame is saved, UI included, however long the GPU takes to draw it. A machine that renders about
 *  20 frames a second thus records smooth 30 fps footage of real gameplay (played by the autopilot).
 *  - Frames come from the window's back buffer as Slate presents it (FFrameGrabber, MovieSceneCapture module), so the
 *    UI is painted exactly once per frame. Slate's own clock is fixed to the same step, so HUD timers and fades run in
 *    game time in the footage.
 *  - frames.csv: frame, game seconds, real seconds, map, camera position and rotation (the listener for the mix)
 *  - sounds.csv: every sound the game started (NexusVisuals::OnSoundPlayed) with its frame, position, volume and pitch;
 *    every third frame the position, volume and pitch of each looping emitter; loop_stop when the game stops a loop.
 *    Audio itself is not captured (it runs in real time); the soundtrack is rebuilt from these logs.
 *  - summary.txt: frame counts, size, step, real time
 *  Options: -NexusRecordFPS=30  -NexusRecordQuality=92  -NexusRecordPngEvery=N (also save every Nth frame as PNG)
 *           -NexusRecordMaxFrames=N (stop and quit after N frames: a quick check of size and capture)
 */
UCLASS()
class UNexusCaptureSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bRecording; }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual bool IsTickableInEditor() const override { return false; }

private:

	void EnsureGrabber();
	void DrainFrames();
	void Save(int64 Index, TArray<FColor>&& Pixels, FIntPoint Size);
	void HandleSound(const FNexusSoundEvent& Event);
	void HandleSoundStop(const UAudioComponent* Component);
	void FlushLogs();
	void StopRecording();

	FString OutDir;
	int32 Fps = 30;
	int32 Quality = 92;
	int32 PngEvery = 0;
	int32 MaxFrames = 0;
	bool bRecording = false;

	int64 RequestedFrame = -1;
	int32 FramesSaved = 0;
	int32 PngsSaved = 0;
	FIntPoint FrameSize = FIntPoint::ZeroValue;
	double GameSeconds = 0.0;
	double StartReal = 0.0;
	IImageWrapperModule* ImageWrapper = nullptr;

	TSharedPtr<FFrameGrabber> Grabber;   // shared: the deleter is captured where FFrameGrabber is complete
	TArray<UE::Tasks::FTask> Writes;

	bool bSlateFixedBefore = false;
	double SlateFixedDeltaBefore = 1.0 / 60.0;

	FDelegateHandle SoundHandle;
	FDelegateHandle StopHandle;
	int32 SkippedFrames = 0;

	TArray<FString> FrameLines;
	TArray<FString> SoundLines;
	struct FLoop
	{
		int32 Id = 0;
		TWeakObjectPtr<const UAudioComponent> Component;
		bool bStopped = false;
	};
	TArray<FLoop> Loops;
	int32 NextLoopId = 0;
	/** Every attached sound (looping or not) gets an id, so an explicit stop can be logged against it */
	TMap<TWeakObjectPtr<const UAudioComponent>, int32> AttachedIds;
};
