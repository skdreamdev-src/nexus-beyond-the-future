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

	ANexusEnemyCharacter* GetEnemy() const;

	ENexusAIState State = ENexusAIState::Idle;
	float TimeInState = 0.0f;

	TWeakObjectPtr<AActor> Target;
	bool bTargetVisible = false;
	float LastSeenTime = -1000.0f;
	float LastAwareTime = -1000.0f;
	FVector LastKnownLocation = FVector::ZeroVector;

	FVector HomeLocation = FVector::ZeroVector;
	int32 PatrolIndex = 0;
	float PatrolWaitRemaining = 0.0f;

	bool bReachedDestination = false;
	bool bMoveFailed = false;
	bool bMoveActive = false;
	float StuckTime = 0.0f;
	float RepathTimer = 0.0f;
	float LookAroundTimer = 0.0f;

	FTimerHandle UpdateTimer;
	static constexpr float UpdateInterval = 0.1f;
};
