// NEXUS: Beyond the Future

#include "NexusEncounterSubsystem.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/Controller.h"

UNexusEncounterSubsystem* UNexusEncounterSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UNexusEncounterSubsystem>() : nullptr;
}

void UNexusEncounterSubsystem::ReportState(const AController* Enemy, ENexusAIState State)
{
	if (Enemy)
	{
		States.Add(Enemy, State);
		Recompute();
	}
}

void UNexusEncounterSubsystem::Unregister(const AController* Enemy)
{
	States.Remove(Enemy);
	Recompute();
}

void UNexusEncounterSubsystem::Recompute()
{
	ENexusThreatLevel NewThreat = ENexusThreatLevel::None;
	for (auto It = States.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
			continue;
		}
		switch (It.Value())
		{
		case ENexusAIState::Alert:
		case ENexusAIState::Pursue:
		case ENexusAIState::Attack:
			NewThreat = ENexusThreatLevel::Detected;
			break;
		case ENexusAIState::Search:
			if (NewThreat == ENexusThreatLevel::None)
			{
				NewThreat = ENexusThreatLevel::Searching;
			}
			break;
		default:
			break;
		}
	}

	if (NewThreat != Threat)
	{
		Threat = NewThreat;
		OnThreatChanged.Broadcast(Threat);
	}
}
