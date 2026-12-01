// NEXUS: Beyond the Future

#include "NexusGameMode.h"
#include "NexusVisuals.h"
#include "NexusPlayerController.h"
#include "NexusDeveloperSettings.h"
#include "NexusObjectiveSubsystem.h"
#include "NexusInfoTerminal.h"
#include "NexusGameData.h"
#include "NexusGameInstance.h"
#include "Nexus.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "GameFramework/Character.h"

#define LOCTEXT_NAMESPACE "NexusGameMode"

ANexusGameMode::ANexusGameMode()
{
	PlayerControllerClass = ANexusPlayerController::StaticClass();
}

void ANexusGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	const UNexusDeveloperSettings* Settings = GetDefault<UNexusDeveloperSettings>();
	if (UClass* HeroClass = Settings->HeroClass.LoadSynchronous())
	{
		DefaultPawnClass = HeroClass;
	}
	else
	{
		UE_LOG(LogNexus, Error, TEXT("HeroClass is not configured in Project Settings > NEXUS; using engine default pawn."));
	}
}

void ANexusGameMode::BeginPlay()
{
	Super::BeginPlay();

	MissionStartTime = GetWorld()->GetTimeSeconds();
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->NotifyLevelStarted(GetWorld());
	}

	for (TActorIterator<ANexusInfoTerminal> It(GetWorld()); It; ++It)
	{
		if (It->bIsDataLog)
		{
			++LogsTotal;
		}
	}

	if (UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this))
	{
		Objectives->OnNodeProgress.AddDynamic(this, &ANexusGameMode::HandleNodeProgress);
		Objectives->OnAllNodesActivated.AddDynamic(this, &ANexusGameMode::HandleAllNodesActivated);
	}

	// Each sector has its own ambience (ADR-030); the district and any level without one use the district loop
	USoundBase* Loop = nullptr;
	float LoopVolume = 0.55f;
	if (const UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		if (const FNexusCampaignLevel* Level = GI->GetCurrentLevel(); Level && !Level->Ambience.IsNull())
		{
			Loop = Level->Ambience.LoadSynchronous();
			LoopVolume = Level->AmbienceVolume;
			if (!Loop)
			{
				UE_LOG(LogNexus, Warning, TEXT("Sector ambience %s did not load; using the district loop"), *Level->Ambience.ToString());
			}
		}
	}
	if (!Loop)
	{
		const UNexusGameData* Data = UNexusGameData::Get();
		Loop = Data ? Data->AmbientLoop.Get() : nullptr;
		LoopVolume = 0.55f;
	}
	if (Loop)
	{
		Ambience = UGameplayStatics::SpawnSound2D(this, Loop, LoopVolume);
		NexusVisuals::ReportSound({ Loop, FVector::ZeroVector, true, true, LoopVolume, 1.0f, Ambience.Get() });
		UE_LOG(LogNexus, Log, TEXT("Ambience: %s at %.2f"), *Loop->GetName(), LoopVolume);
	}

	UE_LOG(LogNexus, Log, TEXT("Mission started: %d data logs in level"), LogsTotal);
}

void ANexusGameMode::HandleNodeProgress(int32 Activated, int32 Total)
{
	if (Activated <= LastAnnouncedNodes || Activated >= Total)
	{
		LastAnnouncedNodes = FMath::Max(LastAnnouncedNodes, Activated);
		return; // the final node is announced by HandleAllNodesActivated
	}
	LastAnnouncedNodes = Activated;
	AnnounceToPlayer(LOCTEXT("NodeOnline", "POWER STATION ONLINE"),
		FText::Format(LOCTEXT("NodeOnlineSub", "{0} / {1} stations restored"), Activated, Total), 3.5f);
}

void ANexusGameMode::HandleAllNodesActivated()
{
	if (const UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this))
	{
		LastAnnouncedNodes = Objectives->GetTotalCount();
	}
	AnnounceToPlayer(LOCTEXT("AllOnline", "POWER GRID RESTORED"),
		LOCTEXT("AllOnlineSub", "The gateway is awakening. Reach the gateway."), 5.0f);
}

void ANexusGameMode::AnnounceToPlayer(const FText& Title, const FText& Subtitle, float Duration) const
{
	if (ANexusPlayerController* PC = Cast<ANexusPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		PC->ShowBanner(Title, Subtitle, Duration);
	}
}

void ANexusGameMode::CompleteMission()
{
	if (bMissionComplete)
	{
		return;
	}
	bMissionComplete = true;
	MissionEndTime = GetWorld()->GetTimeSeconds();
	if (Ambience)
	{
		Ambience->FadeOut(3.0f, 0.0f);
	}
	if (UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this))
	{
		Objectives->NotifyMissionComplete();
	}
	const FNexusMissionStats Stats = GetStats();
	UE_LOG(LogNexus, Log, TEXT("MISSION COMPLETE: time %.1fs, nodes %d/%d, enemies disabled %d, logs %d/%d, respawns %d"),
		Stats.ElapsedSeconds, Stats.NodesActivated, Stats.NodesTotal, Stats.EnemiesDisabled, Stats.LogsFound, Stats.LogsTotal, Stats.Respawns);
}

FNexusMissionStats ANexusGameMode::GetStats() const
{
	FNexusMissionStats Stats;
	const float End = bMissionComplete ? MissionEndTime : GetWorld()->GetTimeSeconds();
	Stats.ElapsedSeconds = End - MissionStartTime;
	if (const UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this))
	{
		Stats.NodesActivated = Objectives->GetActivatedCount();
		Stats.NodesTotal = Objectives->GetTotalCount();
	}
	Stats.EnemiesDisabled = EnemiesDisabled;
	Stats.LogsFound = LogsRead.Num();
	Stats.LogsTotal = LogsTotal;
	Stats.Respawns = Respawns;
	return Stats;
}

void ANexusGameMode::NotifyEnemyDisabled(AActor* Enemy)
{
	++EnemiesDisabled;
}

void ANexusGameMode::NotifyPlayerRespawned()
{
	++Respawns;
}

void ANexusGameMode::NotifyLogRead(AActor* Terminal)
{
	if (Terminal)
	{
		LogsRead.Add(Terminal);
	}
}

#undef LOCTEXT_NAMESPACE
