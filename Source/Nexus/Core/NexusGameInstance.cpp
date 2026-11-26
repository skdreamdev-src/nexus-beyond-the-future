// NEXUS: Beyond the Future

#include "NexusGameInstance.h"
#include "NexusDeveloperSettings.h"
#include "NexusGameData.h"
#include "Nexus.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameFramework/GameUserSettings.h"
#include "AudioDevice.h"
#include "Engine/Engine.h"

const FString UNexusGameInstance::SettingsSlot = TEXT("NexusSettings");

void UNexusGameInstance::Init()
{
	Super::Init();

	GameData = const_cast<UNexusGameData*>(UNexusGameData::Get());
	LoadPlayerSettings();
	ApplyAudioSettings();

	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UNexusGameInstance::HandlePostLoadMap);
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
	const UGameUserSettings* GUS = UGameUserSettings::GetGameUserSettings();
	return GUS ? FMath::Clamp(GUS->GetOverallScalabilityLevel(), 0, 3) : 1;
}

void UNexusGameInstance::SetGraphicsQuality(int32 Level)
{
	if (UGameUserSettings* GUS = UGameUserSettings::GetGameUserSettings())
	{
		GUS->SetOverallScalabilityLevel(FMath::Clamp(Level, 0, 3));
		GUS->ApplySettings(false);
		GUS->SaveSettings();
	}
}

bool UNexusGameInstance::IsFullscreen() const
{
	const UGameUserSettings* GUS = UGameUserSettings::GetGameUserSettings();
	return GUS && GUS->GetFullscreenMode() != EWindowMode::Windowed;
}

void UNexusGameInstance::SetFullscreen(bool bFullscreen)
{
	if (UGameUserSettings* GUS = UGameUserSettings::GetGameUserSettings())
	{
		GUS->SetFullscreenMode(bFullscreen ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
		GUS->ApplySettings(false);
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
	ApplyAudioSettings();
}
