// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "NexusSaveGame.h"
#include "NexusTypes.h"
#include "NexusGameInstance.generated.h"

class UNexusGameData;
class FViewport;

DECLARE_MULTICAST_DELEGATE_OneParam(FNexusOnDifficultyChanged, ENexusDifficulty);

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

	/** NEW GAME: the first level (or -NexusStartLevel=N, 1-based, for QA runs), with fresh run totals */
	UFUNCTION(BlueprintCallable, Category="NEXUS|Flow")
	void StartMission();

	/** Sector select: starts level Index (0-based) with fresh run totals. Ignores locked levels. */
	UFUNCTION(BlueprintCallable, Category="NEXUS|Flow")
	void StartLevel(int32 Index);

	/** CONTINUE: the saved continue level, keeping no run totals from earlier sessions */
	UFUNCTION(BlueprintCallable, Category="NEXUS|Flow")
	void ContinueCampaign();

	/** RESTART SECTOR / REPLAY SECTOR: reloads the current level; its earlier attempt is not counted */
	UFUNCTION(BlueprintCallable, Category="NEXUS|Flow")
	void RestartLevel();

	/** NEXT SECTOR: opens the level after the current one */
	UFUNCTION(BlueprintCallable, Category="NEXUS|Flow")
	void AdvanceToNextLevel();

	UFUNCTION(BlueprintCallable, Category="NEXUS|Flow")
	void ReturnToMainMenu();

	UFUNCTION(BlueprintCallable, Category="NEXUS|Flow")
	void QuitToDesktop();

	// ---- Campaign (ADR-024) --------------------------------------------------

	/** The campaign from Project Settings, or a one-level list made from GameplayMap */
	const TArray<FNexusCampaignLevel>& GetLevels() const { return Levels; }
	int32 GetLevelCount() const { return Levels.Num(); }

	/** Index of the level being played, from the loaded map's name (INDEX_NONE in the menu or a map outside the campaign) */
	int32 GetCurrentLevelIndex() const { return CurrentLevelIndex; }
	const FNexusCampaignLevel* GetCurrentLevel() const { return Levels.IsValidIndex(CurrentLevelIndex) ? &Levels[CurrentLevelIndex] : nullptr; }
	bool IsFinalLevel() const { return CurrentLevelIndex == INDEX_NONE || CurrentLevelIndex >= Levels.Num() - 1; }

	/**
	 *  The gateway ending finished: stores the level's stats in the run, unlocks the next level, keeps the best time
	 *  and saves. Returns what the end screen shows. Calling it twice for one level visit counts it once.
	 */
	FNexusLevelResult RecordLevelComplete(const FNexusMissionStats& Stats);

	/** The level's game mode calls this in BeginPlay (also covers editor play sessions, where no map-load event fires) */
	void NotifyLevelStarted(const UWorld* World);

	/** Progress for the menu */
	bool HasProgress() const;
	int32 GetHighestUnlocked() const;
	int32 GetContinueLevel() const;
	float GetBestTime(int32 Index) const;
	bool IsCampaignComplete() const;

	/** Save slot for progress. QA runs (-NexusAutopilot, -NexusUIFlow=, -NexusGameplayQA) use their own slot, so they never touch a player's progress. */
	const FString& GetProgressSlot() const { return ProgressSlot; }

	/** Forgets all progress (UI flow QA uses this to start from a known state) */
	void ResetProgress();

	/** Campaign autopilot runs: one result line per finished level, kept across map loads for the final report */
	TArray<FString> AutopilotLevelLines;

	// ---- Settings -----------------------------------------------------------

	const FNexusPlayerSettings& GetPlayerSettings() const { return PlayerSettings; }

	/** Stores, applies and saves new settings */
	void SetPlayerSettings(const FNexusPlayerSettings& NewSettings);

	/** The difficulty in effect (ADR-032): the player's setting, or for automated runs Medium or -NexusDifficulty= */
	ENexusDifficulty GetDifficulty() const { return bDifficultyPinned ? PinnedDifficulty : PlayerSettings.Difficulty; }
	/** Saves the player's difficulty and applies it at once (the hero's integrity, the security units) */
	void SetDifficulty(ENexusDifficulty Level);
	/** Broadcast when the difficulty in effect changes */
	FNexusOnDifficultyChanged OnDifficultyChanged;

	/** 0 = Low .. 3 = Epic */
	int32 GetGraphicsQuality() const;
	void SetGraphicsQuality(int32 Level);

	bool IsFullscreen() const;
	void SetFullscreen(bool bFullscreen);

	/** 3D resolution in percent for the current window (ADR-030): 100 / DPI scale in fullscreen, 100 in a window */
	float GetWantedRenderScale(float* OutDPIScale = nullptr, int32 QualityLevel = -1) const;
	/** The rule behind GetWantedRenderScale, testable without a window: 0 at DPI <= 1.01 (no change), the preset's
	 *  percentage in a window, the preset's percentage / DPI scale in fullscreen (25-100) */
	static float ComputeRenderScale(bool bFullscreen, float DPIScale, float PresetScale);
	/** Applies GetWantedRenderScale when it changed (every viewport resize and map load) */
	void ApplyRenderScale();

	/** Applies volume to the active audio device (called on Init and on every map load) */
	void ApplyAudioSettings() const;

	/** Every gamepad rumble in the game goes through here: plays it on PC unless Vibration is off in Settings.
	 *  Returns whether it was sent (false for a null PC too) */
	static bool PlayRumble(APlayerController* PC, float Intensity, float Duration, bool bLeftLarge, bool bLeftSmall, bool bRightLarge, bool bRightSmall);
	/** The Settings gate behind PlayRumble, testable without a controller or a save: true unless Vibration is off.
	 *  Null settings (no game instance, as in a bare test world) count as on */
	static bool ShouldRumble(const FNexusPlayerSettings* Settings);
	/** The Settings rule behind the character's look input, testable without a save: Raw (X yaw, Y pitch) scaled by
	 *  Look sensitivity (through ClampLookSensitivity), pitch flipped when Invert look Y is on. Null settings (no game
	 *  instance) leave Raw unchanged */
	static FVector2D ComputeLookInput(const FNexusPlayerSettings* Settings, const FVector2D& Raw);
	/** The one Look sensitivity range, shared by the Settings slider and ClampLookSensitivity */
	static constexpr float MinLookSensitivity = 0.2f;
	static constexpr float MaxLookSensitivity = 3.0f;
	/** The one Look sensitivity range (Min/MaxLookSensitivity, 0.2-3.0x, the Settings slider's range), used when
	 *  settings are set, loaded and applied, so a value from an edited or old save cannot freeze or spin the camera or
	 *  sit outside the slider. A non-finite value falls back to the 1x default */
	static float ClampLookSensitivity(float Value);
	/** The one Master volume range (0-1), used when settings are set, loaded and applied, so a value from an edited or
	 *  old save cannot over-drive or break the mix. A non-finite value falls back to the default (0.8) */
	static float ClampMasterVolume(float Value);
	/** Repairs progress from an edited or damaged save, used on load: no negative level index, CONTINUE never past the
	 *  highest unlocked level, and a best time that is negative or not finite becomes 0 (never completed), because no run
	 *  can beat a NaN. An index above the campaign's length is kept (the getters clamp it), so a build with fewer levels
	 *  never erases progress. Returns how many values it changed */
	static int32 SanitizeProgress(UNexusProgressSave& Save);

	/** Save slot that holds FNexusPlayerSettings (read back by the UI flow QA to confirm a change was saved) */
	static const FString& GetSettingsSlot() { return SettingsSlot; }

private:

	void LoadPlayerSettings();
	void SavePlayerSettings() const;
	void LoadProgress();
	void SaveProgress() const;
	/** Opens level Index; bNewRun clears the run totals */
	void OpenCampaignLevel(int32 Index, bool bNewRun, const TCHAR* Why);
	int32 FindLevelIndex(const UWorld* World) const;
	void HandlePostLoadMap(UWorld* LoadedWorld);
	void HandlePreLoadMap(const FString& MapName);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& Error);
	void HandleViewportResized(FViewport* Viewport, uint32 Unused);

public:
	/**
	 *  Boot trace for packaged-build QA (-NexusTrace, -NexusAutopilot or -NexusUIFlow=): timestamped lines in
	 *  Saved/Autopilot/BootTrace.txt, because Shipping builds write no log. Records the command line, every map
	 *  load and travel failure, and who asked for a map change.
	 */
	void Trace(const FString& Line) const;

private:
	bool bTrace = false;
	/** The level's best time before the run that just ended (0 = none), for its result screen (ADR-030) */
	float PreviousBestTime = 0.0f;
	bool bLastRunNewBest = false;
	/** The last render-scale decision written to the boot trace (ADR-030) */
	FString LastRenderScaleDecision;
	FString TracePath;

	UPROPERTY()
	FNexusPlayerSettings PlayerSettings;

	UPROPERTY()
	TArray<FNexusCampaignLevel> Levels;

	int32 CurrentLevelIndex = INDEX_NONE;

	/** -NexusStartLevel=N (1-based) for QA runs: NEW GAME starts there */
	int32 StartLevelOverride = INDEX_NONE;
	/** Automated runs play a fixed difficulty (Medium, or -NexusDifficulty=) and never the player's saved one */
	bool bDifficultyPinned = false;
	ENexusDifficulty PinnedDifficulty = ENexusDifficulty::Medium;
	/** The best-time list of a difficulty in the progress save (null without one) */
	TArray<float>* BestTimesFor(ENexusDifficulty Level) const;

	/** Stats of the levels completed in this run, in order; RunLevelIndices says which level each entry is */
	TArray<FNexusMissionStats> RunStats;
	TArray<int32> RunLevelIndices;

	/** Set when a level's result has been recorded, cleared on the next map load (one record per visit) */
	bool bLevelRecorded = false;

	UPROPERTY()
	TObjectPtr<UNexusProgressSave> Progress;

	FString ProgressSlot = TEXT("NexusProgress");

	/** Strong reference so the data asset is never garbage-collected mid-session */
	UPROPERTY()
	TObjectPtr<UNexusGameData> GameData;

	static const FString SettingsSlot;
};
