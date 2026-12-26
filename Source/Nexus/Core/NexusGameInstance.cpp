// NEXUS: Beyond the Future

#include "NexusGameInstance.h"
#include "NexusDeveloperSettings.h"
#include "NexusGameData.h"
#include "Nexus.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameFramework/GameUserSettings.h"
#include "Scalability.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"
#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/PackageName.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

const FString UNexusGameInstance::SettingsSlot = TEXT("NexusSettings");

void UNexusGameInstance::Init()
{
	const TCHAR* Cmd = FCommandLine::Get();
	FString UIFlow;
	const bool bUIFlow = FParse::Value(Cmd, TEXT("NexusUIFlow="), UIFlow);

	// Campaign (ADR-024), set up before Super::Init: that call initialises the game instance subsystems, and the UI
	// flow QA builds its step lists from the level count there (code review: with the list still empty, the replay
	// flow was built for a one-level game and failed on the sector-cleared screen)
	const UNexusDeveloperSettings* Settings = GetDefault<UNexusDeveloperSettings>();
	Levels = Settings->CampaignLevels;
	Levels.RemoveAll([](const FNexusCampaignLevel& L) { return L.Map.IsNull(); });
	if (Levels.Num() == 0 && !Settings->GameplayMap.IsNull())
	{
		FNexusCampaignLevel Single;
		Single.Map = Settings->GameplayMap;
		Single.Title = TEXT("Research District");
		Single.Intro = TEXT("Power grid offline. Security system still active.");
		Levels.Add(Single);
	}
	int32 StartLevel1Based = 0;
	if (FParse::Value(Cmd, TEXT("NexusStartLevel="), StartLevel1Based) && StartLevel1Based >= 1)
	{
		StartLevelOverride = StartLevel1Based - 1;
	}
	// QA runs keep their own progress and start from none, so automated runs never touch a player's campaign and every
	// run sees the menu a new player sees (code review: progress left by earlier runs made CONTINUE the focused button
	// in captures while the autopilot pressed NEW GAME)
	// Difficulty (ADR-032): automated runs play Medium, the tuning every check was made against, unless the command line
	// names a level; they never read or change what the player chose
	FString DifficultyArg;
	if (FParse::Value(Cmd, TEXT("NexusDifficulty="), DifficultyArg))
	{
		bDifficultyPinned = NexusDifficulty::Parse(DifficultyArg, PinnedDifficulty);
	}
	if (bUIFlow || FParse::Param(Cmd, TEXT("NexusAutopilot")) || FParse::Param(Cmd, TEXT("NexusGameplayQA")))
	{
		bDifficultyPinned = true;
	}
	if (bDifficultyPinned)
	{
		UE_LOG(LogNexus, Display, TEXT("Difficulty for this run: %s (pinned; the player's saved setting is not used)"), *NexusDifficulty::Name(PinnedDifficulty).ToString());
	}
	if (bUIFlow || FParse::Param(Cmd, TEXT("NexusAutopilot")) || FParse::Param(Cmd, TEXT("NexusGameplayQA")))
	{
		ProgressSlot = TEXT("NexusProgress_QA");
		Progress = Cast<UNexusProgressSave>(UGameplayStatics::CreateSaveGameObject(UNexusProgressSave::StaticClass()));
		SaveProgress();
	}
	else
	{
		LoadProgress();
	}

	Super::Init();

	GameData = const_cast<UNexusGameData*>(UNexusGameData::Get());
	LoadPlayerSettings();
	ApplyAudioSettings();

	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UNexusGameInstance::HandlePostLoadMap);
	// High-DPI displays (ADR-030): the game window follows every resize, window-mode change and Alt+Enter
	FViewport::ViewportResizedEvent.AddUObject(this, &UNexusGameInstance::HandleViewportResized);

	bTrace = FParse::Param(Cmd, TEXT("NexusTrace")) || FParse::Param(Cmd, TEXT("NexusAutopilot")) || bUIFlow;
	if (bTrace)
	{
		TracePath = FPaths::ProjectSavedDir() / TEXT("Autopilot/BootTrace.txt");
		IFileManager::Get().Delete(*TracePath, false, false, true);
		Trace(FString::Printf(TEXT("boot: build %s, command line: %s"), LexToString(FApp::GetBuildConfiguration()), Cmd));
		FCoreUObjectDelegates::PreLoadMap.AddUObject(this, &UNexusGameInstance::HandlePreLoadMap);
		if (GEngine)
		{
			GEngine->OnTravelFailure().AddUObject(this, &UNexusGameInstance::HandleTravelFailure);
		}
	}
}

void UNexusGameInstance::Trace(const FString& Line) const
{
	if (!bTrace)
	{
		return;
	}
	const FString Stamped = FString::Printf(TEXT("[%7.1f s] %s\n"), FPlatformTime::Seconds() - GStartTime, *Line);
	FFileHelper::SaveStringToFile(Stamped, *TracePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
	UE_LOG(LogNexus, Log, TEXT("NEXUS_TRACE: %s"), *Line);
}

void UNexusGameInstance::HandlePreLoadMap(const FString& MapName)
{
	Trace(FString::Printf(TEXT("loading map %s"), *MapName));
}

void UNexusGameInstance::HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& Error)
{
	Trace(FString::Printf(TEXT("TRAVEL FAILURE %s: %s"), ETravelFailure::ToString(FailureType), *Error));
}

UNexusGameInstance* UNexusGameInstance::Get(const UObject* WorldContextObject)
{
	return Cast<UNexusGameInstance>(UGameplayStatics::GetGameInstance(WorldContextObject));
}

void UNexusGameInstance::StartMission()
{
	const int32 First = Levels.IsValidIndex(StartLevelOverride) ? StartLevelOverride : 0;
	OpenCampaignLevel(First, /*bNewRun*/ true, TEXT("new game"));
}

void UNexusGameInstance::StartLevel(int32 Index)
{
	if (!Levels.IsValidIndex(Index) || Index > GetHighestUnlocked())
	{
		UE_LOG(LogNexus, Warning, TEXT("StartLevel(%d) refused: %d levels, highest unlocked %d"), Index, Levels.Num(), GetHighestUnlocked());
		return;
	}
	OpenCampaignLevel(Index, /*bNewRun*/ true, TEXT("sector select"));
}

void UNexusGameInstance::ContinueCampaign()
{
	OpenCampaignLevel(GetContinueLevel(), /*bNewRun*/ true, TEXT("continue"));
}

void UNexusGameInstance::RestartLevel()
{
	const int32 Index = Levels.IsValidIndex(CurrentLevelIndex) ? CurrentLevelIndex : 0;
	// A replay replaces the level's earlier result in this run, so totals never count a level twice
	for (int32 i = RunLevelIndices.Num() - 1; i >= 0; --i)
	{
		if (RunLevelIndices[i] == Index)
		{
			RunLevelIndices.RemoveAt(i);
			RunStats.RemoveAt(i);
		}
	}
	OpenCampaignLevel(Index, /*bNewRun*/ false, TEXT("restart"));
}

void UNexusGameInstance::AdvanceToNextLevel()
{
	const int32 Next = CurrentLevelIndex + 1;
	if (!Levels.IsValidIndex(Next))
	{
		UE_LOG(LogNexus, Warning, TEXT("AdvanceToNextLevel: level %d is the last; returning to the menu"), CurrentLevelIndex);
		ReturnToMainMenu();
		return;
	}
	OpenCampaignLevel(Next, /*bNewRun*/ false, TEXT("next sector"));
}

void UNexusGameInstance::OpenCampaignLevel(int32 Index, bool bNewRun, const TCHAR* Why)
{
	if (!Levels.IsValidIndex(Index) || Levels[Index].Map.IsNull())
	{
		UE_LOG(LogNexus, Error, TEXT("Campaign level %d is not configured (%d levels)."), Index, Levels.Num());
		return;
	}
	if (bNewRun)
	{
		RunStats.Reset();
		RunLevelIndices.Reset();
	}
	if (Progress && Progress->ContinueLevel != Index && Index > 0)
	{
		Progress->ContinueLevel = Index;   // CONTINUE resumes the level the player last entered
		SaveProgress();
	}
	UE_LOG(LogNexus, Log, TEXT("Opening level %d/%d (%s): %s"), Index + 1, Levels.Num(), Why, *Levels[Index].Map.ToString());
	Trace(FString::Printf(TEXT("open level %d/%d (%s): %s"), Index + 1, Levels.Num(), Why, *Levels[Index].Map.ToString()));
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, Levels[Index].Map);
}

int32 UNexusGameInstance::FindLevelIndex(const UWorld* World) const
{
	if (!World)
	{
		return INDEX_NONE;
	}
	// The loaded world's package carries a PIE prefix in the editor (UEDPIE_0_L_X); compare short map names
	const FString Loaded = UWorld::RemovePIEPrefix(FPackageName::GetShortName(World->GetOutermost()->GetName()));
	for (int32 i = 0; i < Levels.Num(); ++i)
	{
		if (FPackageName::GetShortName(Levels[i].Map.ToSoftObjectPath().GetLongPackageName()) == Loaded)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

FNexusLevelResult UNexusGameInstance::RecordLevelComplete(const FNexusMissionStats& Stats)
{
	FNexusLevelResult Result;
	Result.Stats = Stats;
	Result.LevelIndex = FMath::Max(CurrentLevelIndex, 0);
	Result.LevelCount = FMath::Max(Levels.Num(), 1);
	Result.bFinal = IsFinalLevel();
	if (const FNexusCampaignLevel* Level = GetCurrentLevel())
	{
		Result.LevelTitle = Level->Title;
	}
	if (!Result.bFinal && Levels.IsValidIndex(CurrentLevelIndex + 1))
	{
		Result.NextTitle = Levels[CurrentLevelIndex + 1].Title;
	}

	if (!bLevelRecorded)
	{
		bLevelRecorded = true;
		PreviousBestTime = 0.0f;
		bLastRunNewBest = false;
		RunStats.Add(Stats);
		RunLevelIndices.Add(Result.LevelIndex);

		if (Progress && Levels.IsValidIndex(CurrentLevelIndex))
		{
			TArray<float>& Times = *BestTimesFor(GetDifficulty());
			if (Times.Num() < Levels.Num())
			{
				Times.SetNumZeroed(Levels.Num());
			}
			float& Best = Times[CurrentLevelIndex];
			PreviousBestTime = Best;
			if (Stats.NodesTotal > 0 && Stats.NodesActivated >= Stats.NodesTotal && (Best <= 0.0f || Stats.ElapsedSeconds < Best))
			{
				bLastRunNewBest = Best > 0.0f;
				Best = Stats.ElapsedSeconds;
			}
			const int32 Next = FMath::Min(CurrentLevelIndex + 1, Levels.Num() - 1);
			Progress->HighestUnlocked = FMath::Max(Progress->HighestUnlocked, Next);
			Progress->ContinueLevel = Result.bFinal ? 0 : Next;
			Progress->bCampaignComplete |= Result.bFinal;
			SaveProgress();
		}
		Trace(FString::Printf(TEXT("level %d/%d complete in %.1f s (%s)"), Result.LevelIndex + 1, Result.LevelCount, Stats.ElapsedSeconds,
			Result.bFinal ? TEXT("campaign end") : TEXT("next sector unlocked")));
	}
	Result.PreviousBestTime = PreviousBestTime;
	Result.bNewBestTime = bLastRunNewBest;

	for (const FNexusMissionStats& S : RunStats)
	{
		Result.RunTotals.ElapsedSeconds += S.ElapsedSeconds;
		Result.RunTotals.NodesActivated += S.NodesActivated;
		Result.RunTotals.NodesTotal += S.NodesTotal;
		Result.RunTotals.EnemiesDisabled += S.EnemiesDisabled;
		Result.RunTotals.LogsFound += S.LogsFound;
		Result.RunTotals.LogsTotal += S.LogsTotal;
		Result.RunTotals.Respawns += S.Respawns;
	}
	Result.LevelsPlayed = FMath::Max(RunStats.Num(), 1);
	return Result;
}

void UNexusGameInstance::NotifyLevelStarted(const UWorld* World)
{
	const int32 Found = FindLevelIndex(World);
	if (Found != CurrentLevelIndex)
	{
		CurrentLevelIndex = Found;
		bLevelRecorded = false;
	}
}

bool UNexusGameInstance::HasProgress() const
{
	return Progress && (Progress->HighestUnlocked > 0 || Progress->ContinueLevel > 0 || Progress->bCampaignComplete);
}

int32 UNexusGameInstance::GetHighestUnlocked() const
{
	return Progress ? FMath::Clamp(Progress->HighestUnlocked, 0, FMath::Max(Levels.Num() - 1, 0)) : 0;
}

int32 UNexusGameInstance::GetContinueLevel() const
{
	return Progress ? FMath::Clamp(Progress->ContinueLevel, 0, GetHighestUnlocked()) : 0;
}

float UNexusGameInstance::GetBestTime(int32 Index) const
{
	const TArray<float>* Times = BestTimesFor(GetDifficulty());
	return Times && Times->IsValidIndex(Index) ? (*Times)[Index] : 0.0f;
}

TArray<float>* UNexusGameInstance::BestTimesFor(ENexusDifficulty Level) const
{
	if (!Progress)
	{
		return nullptr;
	}
	switch (Level)
	{
	case ENexusDifficulty::Easy: return &Progress->BestTimesEasy;
	case ENexusDifficulty::Hard: return &Progress->BestTimesHard;
	default:                     return &Progress->BestTimes;
	}
}

bool UNexusGameInstance::IsCampaignComplete() const
{
	return Progress && Progress->bCampaignComplete;
}

void UNexusGameInstance::ResetProgress()
{
	Progress = Cast<UNexusProgressSave>(UGameplayStatics::CreateSaveGameObject(UNexusProgressSave::StaticClass()));
	SaveProgress();
	Trace(TEXT("progress reset"));
}

void UNexusGameInstance::LoadProgress()
{
	if (UGameplayStatics::DoesSaveGameExist(ProgressSlot, 0))
	{
		Progress = Cast<UNexusProgressSave>(UGameplayStatics::LoadGameFromSlot(ProgressSlot, 0));
	}
	if (!Progress)
	{
		Progress = Cast<UNexusProgressSave>(UGameplayStatics::CreateSaveGameObject(UNexusProgressSave::StaticClass()));
	}
	if (const int32 Repaired = Progress ? SanitizeProgress(*Progress) : 0; Repaired > 0)
	{
		UE_LOG(LogNexus, Warning, TEXT("Progress (%s): %d out-of-range values repaired"), *ProgressSlot, Repaired);
	}
	UE_LOG(LogNexus, Log, TEXT("Progress (%s): highest unlocked %d, continue %d, campaign complete %d"), *ProgressSlot,
		Progress ? Progress->HighestUnlocked : 0, Progress ? Progress->ContinueLevel : 0, Progress && Progress->bCampaignComplete ? 1 : 0);
}

void UNexusGameInstance::SaveProgress() const
{
	if (Progress && !UGameplayStatics::SaveGameToSlot(Progress, ProgressSlot, 0))
	{
		UE_LOG(LogNexus, Warning, TEXT("Failed to save progress to slot %s"), *ProgressSlot);
	}
}

void UNexusGameInstance::ReturnToMainMenu()
{
	const UNexusDeveloperSettings* Settings = GetDefault<UNexusDeveloperSettings>();
	if (Settings->MainMenuMap.IsNull())
	{
		UE_LOG(LogNexus, Error, TEXT("MainMenuMap is not configured."));
		return;
	}
	Trace(TEXT("ReturnToMainMenu requested"));
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, Settings->MainMenuMap);
}

void UNexusGameInstance::QuitToDesktop()
{
	UKismetSystemLibrary::QuitGame(this, UGameplayStatics::GetPlayerController(this, 0), EQuitPreference::Quit, false);
}

void UNexusGameInstance::SetDifficulty(ENexusDifficulty Level)
{
	FNexusPlayerSettings S = PlayerSettings;
	S.Difficulty = Level;
	SetPlayerSettings(S);
}

void UNexusGameInstance::SetPlayerSettings(const FNexusPlayerSettings& NewSettings)
{
	const ENexusDifficulty Before = GetDifficulty();
	const ENexusDifficulty NewDifficulty = NexusDifficulty::Sanitize(NewSettings.Difficulty);
	if (bDifficultyPinned && NewDifficulty != PlayerSettings.Difficulty)
	{
		PinnedDifficulty = NewDifficulty;   // a choice made in the menus of an automated run applies to that run
	}
	PlayerSettings = NewSettings;
	PlayerSettings.Difficulty = NewDifficulty;
	PlayerSettings.MasterVolume = ClampMasterVolume(PlayerSettings.MasterVolume);
	PlayerSettings.LookSensitivity = ClampLookSensitivity(PlayerSettings.LookSensitivity);
	ApplyAudioSettings();
	SavePlayerSettings();
	if (GetDifficulty() != Before)
	{
		UE_LOG(LogNexus, Log, TEXT("Difficulty: %s"), *NexusDifficulty::Name(GetDifficulty()).ToString());
		Trace(FString::Printf(TEXT("difficulty: %s"), *NexusDifficulty::Name(GetDifficulty()).ToString()));
		OnDifficultyChanged.Broadcast(GetDifficulty());
	}
}

int32 UNexusGameInstance::GetGraphicsQuality() const
{
	// Read the live scalability groups. The engine's "overall level" also requires the resolution scale to equal
	// the preset's, and a fresh settings file stores 0 there ("project default screen percentage"), so it reported
	// -1 and the menu showed LOW while every group ran at Epic (found by the UI flow QA, ADR-021).
	return FMath::Clamp(Scalability::GetQualityLevels().GetMinQualityLevel(), 0, 3);
}

void UNexusGameInstance::SetGraphicsQuality(int32 Level)
{
	if (UGameUserSettings* GUS = UGameUserSettings::GetGameUserSettings())
	{
		GUS->SetOverallScalabilityLevel(FMath::Clamp(Level, 0, 3));
		// The overall level resets the 3D resolution to the preset's: put back the one this window needs (ADR-030)
		if (const float Wanted = GetWantedRenderScale(nullptr, FMath::Clamp(Level, 0, 3)); Wanted > 0.0f)
		{
			GUS->SetResolutionScaleValueEx(Wanted);
		}
		// Quality only: ApplySettings would also re-apply the saved window mode and size, and the window jumped to
		// fullscreen when it differed from the saved one (a -windowed launch, or after Alt+Enter). ADR-021.
		GUS->ApplyNonResolutionSettings();
		GUS->SaveSettings();
	}
}

float UNexusGameInstance::GetWantedRenderScale(float* OutDPIScale, int32 QualityLevel) const
{
	// The game is DPI-aware (ADR-030), so its UI is drawn at the display's native resolution. In fullscreen the 3D scene
	// renders at the quality preset's screen percentage / DPI scale: the same number of pixels a DPI-unaware build
	// rendered (1536x864 at Epic on a 1920x1080 display at 125 %), so the frame rate stays where it was while text and UI
	// are sharp. A window renders at the preset's percentage, as before. Returns 0 (leave the engine's choice alone)
	// on a display at 100 %, where DPI awareness changes nothing.
	// The monitor's effective DPI scale under the window's centre (GetDpiForMonitor): the factor between the physical
	// pixels a DPI-aware game draws and the logical ones a DPI-unaware build drew. ApplyRenderScale's trace also
	// records the game window's own SWindow factor.
	float DPIScale = 1.0f;
	if (GEngine && GEngine->GameViewport)
	{
		if (const TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow())
		{
			const FVector2D Centre = Window->GetPositionInScreen() + Window->GetSizeInScreen() * 0.5f;
			DPIScale = FMath::Max(1.0f, FPlatformApplicationMisc::GetDPIScaleFactorAtPoint(Centre.X, Centre.Y));
		}
	}
	if (OutDPIScale)
	{
		*OutDPIScale = DPIScale;
	}
	if (DPIScale <= 1.01f)
	{
		return 0.0f;
	}
	Scalability::FQualityLevels Preset;
	Preset.SetFromSingleQualityLevel(QualityLevel >= 0 ? QualityLevel : GetGraphicsQuality());
	return ComputeRenderScale(IsFullscreen(), DPIScale, Preset.ResolutionQuality);
}

float UNexusGameInstance::ComputeRenderScale(bool bFullscreen, float DPIScale, float PresetScale)
{
	if (DPIScale <= 1.01f)
	{
		return 0.0f;   // a display at 100 %: DPI awareness changes nothing, leave the engine's choice alone
	}
	const float Base = PresetScale > 0.0f ? PresetScale : 100.0f;
	return bFullscreen ? FMath::Clamp(Base / DPIScale, 25.0f, 100.0f) : Base;
}

void UNexusGameInstance::ApplyRenderScale()
{
	UGameUserSettings* GUS = UGameUserSettings::GetGameUserSettings();
	if (!GUS || !GEngine || !GEngine->GameViewport)
	{
		return;
	}
	float DPIScale = 1.0f;
	const float Wanted = GetWantedRenderScale(&DPIScale);
	float Normalized = 0.0f, Current = 0.0f, MinScale = 0.0f, MaxScale = 0.0f;
	GUS->GetResolutionScaleInformationEx(Normalized, Current, MinScale, MaxScale);
	// The packaged QA reads the decision from the boot trace (Shipping has no log): trace each new one
	const FIntPoint ViewSize = GEngine->GameViewport->Viewport ? GEngine->GameViewport->Viewport->GetSizeXY() : FIntPoint::ZeroValue;
	const TSharedPtr<SWindow> GameWindow = GEngine->GameViewport->GetWindow();
	const FString Decision = FString::Printf(TEXT("render scale: %dx%d %s, monitor DPI scale %.2f (game window's own factor %.2f), 3D wanted %.0f %% (0 = engine default), stored %.0f %%"),
		ViewSize.X, ViewSize.Y, IsFullscreen() ? TEXT("fullscreen") : TEXT("window"), DPIScale, GameWindow ? GameWindow->GetDPIScaleFactor() : -1.0f, Wanted, Current);
	if (Decision != LastRenderScaleDecision)
	{
		LastRenderScaleDecision = Decision;
		Trace(Decision);
	}
	if (Wanted <= 0.0f || FMath::IsNearlyEqual(Current, Wanted, 0.5f))
	{
		return;
	}
	GUS->SetResolutionScaleValueEx(Wanted);
	GUS->ApplyNonResolutionSettings();
	GUS->SaveSettings();
	UE_LOG(LogNexus, Log, TEXT("Render scale: %dx%d %s, DPI scale %.2f, 3D at %.0f %% (was %.0f %%)"),
		ViewSize.X, ViewSize.Y, IsFullscreen() ? TEXT("fullscreen") : TEXT("window"), DPIScale, Wanted, Current);
	Trace(FString::Printf(TEXT("render scale applied: 3D at %.0f %%"), Wanted));
}

void UNexusGameInstance::HandleViewportResized(FViewport* Viewport, uint32 /*Unused*/)
{
	if (GEngine && GEngine->GameViewport && Viewport == GEngine->GameViewport->Viewport)
	{
		ApplyRenderScale();
	}
}

bool UNexusGameInstance::IsFullscreen() const
{
	// What the player sees: the live window. The saved mode can differ (-windowed launch, Alt+Enter).
	if (GEngine && GEngine->GameViewport)
	{
		if (const TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow())
		{
			return Window->GetWindowMode() != EWindowMode::Windowed;
		}
	}
	const UGameUserSettings* GUS = UGameUserSettings::GetGameUserSettings();
	return GUS && GUS->GetFullscreenMode() != EWindowMode::Windowed;
}

void UNexusGameInstance::SetFullscreen(bool bFullscreen)
{
	if (UGameUserSettings* GUS = UGameUserSettings::GetGameUserSettings())
	{
		// Leaving a window: remember its size, so switching back restores the window the player had
		if (bFullscreen && !IsFullscreen() && GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
		{
			GUS->SetScreenResolution(GEngine->GameViewport->Viewport->GetSizeXY());
		}
		GUS->SetFullscreenMode(bFullscreen ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
		GUS->ApplyResolutionSettings(false);
		GUS->SaveSettings();
		ApplyRenderScale();
	}
}

void UNexusGameInstance::ApplyAudioSettings() const
{
	if (GEngine)
	{
		FAudioDeviceHandle Device = GEngine->GetMainAudioDevice();
		if (Device.IsValid())
		{
			Device->SetTransientPrimaryVolume(ClampMasterVolume(PlayerSettings.MasterVolume));
		}
	}
}

bool UNexusGameInstance::PlayRumble(APlayerController* PC, float Intensity, float Duration, bool bLeftLarge, bool bLeftSmall, bool bRightLarge, bool bRightSmall)
{
	if (!PC)
	{
		return false;
	}
	const UNexusGameInstance* GI = Get(PC);
	if (!ShouldRumble(GI ? &GI->GetPlayerSettings() : nullptr))
	{
		return false;
	}
	PC->PlayDynamicForceFeedback(Intensity, Duration, bLeftLarge, bLeftSmall, bRightLarge, bRightSmall);
	return true;
}

bool UNexusGameInstance::ShouldRumble(const FNexusPlayerSettings* Settings)
{
	return !Settings || Settings->bVibration;
}

FVector2D UNexusGameInstance::ComputeLookInput(const FNexusPlayerSettings* Settings, const FVector2D& Raw)
{
	if (!Settings)
	{
		return Raw;
	}
	const float Sensitivity = ClampLookSensitivity(Settings->LookSensitivity);
	return FVector2D(Raw.X * Sensitivity, Raw.Y * Sensitivity * (Settings->bInvertLookY ? -1.0f : 1.0f));
}

float UNexusGameInstance::ClampLookSensitivity(float Value)
{
	return FMath::IsFinite(Value) ? FMath::Clamp(Value, MinLookSensitivity, MaxLookSensitivity) : 1.0f;
}

float UNexusGameInstance::ClampMasterVolume(float Value)
{
	return FMath::IsFinite(Value) ? FMath::Clamp(Value, 0.0f, 1.0f) : FNexusPlayerSettings().MasterVolume;
}

int32 UNexusGameInstance::SanitizeProgress(UNexusProgressSave& Save)
{
	int32 Repaired = 0;
	auto Repair = [&Repaired](auto& Value, auto Wanted)
	{
		Value = Wanted;
		++Repaired;
	};
	if (Save.HighestUnlocked < 0)
	{
		Repair(Save.HighestUnlocked, 0);
	}
	if (Save.ContinueLevel < 0 || Save.ContinueLevel > Save.HighestUnlocked)
	{
		Repair(Save.ContinueLevel, FMath::Clamp(Save.ContinueLevel, 0, Save.HighestUnlocked));
	}
	for (TArray<float>* Times : { &Save.BestTimesEasy, &Save.BestTimes, &Save.BestTimesHard })
	{
		for (float& Time : *Times)
		{
			if (!FMath::IsFinite(Time) || Time < 0.0f)
			{
				Repair(Time, 0.0f);
			}
		}
	}
	return Repaired;
}

void UNexusGameInstance::LoadPlayerSettings()
{
	if (UGameplayStatics::DoesSaveGameExist(SettingsSlot, 0))
	{
		if (const UNexusSaveGame* Save = Cast<UNexusSaveGame>(UGameplayStatics::LoadGameFromSlot(SettingsSlot, 0)))
		{
			PlayerSettings = Save->Settings;
			// An edited or old save may hold any value: keep the menu, the camera, the mix and the difficulty in range from the start
			PlayerSettings.MasterVolume = ClampMasterVolume(PlayerSettings.MasterVolume);
			PlayerSettings.LookSensitivity = ClampLookSensitivity(PlayerSettings.LookSensitivity);
			PlayerSettings.Difficulty = NexusDifficulty::Sanitize(PlayerSettings.Difficulty);
			UE_LOG(LogNexus, Log, TEXT("Loaded settings: volume %.2f, sensitivity %.2f, invertY %d, vibration %d, difficulty %s"),
				PlayerSettings.MasterVolume, PlayerSettings.LookSensitivity, PlayerSettings.bInvertLookY ? 1 : 0, PlayerSettings.bVibration ? 1 : 0,
				*NexusDifficulty::Name(PlayerSettings.Difficulty).ToString());
			return;
		}
	}
	UE_LOG(LogNexus, Log, TEXT("No saved settings; using defaults."));
}

void UNexusGameInstance::SavePlayerSettings() const
{
	UNexusSaveGame* Save = Cast<UNexusSaveGame>(UGameplayStatics::CreateSaveGameObject(UNexusSaveGame::StaticClass()));
	if (!Save)
	{
		return;
	}
	Save->Settings = PlayerSettings;
	if (!UGameplayStatics::SaveGameToSlot(Save, SettingsSlot, 0))
	{
		UE_LOG(LogNexus, Warning, TEXT("Failed to save settings to slot %s"), *SettingsSlot);
	}
}

void UNexusGameInstance::HandlePostLoadMap(UWorld* LoadedWorld)
{
	const int32 Found = FindLevelIndex(LoadedWorld);
	CurrentLevelIndex = Found;
	bLevelRecorded = false;
	Trace(FString::Printf(TEXT("loaded map %s (URL %s), campaign level %d/%d"), LoadedWorld ? *LoadedWorld->GetMapName() : TEXT("none"),
		LoadedWorld ? *LoadedWorld->URL.ToString() : TEXT(""), Found == INDEX_NONE ? 0 : Found + 1, Levels.Num()));
	ApplyAudioSettings();
	ApplyRenderScale();
}

// ---------------------------------------------------------------------------
// Difficulty (ADR-032)
// ---------------------------------------------------------------------------

namespace NexusDifficulty
{
	const FNexusDifficultyTuning& Tuning(ENexusDifficulty Level)
	{
		static const FNexusDifficultyTuning Easy = [] {
			FNexusDifficultyTuning T;
			T.PlayerMaxHPScale = 1.6f;     // 16 integrity
			T.RegenDelayScale = 0.6f;
			T.RegenRateScale = 1.5f;
			T.PlayerDamageScale = 1.5f;    // a drone falls in 2 strikes instead of 3
			T.EnemyCooldownScale = 1.4f;
			T.EnemySightScale = 0.8f;
			T.EnemyAlertScale = 1.5f;
			T.EnemyChaseScale = 0.9f;
			return T;
		}();
		static const FNexusDifficultyTuning Medium;
		static const FNexusDifficultyTuning Hard = [] {
			FNexusDifficultyTuning T;
			T.PlayerMaxHPScale = 0.6f;     // 6 integrity
			T.RegenDelayScale = 1.5f;
			T.RegenRateScale = 0.75f;
			T.PlayerDamageScale = 0.75f;   // a drone takes 4 strikes
			T.EnemyCooldownScale = 0.75f;
			T.EnemySightScale = 1.15f;
			return T;
		}();
		switch (Level)
		{
		case ENexusDifficulty::Easy: return Easy;
		case ENexusDifficulty::Hard: return Hard;
		default:                     return Medium;
		}
	}

	FText Name(ENexusDifficulty Level)
	{
		switch (Level)
		{
		case ENexusDifficulty::Easy: return NSLOCTEXT("NexusDifficulty", "Easy", "EASY");
		case ENexusDifficulty::Hard: return NSLOCTEXT("NexusDifficulty", "Hard", "HARD");
		default:                     return NSLOCTEXT("NexusDifficulty", "Medium", "MEDIUM");
		}
	}

	FText Description(ENexusDifficulty Level)
	{
		switch (Level)
		{
		case ENexusDifficulty::Easy: return NSLOCTEXT("NexusDifficulty", "EasyText", "16 integrity, gentler security");
		case ENexusDifficulty::Hard: return NSLOCTEXT("NexusDifficulty", "HardText", "6 integrity, sharper security");
		default:                     return NSLOCTEXT("NexusDifficulty", "MediumText", "10 integrity, as designed");
		}
	}

	ENexusDifficulty Current(const UObject* WorldContext)
	{
		const UNexusGameInstance* GI = WorldContext ? UNexusGameInstance::Get(WorldContext) : nullptr;
		return GI ? GI->GetDifficulty() : ENexusDifficulty::Medium;
	}

	bool Parse(const FString& Text, ENexusDifficulty& Out)
	{
		if (Text.Equals(TEXT("Easy"), ESearchCase::IgnoreCase)) { Out = ENexusDifficulty::Easy; return true; }
		if (Text.Equals(TEXT("Medium"), ESearchCase::IgnoreCase) || Text.Equals(TEXT("Normal"), ESearchCase::IgnoreCase)) { Out = ENexusDifficulty::Medium; return true; }
		if (Text.Equals(TEXT("Hard"), ESearchCase::IgnoreCase)) { Out = ENexusDifficulty::Hard; return true; }
		return false;
	}

	ENexusDifficulty Sanitize(ENexusDifficulty Level)
	{
		switch (Level)
		{
		case ENexusDifficulty::Easy:
		case ENexusDifficulty::Medium:
		case ENexusDifficulty::Hard:
			return Level;
		default:
			return ENexusDifficulty::Medium;
		}
	}
}
