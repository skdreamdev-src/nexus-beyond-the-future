// NEXUS: Beyond the Future

#include "NexusAIStateLogic.h"

ENexusAIState NexusDecideNextAIState(const FNexusAIDecisionInput& In, const FNexusAITuning& Tuning)
{
	if (In.bIsDead)
	{
		return ENexusAIState::Dead;
	}

	const ENexusAIState Calm = In.bHasPatrolRoute ? ENexusAIState::Patrol : ENexusAIState::Idle;

	switch (In.Current)
	{
	case ENexusAIState::Idle:
	case ENexusAIState::Patrol:
		if (In.bTargetVisible)
		{
			return ENexusAIState::Alert;
		}
		return Calm;

	case ENexusAIState::Alert:
	{
		const float Telegraph = In.bRecentlyAware ? Tuning.ReacquireAlertDuration : Tuning.AlertDuration;
		if (In.TimeInState < Telegraph)
		{
			return ENexusAIState::Alert;
		}
		if (!In.bHasTarget)
		{
			return ENexusAIState::Return;
		}
		return In.bTargetVisible ? ENexusAIState::Pursue : ENexusAIState::Search;
	}

	case ENexusAIState::Pursue:
		if (!In.bHasTarget)
		{
			return ENexusAIState::Return;
		}
		if (In.DistanceFromHome > Tuning.LeashRadius)
		{
			return ENexusAIState::Return;
		}
		if (In.bTargetVisible && In.DistanceToTarget <= Tuning.AttackRange && In.bAttackReady)
		{
			return ENexusAIState::Attack;
		}
		if (!In.bTargetVisible && In.TimeSinceTargetSeen > Tuning.LoseTargetGrace)
		{
			return ENexusAIState::Search;
		}
		if (In.bMoveFailed && !In.bTargetVisible)
		{
			return ENexusAIState::Search;
		}
		return ENexusAIState::Pursue;

	case ENexusAIState::Attack:
		if (In.bAttackInProgress)
		{
			return ENexusAIState::Attack;
		}
		return In.bHasTarget ? ENexusAIState::Pursue : ENexusAIState::Return;

	case ENexusAIState::Search:
		if (In.bTargetVisible)
		{
			return ENexusAIState::Alert;
		}
		if (In.TimeInState >= Tuning.SearchDuration || In.bMoveFailed)
		{
			return ENexusAIState::Return;
		}
		return ENexusAIState::Search;

	case ENexusAIState::Return:
		// Sent back by the leash, a unit ignores the player until it is well inside its area again: otherwise a sighting at
		// the leash edge bounces it between Return, Alert and Pursue
		if (In.bTargetVisible && In.DistanceFromHome <= Tuning.LeashRadius * NexusReturnReacquireFraction)
		{
			return ENexusAIState::Alert;
		}
		if (In.bReachedDestination || In.bMoveFailed)
		{
			return Calm;
		}
		return ENexusAIState::Return;

	case ENexusAIState::Dead:
	default:
		return ENexusAIState::Dead;
	}
}

const TCHAR* NexusAIStateName(ENexusAIState State)
{
	switch (State)
	{
	case ENexusAIState::Idle:    return TEXT("IDLE");
	case ENexusAIState::Patrol:  return TEXT("PATROL");
	case ENexusAIState::Alert:   return TEXT("ALERT");
	case ENexusAIState::Pursue:  return TEXT("PURSUE");
	case ENexusAIState::Attack:  return TEXT("ATTACK");
	case ENexusAIState::Search:  return TEXT("SEARCH");
	case ENexusAIState::Return:  return TEXT("RETURN");
	case ENexusAIState::Dead:    return TEXT("DEAD");
	default:                     return TEXT("?");
	}
}
