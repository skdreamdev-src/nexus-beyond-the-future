// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "NexusSaveGame.h"
#include "NexusGameInstance.generated.h"

class UNexusGameData;

/**
 *  Owns persistent settings and level flow (menu <-> mission).
 *  Settings are loaded on Init, applied immediately, and saved when changed.
 */
UCLASS()
class UNexusGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:

	virtual void Init() override;

	static UNexusGameInstance* Get(const UObject* WorldContextObject);

	// ---- Flow ---------------------------------------------------------------

	UFUNCTION(BlueprintCallable, Category="NEXUS|Flow")
	void StartMission();

	UFUNCTION(BlueprintCallable, Category="NEXUS|Flow")
	void ReturnToMainMenu();

	UFUNCTION(BlueprintCallable, Category="NEXUS|Flow")
	void QuitToDesktop();

	// ---- Settings -----------------------------------------------------------

	const FNexusPlayerSettings& GetPlayerSettings() const { return PlayerSettings; }

	/** Stores, applies and saves new settings */
	void SetPlayerSettings(const FNexusPlayerSettings& NewSettings);

	/** 0 = Low .. 3 = Epic */
	int32 GetGraphicsQuality() const;
	void SetGraphicsQuality(int32 Level);

	bool IsFullscreen() const;
	void SetFullscreen(bool bFullscreen);

	/** Applies volume to the active audio device (called on Init and on every map load) */
	void ApplyAudioSettings() const;

	/** Save slot that holds FNexusPlayerSettings (read back by the UI flow QA to confirm a change was saved) */
	static const FString& GetSettingsSlot() { return SettingsSlot; }

private:

	void LoadPlayerSettings();
	void SavePlayerSettings() const;
	void HandlePostLoadMap(UWorld* LoadedWorld);
	void HandlePreLoadMap(const FString& MapName);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& Error);

public:
	/**
	 *  Boot trace for packaged-build QA (-NexusTrace, -NexusAutopilot or -NexusUIFlow=): timestamped lines in
	 *  Saved/Autopilot/BootTrace.txt, because Shipping builds write no log. Records the command line, every map
	 *  load and travel failure, and who asked for a map change.
	 */
	void Trace(const FString& Line) const;

private:
	bool bTrace = false;
	FString TracePath;

	UPROPERTY()
	FNexusPlayerSettings PlayerSettings;

	/** Strong reference so the data asset is never garbage-collected mid-session */
	UPROPERTY()
	TObjectPtr<UNexusGameData> GameData;

	static const FString SettingsSlot;
};
