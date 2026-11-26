// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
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

	UPROPERTY(Config, EditAnywhere, Category="Maps")
	TSoftObjectPtr<UWorld> GameplayMap;

	virtual FName GetCategoryName() const override { return TEXT("Game"); }
};
