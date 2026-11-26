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
#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

const FString UNexusGameInstance::SettingsSlot = TEXT("NexusSettings");

void UNexusGameInstance::Init()
{
	Super::Init();

	GameData = const_cast<UNexusGameData*>(UNexusGameData::Get());
	LoadPlayerSettings();
	ApplyAudioSettings();

	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UNexusGameInstance::HandlePostLoadMap);

	const TCHAR* Cmd = FCommandLine::Get();
	FString UIFlow;
	bTrace = FParse::Param(Cmd, TEXT("NexusTrace")) || FParse::Param(Cmd, TEXT("NexusAutopilot")) || FParse::Value(Cmd, TEXT("NexusUIFlow="), UIFlow);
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
	const UNexusDeveloperSettings* Settings = GetDefault<UNexusDeveloperSettings>();
	if (Settings->GameplayMap.IsNull())
	{
		UE_LOG(LogNexus, Error, TEXT("GameplayMap is not configured."));
		return;
	}
	UE_LOG(LogNexus, Log, TEXT("Starting mission: %s"), *Settings->GameplayMap.ToString());
	Trace(TEXT("StartMission requested"));
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, Settings->GameplayMap);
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

void UNexusGameInstance::SetPlayerSettings(const FNexusPlayerSettings& NewSettings)
{
	PlayerSettings = NewSettings;
	PlayerSettings.MasterVolume = FMath::Clamp(PlayerSettings.MasterVolume, 0.0f, 1.0f);
	PlayerSettings.LookSensitivity = FMath::Clamp(PlayerSettings.LookSensitivity, 0.1f, 4.0f);
	ApplyAudioSettings();
	SavePlayerSettings();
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
		// Quality only: ApplySettings would also re-apply the saved window mode and size, and the window jumped to
		// fullscreen when it differed from the saved one (a -windowed launch, or after Alt+Enter). ADR-021.
		GUS->ApplyNonResolutionSettings();
		GUS->SaveSettings();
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
	}
}

void UNexusGameInstance::ApplyAudioSettings() const
{
	if (GEngine)
	{
		FAudioDeviceHandle Device = GEngine->GetMainAudioDevice();
		if (Device.IsValid())
		{
			Device->SetTransientPrimaryVolume(PlayerSettings.MasterVolume);
		}
	}
}

void UNexusGameInstance::LoadPlayerSettings()
{
	if (UGameplayStatics::DoesSaveGameExist(SettingsSlot, 0))
	{
		if (const UNexusSaveGame* Save = Cast<UNexusSaveGame>(UGameplayStatics::LoadGameFromSlot(SettingsSlot, 0)))
		{
			PlayerSettings = Save->Settings;
			UE_LOG(LogNexus, Log, TEXT("Loaded settings: volume %.2f, sensitivity %.2f, invertY %d"),
				PlayerSettings.MasterVolume, PlayerSettings.LookSensitivity, PlayerSettings.bInvertLookY ? 1 : 0);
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
	Trace(FString::Printf(TEXT("loaded map %s (URL %s)"), LoadedWorld ? *LoadedWorld->GetMapName() : TEXT("none"),
		LoadedWorld ? *LoadedWorld->URL.ToString() : TEXT("")));
	ApplyAudioSettings();
}
