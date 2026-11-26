// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "NexusTypes.h"
#include "NexusEncounterSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNexusThreatChanged, ENexusThreatLevel, NewLevel);

/**
 *  Aggregates enemy AI states into one threat level for the HUD ("DETECTED" / "SEARCHING"),
 *  so the player always understands whether security is aware of them.
 */
UCLASS()
class UNexusEncounterSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	static UNexusEncounterSubsystem* Get(const UObject* WorldContextObject);

	void ReportState(const AController* Enemy, ENexusAIState State);
	void Unregister(const AController* Enemy);

	UFUNCTION(BlueprintPure, Category="Encounter")
	ENexusThreatLevel GetThreatLevel() const { return Threat; }

	UPROPERTY(BlueprintAssignable, Category="Encounter")
	FOnNexusThreatChanged OnThreatChanged;

private:

	void Recompute();

	TMap<TWeakObjectPtr<const AController>, ENexusAIState> States;
	ENexusThreatLevel Threat = ENexusThreatLevel::None;
};
