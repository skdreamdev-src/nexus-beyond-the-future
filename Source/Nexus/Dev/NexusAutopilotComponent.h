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
 *  Result lines in the log: "NEXUS_AUTOPILOT RESULT: PASS ..." or "NEXUS_AUTOPILOT RESULT: FAIL ...".
 */
UCLASS(ClassGroup=(Nexus))
class UNexusAutopilotComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UNexusAutopilotComponent();

	/** The player controller calls this when the end screen appears */
	void NotifyEndScreenShown(const FNexusMissionStats& Stats);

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

	enum class EStep : uint8 { Starting, MovingToTarget, Interacting, MovingToGateway, WaitingForEnding, Done };

	void BuildPlan();
	void StartNextTarget();
	void Finish(bool bPass, const FString& Reason);
	void TakeScreenshot(const TCHAR* Tag);
	class ANexusCharacter* GetHero() const;

	bool bEnabled = false;
	bool bQuitWhenDone = false;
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
};
