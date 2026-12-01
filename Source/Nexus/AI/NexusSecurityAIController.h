// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "NexusTypes.h"
#include "NexusSecurityAIController.generated.h"

class UAIPerceptionComponent;
class UAISenseConfig_Sight;
class ANexusEnemyCharacter;

/**
 *  Shared AI controller for every NEXUS security unit (ADR-006).
 *  Runs the state machine from NexusAIStateLogic on a 10 Hz timer, drives NavMesh movement,
 *  and recovers from path failures/stuck movement. Enable on-screen state labels with
 *  the console variable "nexus.AI.Debug 1".
 */
UCLASS()
class ANexusSecurityAIController : public AAIController
{
	GENERATED_BODY()

public:

	ANexusSecurityAIController();

	UFUNCTION(BlueprintPure, Category="AI")
	ENexusAIState GetAIState() const { return State; }

	/** Damage or an incoming attack reveals the attacker immediately */
	void NotifyDamagedBy(AActor* Attacker);

	/** Called by the pawn when it is destroyed in combat */
	void NotifyPawnDied();

	/** Forces a state (tests/debug). Runs enter logic. */
	void DebugForceState(ENexusAIState NewState);

	/** Read-only state for the gameplay QA (ADR-023): the waypoint it heads for, and how often a stalled move was aborted */
	int32 GetPatrolIndex() const { return PatrolIndex; }
	int32 GetStuckAborts() const { return StuckAborts; }
	bool IsTargetVisible() const { return bTargetVisible && Target.IsValid(); }
	FVector GetLastKnownLocation() const { return LastKnownLocation; }

protected:

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result) override;

	UFUNCTION()
	void HandlePerception(AActor* Actor, FAIStimulus Stimulus);

	UPROPERTY(VisibleAnywhere, Category="AI")
	TObjectPtr<UAISenseConfig_Sight> SightConfig;

private:
	/** Sight radius, lose-sight radius and angle from the unit, which follow the difficulty (ADR-032) */
	void ApplySightConfig();
	FDelegateHandle DifficultyHandle;

	void UpdateAI();
	void EnterState(ENexusAIState NewState);
	void UpdateState(float DeltaSeconds);
	void SetTarget(AActor* NewTarget);
	bool HasLineOfSightToTarget() const;

	void IssueMove(const FVector& Destination, float AcceptanceRadius);
	void IssueMoveToTarget();
	void MoveToNextPatrolPoint();
	void CheckStuck(float DeltaSeconds);
	void DrawDebug() const;
	/** Leash distance: from the nearest stretch of the unit's patrol route, or from its spawn point without a route */
	float DistanceFromPatrolArea(const ANexusEnemyCharacter* Enemy) const;

	ANexusEnemyCharacter* GetEnemy() const;

	ENexusAIState State = ENexusAIState::Idle;
	float TimeInState = 0.0f;

	TWeakObjectPtr<AActor> Target;
	/** What the AI acts on: the sight sense, or a recent hit while the attacker is in line of sight (see RevealUntil) */
	bool bTargetVisible = false;
	/** The sight sense's own state for Target (its events report changes only) */
	bool bSensedVisible = false;
	/** A hit reveals the attacker until this time (game seconds), as long as nothing blocks the line of sight */
	float RevealUntil = -1000.0f;
	float LastSeenTime = -1000.0f;
	float LastAwareTime = -1000.0f;
	/** Set when Alert begins: a re-acquire (from Search or Return within 12 s) or a hit uses the short telegraph */
	bool bShortTelegraph = false;
	/** The actor LastAwareTime refers to: a re-acquire only counts for the same actor (not a respawned player) */
	TWeakObjectPtr<AActor> AwareOf;
	FVector LastKnownLocation = FVector::ZeroVector;

	FVector HomeLocation = FVector::ZeroVector;
	int32 PatrolIndex = 0;
	float PatrolWaitRemaining = 0.0f;

	bool bReachedDestination = false;
	bool bMoveFailed = false;
	bool bMoveActive = false;
	float StuckTime = 0.0f;
	int32 StuckAborts = 0;
	float RepathTimer = 0.0f;
	float LookAroundTimer = 0.0f;

	FTimerHandle UpdateTimer;
	static constexpr float UpdateInterval = 0.1f;
};
