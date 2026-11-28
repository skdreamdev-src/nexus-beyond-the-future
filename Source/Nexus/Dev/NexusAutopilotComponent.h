// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NexusTypes.h"
#include "NexusAutopilotComponent.generated.h"

/**
 *  End-to-end smoke test that plays the mission like a player would, using NavMesh pathing and the
 *  real interaction system: briefing terminal -> each power node (nearest first) -> gateway -> ending.
 *
 *  Command line (game or packaged build):
 *    -NexusAutopilot            enable (player is invulnerable; enemies still run their AI)
 *    -NexusAutopilotQuit        exit the process with the result when finished
 *    -NexusAutopilotShots=N     save a screenshot every N seconds (needs rendering)
 *    -NexusAutopilotCinematic   ease the camera onto the running direction instead of snapping it (trailer capture)
 *    -NexusAutopilotQuitDelay=S seconds between the result and the exit (default 3; longer keeps the end screen)
 *    -NexusPhotos=WxH           photo-mode stills at story moments (Dev/NexusPhotoDirector, ADR-023)
 *  Result lines in the log: "NEXUS_AUTOPILOT RESULT: PASS ..." or "NEXUS_AUTOPILOT RESULT: FAIL ...".
 */
UCLASS(ClassGroup=(Nexus))
class UNexusAutopilotComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UNexusAutopilotComponent();

	/**
	 *  The player controller calls this when a level's end screen appears. On the last level (or without
	 *  -NexusAutopilotCampaign) this is the verdict; otherwise the level's result is written and the run presses
	 *  NEXT SECTOR and carries on in the next map (ADR-024).
	 */
	void NotifyEndScreenShown(const FNexusLevelResult& Result);

	bool IsActive() const { return bEnabled; }

	/**
	 *  Starts a run from code, for the UI flow QA driver (ADR-021). Never quits the process.
	 *  StopAfterNodes > 0: stop and stand still once that many power stations are online.
	 */
	void BeginRun(int32 InStopAfterNodes);

protected:

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	enum class EStep : uint8 { Starting, MovingToTarget, Interacting, Holding, MovingToGateway, WaitingForEnding, Done };

	void BuildPlan();
	void StartNextTarget();
	void Finish(bool bPass, const FString& Reason);
	/** Writes Saved/Autopilot/<FileName> (Shipping has no log); campaign runs append each level's line */
	void WriteReport(const TCHAR* Verdict, const FString& Reason, const FString& FileName) const;
	double AverageFps() const;
	void TakeScreenshot(const TCHAR* Tag);
	/** Turns the camera towards Desired: at once in test runs, eased in cinematic runs */
	void AimCamera(APlayerController* PC, const FRotator& Desired, float DeltaTime, float Speed);
	/** Turns the hero towards Desired: at once in test runs, quickly eased in cinematic runs */
	void TurnHero(class ANexusCharacter* Hero, const FRotator& Desired, float DeltaTime);
	void WatchForPhotos(class ANexusCharacter* Hero);
	class ANexusCharacter* GetHero() const;

	bool bEnabled = false;
	bool bQuitWhenDone = false;
	bool bCinematic = false;
	/** -NexusAutopilotCampaign: carry on through NEXT SECTOR until the last level's end screen (ADR-024) */
	bool bCampaign = false;
	float QuitDelay = 3.0f;
	/** Photo runs: how long to stay at an interactable before moving on, so its photo shows it (0 otherwise) */
	float HoldTime = 0.0f;
	int32 StopAfterNodes = 0;
	float ShotInterval = 0.0f;
	float ShotTimer = 0.0f;
	int32 ShotIndex = 0;

	EStep Step = EStep::Starting;
	float StepTime = 0.0f;
	float TotalTime = 0.0f;

	/** Report data, also written in Shipping (which has no log): Saved/Autopilot/AutopilotResult.txt */
	double ProcessSecondsAtBeginPlay = 0.0;
	double FirstTickTime = 0.0;
	int32 Frames = 0;
	float RepathTimer = 0.0f;
	bool bFighting = false;
	float InteractAttemptTimer = 0.0f;

	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> Plan;
	int32 PlanIndex = -1;
	UPROPERTY(Transient) TObjectPtr<AActor> Gateway;

	/** Photo mode (-NexusPhotos=WxH), created at run time */
	UPROPERTY(Transient) TObjectPtr<class UNexusPhotoDirector> Photos;
	TSet<FName> Engaged;
};
