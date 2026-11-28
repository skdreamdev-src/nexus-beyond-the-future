// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "NexusTypes.h"
#include "NexusPlayerController.generated.h"

class UNexusHUDWidget;
class UNexusPauseMenuWidget;
class UNexusEndScreenWidget;
class UNexusAutopilotComponent;

/**
 *  Gameplay player controller: input context, HUD/pause/end screens, cinematic lock,
 *  and checkpoint respawn (adapted from the template's CombatPlayerController).
 */
UCLASS()
class ANexusPlayerController : public APlayerController
{
	GENERATED_BODY()

public:

	ANexusPlayerController();

	/** Sets the respawn point only if none was set yet (first possession) */
	void InitRespawnTransform(const FTransform& Transform);

	/** Checkpoints call this */
	void SetRespawnTransform(const FTransform& Transform);

	// ---- UI -------------------------------------------------------------------

	void ShowBanner(const FText& Title, const FText& Subtitle, float Duration);
	void ShowTerminal(AActor* Source, const FText& Title, const FText& Body);

	/** Locks input and hides the HUD for the ending */
	void BeginCinematic();

	void ShowEndScreen(const FNexusMissionStats& Stats);

	/** Clicks the end screen's first button (NEXT SECTOR or PLAY AGAIN) the way a player would; for campaign autopilot runs */
	bool PressEndScreenPrimary();

	UFUNCTION(BlueprintCallable, Category="NEXUS")
	void TogglePause();

	void ResumeGame();

	UNexusHUDWidget* GetHUDWidget() const { return HUDWidget; }
	bool IsInCinematic() const { return bInCinematic; }

protected:

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void OnPawnDestroyed(AActor* DestroyedActor);

	UPROPERTY(VisibleAnywhere, Category="Dev")
	TObjectPtr<UNexusAutopilotComponent> Autopilot;

	/** Pauses and holds the screen black after load until the district can be drawn (ADR-020) */
	UPROPERTY(VisibleAnywhere, Category="NEXUS")
	TObjectPtr<class UNexusWarmupComponent> Warmup;

private:

	void HandlePauseAction();
	void ApplyGameInputMode();

	UPROPERTY(Transient) TObjectPtr<UNexusHUDWidget> HUDWidget;
	UPROPERTY(Transient) TObjectPtr<UNexusPauseMenuWidget> PauseWidget;
	UPROPERTY(Transient) TObjectPtr<UNexusEndScreenWidget> EndWidget;
	UPROPERTY(Transient) TObjectPtr<class UNexusLoadingCardWidget> LoadingCard;

	FTransform RespawnTransform;
	bool bHasRespawnTransform = false;
	bool bInCinematic = false;
	bool bMissionEnded = false;
};
