// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "NexusTypes.h"

/** Everything the security AI knows when deciding its next state. Filled by the controller each update. */
struct FNexusAIDecisionInput
{
	ENexusAIState Current = ENexusAIState::Idle;
	float TimeInState = 0.0f;

	bool bHasTarget = false;
	bool bTargetVisible = false;
	float TimeSinceTargetSeen = 1000.0f;
	float DistanceToTarget = 100000.0f;

	/** Distance of the enemy from its patrol area: the nearest stretch of its route, or its spawn point without one */
	float DistanceFromHome = 0.0f;

	bool bAttackInProgress = false;
	bool bAttackReady = true;

	/** Movement for the current state finished (reached) or failed (no path / stuck) */
	bool bReachedDestination = false;
	bool bMoveFailed = false;

	/** Recently aware of the player (re-acquiring after a search uses a shorter alert) */
	bool bRecentlyAware = false;

	bool bIsDead = false;
	bool bHasPatrolRoute = false;
};

/** A Return sent by the leash ignores sightings until the unit is back within this fraction of its leash radius */
constexpr float NexusReturnReacquireFraction = 0.8f;

/** Tunable timings and distances */
struct FNexusAITuning
{
	float AlertDuration = 0.9f;
	float ReacquireAlertDuration = 0.35f;
	float LoseTargetGrace = 1.5f;
	float SearchDuration = 6.0f;
	float AttackRange = 200.0f;
	float LeashRadius = 3500.0f;
};

/**
 *  Pure state-transition function for the shared security AI (ADR-006).
 *  Kept free of engine objects so it can be unit tested (see Tests/NexusAILogicTests.cpp).
 *
 *  Idle/Patrol --see--> Alert --(still visible after telegraph)--> Pursue --in range--> Attack
 *  Alert --(lost during telegraph)--> Search ; Pursue --(lost > grace / path failed)--> Search
 *  Search --(timeout / path failed)--> Return --(arrived / failed)--> Patrol (or Idle)
 *  Any state --> Dead when killed. Leash: Pursue too far from home (the unit's patrol route, or its spawn point without one)
 *  --> Return; a Return ignores sightings until the unit is back within 80 % of the leash.
 */
ENexusAIState NexusDecideNextAIState(const FNexusAIDecisionInput& In, const FNexusAITuning& Tuning);

/** Readable name for logs and debug drawing */
const TCHAR* NexusAIStateName(ENexusAIState State);
