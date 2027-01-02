// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "InputCoreTypes.h"
#include "NexusTypes.h"
#include "NexusGameplayQASubsystem.generated.h"

class ANexusCharacter;
class ANexusPlayerController;
class ANexusEnemyCharacter;
class ANexusSecurityDrone;
class ANexusSecurityAIController;
class ANexusPowerNode;
class ANexusInfoTerminal;
class ANexusHealthPickup;

/**
 *  Live gameplay acceptance checks in the real district (ADR-023). The unit tests check the AI state function and the
 *  objective rules in isolation; these run the shipped systems together: perception, NavMesh movement, the interaction
 *  scan, Enhanced Input and the HUD.
 *    T05      interaction prompt: shown when the player faces a station in reach with a clear line of sight; hidden when
 *             facing away, behind a wall, out of reach and once the station is used. Also the briefing terminal.
 *    T06/T07  the E key, sent through the game's input route, activates the station once; a second press adds nothing.
 *    HEAL     a health pack near a badly hurt hero beats; walking onto it heals them and makes the suit lights surge.
 *    T11      patrol: both drones and the patrolling robot visit every waypoint in route order without stalling; the
 *             guard without a route holds its post; a wall dropped on a drone's path is detected and the drone moves on.
 *    T12      detection and fairness: not seen from behind or through a wall, seen in the open, at least 0.9 s of alert
 *             before it acts, a laser that charges at least 1.0 s and misses a player who steps aside during its lock,
 *             and a chase speed below the player's jog speed.
 *    T13      losing the drone: a wall breaks its line of sight and the player gets away; it searches where it last saw
 *             the player, gives up, returns to its route and patrols.
 *  The player is teleported between set-ups and keeps god mode, except for the hit before the health pack check and
 *  the one laser hit that checks damage. While
 *  one drone is measured, the other units' sight is switched off so only that drone reacts.
 *
 *  Command line: -NexusGameplayQA [-NexusGameplayQAQuit] [-NexusGameplayQAShots]   (district map, editor game mode)
 *                -NexusUIFlow=gameplay   (the UI flow starts a mission from the menu, then these checks; works in Shipping)
 *  Output: Saved/Autopilot/GameplayQAResult.txt, lines in BootTrace.txt, log lines "NEXUS_GAMEPLAYQA", QA_*.png shots.
 *  Exit code (with -NexusGameplayQAQuit): 0 all checks passed, 1 a check failed.
 */
UCLASS()
class UNexusGameplayQASubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Starts the checks; the UI flow calls this once the district is ready. Quits the process only if asked. */
	void Begin(bool bInQuitWhenDone);

	bool IsFinished() const { return bFinished; }
	bool HasPassed() const { return bFinished && Failures == 0 && Passed > 0; }
	FString GetSummary() const;

private:

	using FProbe = TFunction<bool(FString&)>;

	struct FStep
	{
		FString Test;
		FString Name;
		FProbe Action;          // runs once after Settle; false fails the step
		FProbe Check;           // polled every frame until true; empty = passes once the action ran
		float Timeout = 5.0f;   // game seconds after the action
		float Settle = 0.3f;    // game seconds before the action
		bool bFatal = false;    // a failure ends the run (set-up)
		FString ShotOnPass;     // screenshot taken when the step passes (with -NexusGameplayQAShots)
	};

	struct FPatrolTrack
	{
		TWeakObjectPtr<ANexusEnemyCharacter> Enemy;
		TArray<FVector> Points;
		FVector Home = FVector::ZeroVector;
		int32 Last = INDEX_NONE;
		int32 Good = 0;             // arrivals (route units) in order
		float FirstAt = -1.0f;
		float LoopSeconds = -1.0f;
		float Stall = 0.0f;
		float MaxFromHome = 0.0f;
		FString Sequence;
		TArray<FString> Problems;
		int32 Target = INDEX_NONE;   // the waypoint the AI heads for (its own patrol index)
		float Closest = 0.0f;        // closest approach to that waypoint so far
		FString Targets;             // "index:closest cm" for each target it moved on from
	};

	struct FStateMark
	{
		float Time = 0.0f;
		ENexusAIState State = ENexusAIState::Idle;
	};

	struct FQueuedKey
	{
		FKey Key;
		bool bDown = true;
		float At = 0.0f;
	};

	// ---- Steps ------------------------------------------------------------------------
	void BuildSteps();
	FStep& Add(const FString& Test, const FString& Name, FProbe Action, FProbe Check, float Timeout = 5.0f, float Settle = 0.3f);
	/** The fixtures are found by the first step, so probes read them when they run, through these getters */
	FProbe PromptIs(TFunction<const AActor*()> Target);
	FProbe NoPrompt(float After = 0.3f);
	FProbe Hold(float Seconds, FProbe StillOk);
	FProbe MidLeg(TFunction<const ANexusSecurityDrone*()> Drone, float SecondsLeft);
	void Conclude(bool bPass, const FString& Detail);
	void Finish();
	float Elapsed() const { return Clock - StepClock; }

	// ---- World ------------------------------------------------------------------------
	ANexusCharacter* Hero() const;
	ANexusPlayerController* PC() const;
	FString PromptShown() const;
	AActor* Focused() const;
	bool FindFixtures(FString& Out);

	// ---- Placement --------------------------------------------------------------------
	bool NavPoint(const FVector& Near, FVector& Out, float Radius = 250.0f) const;
	bool PlaceHero(const FVector& Ground, float Yaw, FString& Out);
	void FaceHeroTo(const FVector& Point);
	bool ClearLine(const FVector& From, const FVector& To, const AActor* IgnoreA, const AActor* IgnoreB) const;
	/** The first actor the drone's laser trace (static, dynamic and pawn objects) would hit from its eye to the player's chest */
	AActor* LaserBlocker(const ANexusSecurityDrone* Drone) const;
	AActor* LaserBlockerAt(const ANexusSecurityDrone* Drone, const FVector& Chest) const;
	/** A NavMesh spot 9-12 m ahead of the drone, inside its view cone, with clear sight and a clear laser line */
	bool FindSpotAhead(const ANexusSecurityDrone* Drone, FVector& OutSpot, FString& Out) const;
	void SpawnBlocker(const FVector& Center, const FVector& Extent, const FRotator& Rotation);
	void ClearBlockers();

	// ---- Input ------------------------------------------------------------------------
	void PressKey(const FKey& Key);
	void SendKey(const FKey& Key, bool bDown);

	// ---- Enemies ----------------------------------------------------------------------
	ANexusSecurityAIController* AIOf(const ANexusEnemyCharacter* Enemy) const;
	ENexusAIState StateOf(const ANexusEnemyCharacter* Enemy) const;
	FVector EyeOf(const ANexusEnemyCharacter* Enemy) const;
	void SetHeroVisibleToAI(bool bVisible);
	void SetSight(ANexusEnemyCharacter* Enemy, bool bEnabled);
	bool IsMidLeg(const ANexusEnemyCharacter* Enemy, float MinSecondsLeft, FVector& OutDir) const;
	int32 WaypointNear(const ANexusEnemyCharacter* Enemy, float Radius = 170.0f) const;
	FPatrolTrack MakeTrack(ANexusEnemyCharacter* Enemy) const;
	void UpdateTrack(FPatrolTrack& Track, float DeltaTime);
	FString DescribeTrack(const FPatrolTrack& Track) const;
	void UpdateMonitor();
	float EntryTime(ENexusAIState State, float After) const;
	float LastEntry(ENexusAIState State) const;
	float NextMarkAfter(float After, ENexusAIState& OutState) const;

	// ---- Reporting --------------------------------------------------------------------
	void Record(const FString& Line);
	void WriteResult(const TCHAR* Result);
	FString TallyText() const;
	void Shot(const FString& Name) const;

	bool bRunning = false;
	bool bFinished = false;
	bool bQuitWhenDone = false;
	bool bShots = false;
	bool bFailNow = false;

	TArray<FStep> Steps;
	int32 StepIndex = 0;
	bool bActed = false;
	float Clock = 0.0f;
	float AvgDelta = 1.0f / 30.0f;   // smoothed frame time, for measurements accurate to a frame
	float StepClock = 0.0f;
	FString ActionDetail;
	int32 Passed = 0;
	int32 Failures = 0;
	TArray<FString> Report;
	TMap<FString, FIntPoint> Tally;   // test id -> (passed, failed)
	FString ResultPath;
	FString LastResult = TEXT("RUNNING");
	double StartReal = 0.0;

	TArray<FQueuedKey> KeyQueue;
	FString InputRoute = TEXT("none yet");
	TArray<TWeakObjectPtr<AActor>> Blockers;

	// Fixtures
	TWeakObjectPtr<ANexusPowerNode> Station;
	TWeakObjectPtr<ANexusInfoTerminal> Terminal;
	TWeakObjectPtr<ANexusSecurityDrone> TestDrone;
	TWeakObjectPtr<ANexusSecurityDrone> OtherDrone;
	TArray<TWeakObjectPtr<ANexusEnemyCharacter>> Enemies;
	FVector HeroStart = FVector::ZeroVector;
	float HeroStartYaw = 0.0f;

	// Patrol tracking (T11)
	TArray<FPatrolTrack> Tracks;
	bool bTrackPatrols = false;
	FPatrolTrack StallTrack;
	bool bTrackStall = false;

	// State marks of the drone under test (T12/T13)
	TArray<FStateMark> Marks;
	ENexusAIState LastState = ENexusAIState::Idle;
	float MaxPursueSpeed = 0.0f;

	// Values shared by consecutive steps
	int32 CountBefore = 0;
	float Mark = 0.0f;
	float HPBefore = 0.0f;
	int32 ShotsBefore = 0;
	float ShotAt = -1.0f;
	bool bSideStepped = false;
	float SideStepAfter = 0.0f;
	FVector LastKnown = FVector::ZeroVector;
	float NearestToLastKnown = 0.0f;
	int32 WaypointAtPatrol = INDEX_NONE;
	int32 StuckBefore = 0;
	int32 IndexBefore = 0;
	FVector StallAt = FVector::ZeroVector;
	FVector WallAt = FVector::ZeroVector;
	float FirstAbortAt = -1.0f;
	FVector SpotAhead = FVector::ZeroVector;
	bool bSpotAhead = false;
	int32 ReachedAfterStall = INDEX_NONE;
	float ReachedAt = 0.0f;
	float StallSince = -1.0f;

	// Health pack (HEAL)
	/** Places the hero 3.5 m from an unused pack, facing it with open ground between, and hurts them to 30 % integrity */
	bool PrepareHealthPack(FString& Out);
	TWeakObjectPtr<ANexusHealthPickup> Pack;
	float PackGlowRest = 0.0f;
	float PackGlowPeak = 0.0f;
	float PackGlowDip = 0.0f;
	float HealedAt = -1.0f;
	float HealedBy = 0.0f;
	float SuitPeak = 0.0f;

	// Movement feel (T04, ADR-031): measured through the game's input route
	void ResetFeel();
	void HoldKey(const FKey& Key, float From, float To);
	bool FindRunway(float Length, FVector& OutSpot, float& OutYaw, FString& Out) const;
	FVector FeelSpot = FVector::ZeroVector;
	float FeelYaw = 0.0f;
	float FeelDownAt = -1.0f;
	float FeelUpAt = -1.0f;
	float FeelFirstMoveAt = -1.0f;
	float FeelReach90At = -1.0f;
	float FeelStopAt = -1.0f;
	float FeelTopSpeed = 0.0f;
	float FeelStartZ = 0.0f;
	float FeelMinZ = 0.0f;
	float FeelMaxZ = 0.0f;
	float FeelApex = 0.0f;
	float FeelLandAt = -1.0f;
	bool bFeelLeftGround = false;
	float FeelDashStartAt = -1.0f;
	float FeelDashEndAt = -1.0f;
	float FeelDashPeak = 0.0f;
	float FeelResumeSpeed = -1.0f;
	FVector FeelDashFrom = FVector::ZeroVector;
	FVector FeelDashTo = FVector::ZeroVector;
	FVector FeelWallFace = FVector::ZeroVector;
	TArray<FVector> FeelRecent;
	float FeelLookBefore = 1000.0f;
	float FeelLookAt = -1.0f;
	float FeelArmRest = 0.0f;
	float FeelArmExpected = 0.0f;
};
