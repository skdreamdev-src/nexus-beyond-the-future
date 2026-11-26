// NEXUS: Beyond the Future

#include "NexusGameData.h"
#include "NexusDeveloperSettings.h"
#include "Nexus.h"

const UNexusGameData* UNexusGameData::Get()
{
	// Cached strong reference; the asset lives for the whole session
	static TWeakObjectPtr<const UNexusGameData> Cached;
	if (Cached.IsValid())
	{
		return Cached.Get();
	}

	const UNexusDeveloperSettings* Settings = GetDefault<UNexusDeveloperSettings>();
	if (!Settings || Settings->GameData.IsNull())
	{
		UE_LOG(LogNexus, Warning, TEXT("NEXUS game data asset is not configured (Project Settings > Game > NEXUS)."));
		return nullptr;
	}

	const UNexusGameData* Data = Settings->GameData.LoadSynchronous();
	if (!Data)
	{
		UE_LOG(LogNexus, Error, TEXT("Failed to load NEXUS game data asset %s"), *Settings->GameData.ToString());
		return nullptr;
	}

	Cached = Data;
	return Data;
}
