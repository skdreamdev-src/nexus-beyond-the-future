// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "NexusTypes.h"
#include "NexusSaveGame.generated.h"

/** Player-facing settings persisted between sessions (graphics/window mode live in GameUserSettings) */
USTRUCT(BlueprintType)
struct FNexusPlayerSettings
{
	GENERATED_BODY()

	/** 0..1 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category="Settings")
	float MasterVolume = 0.8f;

	/** Look sensitivity multiplier */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category="Settings")
	float LookSensitivity = 1.0f;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category="Settings")
	bool bInvertLookY = false;

	/** Gamepad rumble (damage, death, node online, gateway unlock), all sent through UNexusGameInstance::PlayRumble.
	 *  Saves from before it load as on, the game as it was */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category="Settings")
	bool bVibration = true;

	/** ADR-032. Saves from before it load as Medium, the game as it was tuned */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category="Settings")
	ENexusDifficulty Difficulty = ENexusDifficulty::Medium;
};

/**
 *  Campaign progress (ADR-024), in its own slot: SavePlayerSettings writes a fresh UNexusSaveGame on every settings
 *  change, so progress kept there would be erased.
 */
UCLASS()
class UNexusProgressSave : public USaveGame
{
	GENERATED_BODY()

public:

	/** Highest level index the player may start from the sector select (0 = only the first) */
	UPROPERTY(SaveGame)
	int32 HighestUnlocked = 0;

	/** Level CONTINUE opens: the one after the last level completed, or the last level started */
	UPROPERTY(SaveGame)
	int32 ContinueLevel = 0;

	/** Best completion time per level index on Medium, in seconds (0 = never completed). Saves from before ADR-032 kept
	 *  one list, played on Medium tuning, so it is Medium's */
	UPROPERTY(SaveGame)
	TArray<float> BestTimes;

	/** The same on Easy and on Hard (ADR-032): a best time only compares runs on the same difficulty */
	UPROPERTY(SaveGame)
	TArray<float> BestTimesEasy;

	UPROPERTY(SaveGame)
	TArray<float> BestTimesHard;

	/** The final level has been completed at least once */
	UPROPERTY(SaveGame)
	bool bCampaignComplete = false;

	UPROPERTY(SaveGame)
	int32 SaveVersion = 1;
};

UCLASS()
class UNexusSaveGame : public USaveGame
{
	GENERATED_BODY()

public:

	UPROPERTY(SaveGame)
	FNexusPlayerSettings Settings;

	/** Version for future migrations */
	UPROPERTY(SaveGame)
	int32 SaveVersion = 1;
};
