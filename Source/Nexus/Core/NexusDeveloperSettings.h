// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "NexusTypes.h"
#include "NexusDeveloperSettings.generated.h"

class UNexusGameData;
class ACharacter;
class UWorld;

/**
 *  Project-wide NEXUS settings (Project Settings > Game > NEXUS, stored in DefaultGame.ini).
 *  The only place that names the game data asset, the hero class and the maps.
 */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="NEXUS"))
class UNexusDeveloperSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	UPROPERTY(Config, EditAnywhere, Category="Data")
	TSoftObjectPtr<UNexusGameData> GameData;

	UPROPERTY(Config, EditAnywhere, Category="Classes")
	TSoftClassPtr<ACharacter> HeroClass;

	UPROPERTY(Config, EditAnywhere, Category="Maps")
	TSoftObjectPtr<UWorld> MainMenuMap;

	/** Single-map fallback: used as the only level when CampaignLevels is empty */
	UPROPERTY(Config, EditAnywhere, Category="Maps")
	TSoftObjectPtr<UWorld> GameplayMap;

	/** The campaign in play order (ADR-024). Each level's gateway leads to the next; the last one ends the game. */
	UPROPERTY(Config, EditAnywhere, Category="Maps")
	TArray<FNexusCampaignLevel> CampaignLevels;

	virtual FName GetCategoryName() const override { return TEXT("Game"); }
};
