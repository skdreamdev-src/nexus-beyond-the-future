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

	/** Perf probe: seconds to wait after a camera or visibility change before sampling */
	UPROPERTY(EditAnywhere, Category="Showcase|Perf Probe")
	float ProbeSettleTime = 1.5f;

	/** Perf probe: seconds of GPU frame times averaged per variant */
	UPROPERTY(EditAnywhere, Category="Showcase|Perf Probe")
	float ProbeSampleTime = 4.0f;

protected:

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:

	void Finish();

	/** -NexusShowcaseHighRes=WxH: capture each view at this size with HighResShot (scene only, no UI) */
	FString HighResSize;

	/**
	 *  Perf probe (-NexusPerfProbe, optional -NexusPerfCams=Shot_04,Shot_10): instead of screenshots, holds each
	 *  camera and averages the GPU frame time with everything visible, then with one asset group hidden at a
	 *  time, then everything visible again. The difference is that group's cost on that view. Results are
	 *  logged as NEXUS_PERF lines; the first camera also gets ProfileGPU pass breakdowns for the all-visible
	 *  step and for one more variant (-NexusPerfProfile=<variant name part>, default AllPhaseC).
	 *  -NexusPerfCVars=r.Foo=0+r.Bar=2 adds one variant per console variable, set only for that variant.
	 */
	struct FProbeGroup
	{
		FString Name;
		TArray<TWeakObjectPtr<AActor>> Actors;
		bool bPhaseC = false;
	};
	struct FProbeCVar
	{
		FString Name;
		FString Value;
		FString Original;
	};
	void BuildProbeGroups();
	void ApplyProbeVariant(int32 Variant);
	FString ProbeVariantName(int32 Variant) const;
	void TickPerfProbe(float DeltaSeconds, class APlayerController* PC);

	UPROPERTY(Transient) TArray<TObjectPtr<ACameraActor>> Cameras;
	int32 Index = -1;
	float Elapsed = 0.0f;
	bool bCaptured = false;
	bool bQuitWhenDone = false;

	/** Packaged builds: wait until the warm-up gate is open (or the pipeline queue is empty) and faded in */
	bool bSceneWarm = false;
	float WarmClock = 0.0f;
	float WarmTotal = 0.0f;

	bool bPerfProbe = false;
	TArray<FProbeGroup> ProbeGroups;
	TArray<FProbeCVar> ProbeCVars;
	FString ProbeProfileVariant = TEXT("AllPhaseC");
	/** Variant ids for each camera: -1 everything visible, 0..N-1 one group hidden, N all Phase C groups hidden,
	 *  N+1+k console variable k set */
	TArray<int32> ProbeVariants;
	int32 ProbeStep = 0;
	double ProbeGpuMsSum = 0.0;
	double ProbeFrameMsSum = 0.0;
	int32 ProbeFrames = 0;
	/** Per camera: average GPU ms per variant step, and the totals across cameras */
	TArray<double> ProbeCameraResults;
	TArray<double> ProbeDeltaTotals;
	int32 ProbeCamerasDone = 0;
	bool bProfiledGpu = false;
};

/** Spectator-only game mode for showcase/turnaround maps */
UCLASS()
class ANexusShowcaseGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	ANexusShowcaseGameMode();
};
