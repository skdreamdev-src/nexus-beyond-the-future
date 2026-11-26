// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NexusTypes.h"
#include "NexusHUDWidget.generated.h"

class UTextBlock;
class UProgressBar;
class UBorder;
class UImage;
class UWidget;
class UHorizontalBox;
class ANexusCharacter;

/**
 *  Gameplay HUD. Purely a view: it subscribes to gameplay delegates (health, objectives,
 *  threat, interaction focus) and never owns gameplay state.
 */
UCLASS()
class UNexusHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	void BindToCharacter(ANexusCharacter* Character);
	void ShowBanner(const FText& Title, const FText& Subtitle, float Duration);
	void ShowTerminal(AActor* Source, const FText& Title, const FText& Body);
	void HideTerminal();

	/** Current prompt text (for tests/autopilot logging) */
	FText GetPromptText() const;

protected:

	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;

	UFUNCTION() void HandleHealthChanged(float Current, float Max);
	UFUNCTION() void HandlePlayerDied();
	UFUNCTION() void HandleFocusChanged(AActor* FocusedActor, FText Prompt);
	UFUNCTION() void HandleNodeProgress(int32 Activated, int32 Total);
	UFUNCTION() void HandleStageChanged(ENexusObjectiveStage NewStage);
	UFUNCTION() void HandleThreatChanged(ENexusThreatLevel NewLevel);

private:

	void Build();
	void RefreshObjective();

	// Vitals
	UPROPERTY(Transient) TObjectPtr<UProgressBar> HealthBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HealthText;

	// Objective
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ObjectiveText;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> NodePips;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ThreatText;

	// Prompt
	UPROPERTY(Transient) TObjectPtr<UWidget> PromptRoot;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PromptText;

	// Banner
	UPROPERTY(Transient) TObjectPtr<UWidget> BannerRoot;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BannerTitle;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BannerSubtitle;

	// Terminal
	UPROPERTY(Transient) TObjectPtr<UWidget> TerminalRoot;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TerminalTitle;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TerminalBody;

	// Overlays
	UPROPERTY(Transient) TObjectPtr<UImage> DamageFlash;
	UPROPERTY(Transient) TObjectPtr<UWidget> DeathOverlay;
	UPROPERTY(Transient) TObjectPtr<UWidget> ControlsHint;

	TWeakObjectPtr<ANexusCharacter> BoundCharacter;
	TWeakObjectPtr<AActor> TerminalSource;
	float LastHealth = -1.0f;
	float BannerRemaining = 0.0f;
	float BannerDuration = 1.0f;
	float TerminalElapsed = 0.0f;
	float DamageFlashAlpha = 0.0f;
	float HintElapsed = 0.0f;
	float ThreatPulse = 0.0f;
	ENexusThreatLevel Threat = ENexusThreatLevel::None;
};
