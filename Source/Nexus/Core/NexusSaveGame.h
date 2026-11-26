// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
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
