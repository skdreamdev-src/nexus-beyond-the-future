// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "NexusTypes.h"
#include "NexusGameMode.generated.h"

class UAudioComponent;

/**
 *  Mission game mode for every campaign level (ADR-024): spawns the hero (class from Project Settings > NEXUS),
 *  announces progress, tracks end-screen stats and completes the mission exactly once.
 */
UCLASS()
class ANexusGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	ANexusGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;

	/** Called by the gateway when the player enters the open portal. Idempotent. */
	void CompleteMission();

	UFUNCTION(BlueprintPure, Category="Mission")
	bool IsMissionComplete() const { return bMissionComplete; }

	UFUNCTION(BlueprintPure, Category="Mission")
	FNexusMissionStats GetStats() const;

	void NotifyEnemyDisabled(AActor* Enemy);
	void NotifyPlayerRespawned();
	void NotifyLogRead(AActor* Terminal);

protected:

	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleNodeProgress(int32 Activated, int32 Total);

	UFUNCTION()
	void HandleAllNodesActivated();

private:

	void AnnounceToPlayer(const FText& Title, const FText& Subtitle, float Duration) const;

	float MissionStartTime = 0.0f;
	float MissionEndTime = -1.0f;
	bool bMissionComplete = false;
	int32 EnemiesDisabled = 0;
	int32 Respawns = 0;
	int32 LogsTotal = 0;
	int32 LastAnnouncedNodes = 0;
	TSet<TWeakObjectPtr<AActor>> LogsRead;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Ambience;
};
