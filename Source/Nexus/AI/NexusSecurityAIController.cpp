// NEXUS: Beyond the Future

#include "NexusSecurityAIController.h"
#include "NexusEnemyCharacter.h"
#include "NexusAIStateLogic.h"
#include "NexusEncounterSubsystem.h"
#include "NexusPatrolRoute.h"
#include "Nexus.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISense_Sight.h"
#include "Navigation/PathFollowingComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

static TAutoConsoleVariable<int32> CVarNexusAIDebug(
	TEXT("nexus.AI.Debug"), 0,
	TEXT("1 = draw NEXUS security AI state labels, targets and last known positions"),
	ECVF_Cheat);

ANexusSecurityAIController::ANexusSecurityAIController()
{
	PerceptionComponent = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("Perception"));
	SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
	SightConfig->SightRadius = 1800.0f;
	SightConfig->LoseSightRadius = 2300.0f;
	SightConfig->PeripheralVisionAngleDegrees = 55.0f;
	SightConfig->DetectionByAffiliation.bDetectEnemies = true;
	SightConfig->DetectionByAffiliation.bDetectNeutrals = true;
	SightConfig->DetectionByAffiliation.bDetectFriendlies = true;
	SightConfig->SetMaxAge(4.0f);
	PerceptionComponent->ConfigureSense(*SightConfig);
	PerceptionComponent->SetDominantSense(SightConfig->GetSenseImplementation());

	bSetControlRotationFromPawnOrientation = true;
}

ANexusEnemyCharacter* ANexusSecurityAIController::GetEnemy() const
{
	return Cast<ANexusEnemyCharacter>(GetPawn());
}

void ANexusSecurityAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	ANexusEnemyCharacter* Enemy = GetEnemy();
	if (!Enemy)
	{
		UE_LOG(LogNexusAI, Warning, TEXT("%s possessed a non-NEXUS pawn %s"), *GetName(), *GetNameSafe(InPawn));
		return;
	}

	// Per-unit senses
	SightConfig->SightRadius = Enemy->GetSightRadius();
	SightConfig->LoseSightRadius = Enemy->GetLoseSightRadius();
	SightConfig->PeripheralVisionAngleDegrees = Enemy->GetSightHalfAngle();
	PerceptionComponent->ConfigureSense(*SightConfig);
	PerceptionComponent->OnTargetPerceptionUpdated.AddUniqueDynamic(this, &ANexusSecurityAIController::HandlePerception);

	HomeLocation = Enemy->GetActorLocation();
	if (const ANexusPatrolRoute* Route = Enemy->GetPatrolRoute(); Route && Route->NumPoints() > 0)
	{
		PatrolIndex = FMath::Max(0, Route->FindNearestIndex(HomeLocation));
	}

	// Start idle; the first update (after the NavMesh is registered) moves calm units into Patrol
	EnterState(ENexusAIState::Idle);
	GetWorldTimerManager().SetTimer(UpdateTimer, this, &ANexusSecurityAIController::UpdateAI, UpdateInterval, true, 0.5f + FMath::FRandRange(0.0f, UpdateInterval));
}

void ANexusSecurityAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(UpdateTimer);
	Super::OnUnPossess();
}

void ANexusSecurityAIController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UNexusEncounterSubsystem* Encounters = UNexusEncounterSubsystem::Get(this))
	{
		Encounters->Unregister(this);
	}
	GetWorldTimerManager().ClearTimer(UpdateTimer);
	Super::EndPlay(EndPlayReason);
}

void ANexusSecurityAIController::HandlePerception(AActor* Actor, FAIStimulus Stimulus)
{
	if (!Actor || !Actor->ActorHasTag(TEXT("Player")))
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (Stimulus.WasSuccessfullySensed())
	{
		SetTarget(Actor);
		bTargetVisible = true;
		LastSeenTime = Now;
		LastKnownLocation = Actor->GetActorLocation();
	}
	else if (Target.Get() == Actor)
	{
		bTargetVisible = false;
		LastKnownLocation = Stimulus.StimulusLocation;
	}
}

void ANexusSecurityAIController::NotifyDamagedBy(AActor* Attacker)
{
	const ANexusEnemyCharacter* Enemy = GetEnemy();
	if (!Attacker || !Enemy || Enemy->IsDead())
	{
		return;
	}
	SetTarget(Attacker);
	LastSeenTime = GetWorld()->GetTimeSeconds();
	LastKnownLocation = Attacker->GetActorLocation();
	bTargetVisible = HasLineOfSightToTarget();

	if (State == ENexusAIState::Idle || State == ENexusAIState::Patrol || State == ENexusAIState::Return || State == ENexusAIState::Search)
	{
		LastAwareTime = GetWorld()->GetTimeSeconds(); // short telegraph: it already knows where you are
		EnterState(ENexusAIState::Alert);
	}
}

void ANexusSecurityAIController::NotifyPawnDied()
{
	EnterState(ENexusAIState::Dead);
	GetWorldTimerManager().ClearTimer(UpdateTimer);
	if (PerceptionComponent)
	{
		PerceptionComponent->SetSenseEnabled(UAISense_Sight::StaticClass(), false);
	}
}

void ANexusSecurityAIController::DebugForceState(ENexusAIState NewState)
{
	EnterState(NewState);
}

void ANexusSecurityAIController::SetTarget(AActor* NewTarget)
{
	Target = NewTarget;
}

bool ANexusSecurityAIController::HasLineOfSightToTarget() const
{
	const APawn* MyPawn = GetPawn();
	const AActor* TargetActor = Target.Get();
	if (!MyPawn || !TargetActor)
	{
		return false;
	}
	FVector Eye;
	FRotator EyeRot;
	MyPawn->GetActorEyesViewPoint(Eye, EyeRot);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NexusAILOS), false, MyPawn);
	const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, Eye, TargetActor->GetActorLocation(), ECC_Visibility, Params);
	return !bBlocked || Hit.GetActor() == TargetActor;
}

void ANexusSecurityAIController::UpdateAI()
{
	ANexusEnemyCharacter* Enemy = GetEnemy();
	if (!Enemy)
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	TimeInState += UpdateInterval;

	// Target validity (destroyed on death/respawn, hidden during the ending)
	AActor* TargetActor = Target.Get();
	if (TargetActor && (TargetActor->IsHidden() || TargetActor->IsActorBeingDestroyed()))
	{
		Target = nullptr;
		TargetActor = nullptr;
		bTargetVisible = false;
	}
	if (TargetActor && bTargetVisible)
	{
		LastSeenTime = Now;
		LastKnownLocation = TargetActor->GetActorLocation();
		LastAwareTime = Now;
	}

	CheckStuck(UpdateInterval);

	FNexusAIDecisionInput In;
	In.Current = State;
	In.TimeInState = TimeInState;
	In.bHasTarget = TargetActor != nullptr;
	In.bTargetVisible = TargetActor && bTargetVisible;
	In.TimeSinceTargetSeen = Now - LastSeenTime;
	In.DistanceToTarget = TargetActor ? FVector::Dist(Enemy->GetActorLocation(), TargetActor->GetActorLocation()) : 100000.0f;
	In.DistanceFromHome = FVector::Dist2D(Enemy->GetActorLocation(), HomeLocation);
	In.bAttackInProgress = Enemy->IsAttacking();
	In.bAttackReady = Enemy->IsAttackReady();
	In.bReachedDestination = bReachedDestination;
	In.bMoveFailed = bMoveFailed;
	In.bRecentlyAware = (Now - LastAwareTime) < 12.0f && State != ENexusAIState::Patrol && State != ENexusAIState::Idle;
	In.bIsDead = Enemy->IsDead();
	In.bHasPatrolRoute = Enemy->GetPatrolRoute() && Enemy->GetPatrolRoute()->NumPoints() > 0;

	const ENexusAIState Next = NexusDecideNextAIState(In, Enemy->GetAITuning());
	if (Next != State)
	{
		EnterState(Next);
	}
	UpdateState(UpdateInterval);

	if (CVarNexusAIDebug.GetValueOnGameThread() > 0)
	{
		DrawDebug();
	}
}

void ANexusSecurityAIController::EnterState(ENexusAIState NewState)
{
	ANexusEnemyCharacter* Enemy = GetEnemy();
	const ENexusAIState Old = State;
	State = NewState;
	TimeInState = 0.0f;
	bReachedDestination = false;
	bMoveFailed = false;
	StuckTime = 0.0f;
	RepathTimer = 0.0f;
	LookAroundTimer = 0.0f;

	UE_LOG(LogNexusAI, Log, TEXT("%s: %s -> %s"), *GetNameSafe(Enemy), NexusAIStateName(Old), NexusAIStateName(NewState));

	if (!Enemy)
	{
		return;
	}

	UCharacterMovementComponent* Move = Enemy->GetCharacterMovement();
	auto FaceTarget = [this, Move](bool bFace)
	{
		if (Move)
		{
			Move->bOrientRotationToMovement = !bFace;
			Move->bUseControllerDesiredRotation = bFace;
		}
		if (bFace && Target.IsValid())
		{
			SetFocus(Target.Get());
		}
		else
		{
			ClearFocus(EAIFocusPriority::Gameplay);
		}
	};

	switch (NewState)
	{
	case ENexusAIState::Idle:
		StopMovement();
		FaceTarget(false);
		if (Move) { Move->MaxWalkSpeed = Enemy->GetPatrolSpeed(); }
		break;

	case ENexusAIState::Patrol:
		FaceTarget(false);
		if (Move) { Move->MaxWalkSpeed = Enemy->GetPatrolSpeed(); }
		PatrolWaitRemaining = 0.0f;
		MoveToNextPatrolPoint();
		break;

	case ENexusAIState::Alert:
		StopMovement();
		bMoveActive = false;
		FaceTarget(true);
		break;

	case ENexusAIState::Pursue:
		FaceTarget(true);
		if (Move) { Move->MaxWalkSpeed = Enemy->GetChaseSpeed(); }
		IssueMoveToTarget();
		break;

	case ENexusAIState::Attack:
		StopMovement();
		bMoveActive = false;
		FaceTarget(true);
		Enemy->StartAttack(Target.Get());
		break;

	case ENexusAIState::Search:
		FaceTarget(false);
		if (Move) { Move->MaxWalkSpeed = Enemy->GetPatrolSpeed() * 1.3f; }
		IssueMove(LastKnownLocation, 80.0f);
		break;

	case ENexusAIState::Return:
	{
		FaceTarget(false);
		if (Move) { Move->MaxWalkSpeed = Enemy->GetPatrolSpeed(); }
		FVector Destination = HomeLocation;
		if (const ANexusPatrolRoute* Route = Enemy->GetPatrolRoute(); Route && Route->NumPoints() > 0)
		{
			PatrolIndex = FMath::Max(0, Route->FindNearestIndex(Enemy->GetActorLocation()));
			Destination = Route->GetPoint(PatrolIndex);
		}
		IssueMove(Destination, 100.0f);
		break;
	}

	case ENexusAIState::Dead:
		StopMovement();
		bMoveActive = false;
		ClearFocus(EAIFocusPriority::Gameplay);
		break;
	}

	Enemy->OnAIStateChanged(NewState);

	if (UNexusEncounterSubsystem* Encounters = UNexusEncounterSubsystem::Get(this))
	{
		if (NewState == ENexusAIState::Dead)
		{
			Encounters->Unregister(this);
		}
		else
		{
			Encounters->ReportState(this, NewState);
		}
	}
}

void ANexusSecurityAIController::UpdateState(float DeltaSeconds)
{
	ANexusEnemyCharacter* Enemy = GetEnemy();
	if (!Enemy)
	{
		return;
	}

	switch (State)
	{
	case ENexusAIState::Patrol:
		if (bReachedDestination)
		{
			if (PatrolWaitRemaining <= 0.0f)
			{
				const ANexusPatrolRoute* Route = Enemy->GetPatrolRoute();
				PatrolWaitRemaining = Route ? Route->WaitTime : 1.5f;
			}
			PatrolWaitRemaining -= DeltaSeconds;
			if (PatrolWaitRemaining <= 0.0f)
			{
				++PatrolIndex;
				MoveToNextPatrolPoint();
			}
		}
		else if (bMoveFailed)
		{
			// Skip an unreachable waypoint instead of getting stuck on it
			UE_LOG(LogNexusAI, Warning, TEXT("%s: patrol point %d unreachable, skipping"), *Enemy->GetName(), PatrolIndex);
			++PatrolIndex;
			MoveToNextPatrolPoint();
		}
		break;

	case ENexusAIState::Pursue:
		RepathTimer -= DeltaSeconds;
		if (!bMoveActive && RepathTimer <= 0.0f)
		{
			IssueMoveToTarget();
			RepathTimer = 0.5f;
		}
		break;

	case ENexusAIState::Search:
		if (bReachedDestination)
		{
			// Look around the last known position
			LookAroundTimer -= DeltaSeconds;
			if (LookAroundTimer <= 0.0f)
			{
				LookAroundTimer = 1.2f;
				const float Yaw = FMath::FRandRange(-150.0f, 150.0f);
				const FVector Dir = FRotator(0.0f, Enemy->GetActorRotation().Yaw + Yaw, 0.0f).Vector();
				SetFocalPoint(Enemy->GetActorLocation() + Dir * 500.0f);
				if (UCharacterMovementComponent* Move = Enemy->GetCharacterMovement())
				{
					Move->bOrientRotationToMovement = false;
					Move->bUseControllerDesiredRotation = true;
				}
			}
		}
		break;

	case ENexusAIState::Idle:
		// Guards without a route slowly scan their surroundings
		LookAroundTimer -= DeltaSeconds;
		if (LookAroundTimer <= 0.0f)
		{
			LookAroundTimer = 3.0f;
			const FVector Dir = FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f).Vector();
			SetFocalPoint(Enemy->GetActorLocation() + Dir * 500.0f);
			if (UCharacterMovementComponent* Move = Enemy->GetCharacterMovement())
			{
				Move->bOrientRotationToMovement = false;
				Move->bUseControllerDesiredRotation = true;
			}
		}
		break;

	default:
		break;
	}
}

void ANexusSecurityAIController::MoveToNextPatrolPoint()
{
	const ANexusEnemyCharacter* Enemy = GetEnemy();
	const ANexusPatrolRoute* Route = Enemy ? Enemy->GetPatrolRoute() : nullptr;
	if (!Route || Route->NumPoints() == 0)
	{
		return;
	}
	PatrolWaitRemaining = 0.0f;
	IssueMove(Route->GetPoint(PatrolIndex), 60.0f);
}

void ANexusSecurityAIController::IssueMove(const FVector& Destination, float AcceptanceRadius)
{
	bReachedDestination = false;
	bMoveFailed = false;
	StuckTime = 0.0f;

	const EPathFollowingRequestResult::Type Result = MoveToLocation(Destination, AcceptanceRadius, true, true, /*bProjectDestinationToNavigation*/ true, true, nullptr, true);
	switch (Result)
	{
	case EPathFollowingRequestResult::AlreadyAtGoal:
		bReachedDestination = true;
		bMoveActive = false;
		break;
	case EPathFollowingRequestResult::Failed:
		bMoveFailed = true;
		bMoveActive = false;
		UE_LOG(LogNexusAI, Warning, TEXT("%s: no path to %s (missing NavMesh?)"), *GetNameSafe(GetPawn()), *Destination.ToCompactString());
		break;
	default:
		bMoveActive = true;
		break;
	}
}

void ANexusSecurityAIController::IssueMoveToTarget()
{
	const ANexusEnemyCharacter* Enemy = GetEnemy();
	AActor* TargetActor = Target.Get();
	if (!Enemy || !TargetActor)
	{
		return;
	}
	bReachedDestination = false;
	bMoveFailed = false;
	const float Acceptance = FMath::Max(50.0f, Enemy->GetAITuning().AttackRange * 0.6f);
	const EPathFollowingRequestResult::Type Result = MoveToActor(TargetActor, Acceptance, true, true, false, nullptr, true);
	bMoveActive = (Result == EPathFollowingRequestResult::RequestSuccessful);
	bMoveFailed = (Result == EPathFollowingRequestResult::Failed);
	bReachedDestination = (Result == EPathFollowingRequestResult::AlreadyAtGoal);
}

void ANexusSecurityAIController::OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	Super::OnMoveCompleted(RequestID, Result);
	bMoveActive = false;
	if (Result.IsSuccess())
	{
		bReachedDestination = true;
	}
	else if (!Result.HasFlag(FPathFollowingResultFlags::NewRequest) && !Result.HasFlag(FPathFollowingResultFlags::ForcedScript)
		&& !Result.HasFlag(FPathFollowingResultFlags::UserAbort) && !Result.HasFlag(FPathFollowingResultFlags::OwnerFinished))
	{
		bMoveFailed = true;
	}
}

void ANexusSecurityAIController::CheckStuck(float DeltaSeconds)
{
	const APawn* MyPawn = GetPawn();
	if (!MyPawn || !bMoveActive || GetMoveStatus() != EPathFollowingStatus::Moving)
	{
		StuckTime = 0.0f;
		return;
	}
	if (MyPawn->GetVelocity().Size2D() < 15.0f)
	{
		StuckTime += DeltaSeconds;
		if (StuckTime > 2.5f)
		{
			UE_LOG(LogNexusAI, Warning, TEXT("%s: stuck for %.1fs in %s, aborting move"), *MyPawn->GetName(), StuckTime, NexusAIStateName(State));
			StopMovement();
			bMoveActive = false;
			bMoveFailed = true;
			StuckTime = 0.0f;
		}
	}
	else
	{
		StuckTime = 0.0f;
	}
}

void ANexusSecurityAIController::DrawDebug() const
{
	const APawn* MyPawn = GetPawn();
	if (!MyPawn)
	{
		return;
	}
	FColor Color = FColor::Green;
	switch (State)
	{
	case ENexusAIState::Alert:  Color = FColor::Yellow; break;
	case ENexusAIState::Pursue:
	case ENexusAIState::Attack: Color = FColor::Red; break;
	case ENexusAIState::Search: Color = FColor::Orange; break;
	case ENexusAIState::Return: Color = FColor::Cyan; break;
	case ENexusAIState::Dead:   Color = FColor::Black; break;
	default: break;
	}
	const FString Label = FString::Printf(TEXT("%s  %.1fs%s"), NexusAIStateName(State), TimeInState, bTargetVisible ? TEXT("  [SEES]") : TEXT(""));
	DrawDebugString(GetWorld(), MyPawn->GetActorLocation() + FVector(0, 0, 210), Label, nullptr, Color, UpdateInterval * 1.5f, true, 1.3f);
	if (State == ENexusAIState::Search || State == ENexusAIState::Pursue)
	{
		DrawDebugSphere(GetWorld(), LastKnownLocation, 40.0f, 8, FColor::Orange, false, UpdateInterval * 1.5f);
	}
}
