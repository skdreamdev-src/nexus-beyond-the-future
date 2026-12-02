// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "NexusMenuWidgets.h"
#include "NexusTypes.h"
#include "NexusMainMenuWidget.generated.h"

class UWidgetSwitcher;
class UNexusSettingsPanel;
class UNexusControlsPanel;
class UCanvasPanel;
class UImage;

/** Routes one sector-select button's click to the menu with that button's level index */
UCLASS()
class UNexusSectorClickProxy : public UObject
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<class UNexusMainMenuWidget> Menu;
	int32 Index = 0;

	UFUNCTION() void HandleClicked();
};

/** Title screen: Continue (with progress), New Game, Select Sector, Settings, Controls, Quit (ADR-024) */
UCLASS()
class UNexusMainMenuWidget : public UNexusMenuWidgetBase
{
	GENERATED_BODY()

	friend class UNexusSectorClickProxy;

public:

	/** Same path as clicking New Game (click sound, fade, StartMission). Used by the autopilot. */
	void PressStart() { HandleStart(); }

	/** True while the warm-up still image is on screen, including its cross-fade to the live scene */
	bool IsWarmupBackdropShown() const { return Backdrop != nullptr; }

protected:

	virtual void Build() override;
	virtual void HandleBack() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION() void HandleStart();
	UFUNCTION() void HandleContinue();
	UFUNCTION() void HandleSectors();
	UFUNCTION() void HandleSettings();
	UFUNCTION() void HandleControls();
	UFUNCTION() void HandleQuit();
	UFUNCTION() void HandleSectorsBack();

private:

	void ShowMain();

	/** Page 3: one button per campaign level; locked ones are disabled */
	void BuildSectorPage();

	/** Fades to black, then runs Travel (every way out of the menu into a level) */
	void BeginTravel(TFunction<void(class UNexusGameInstance*)> Travel);

	/** Sector select buttons call this with their level index */
	void HandleSectorChosen(int32 Index);

	/**
	 *  Warm-up backdrop (ADR-022): while the pipeline warm-up keeps the live scene black, the menu shows a real capture
	 *  of the same view (UNexusGameData::MenuBackdrop). When the scene is ready it cross-fades to the live scene.
	 */
	void BuildWarmupBackdrop(UCanvasPanel* Root);

	UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> Switcher;
	UPROPERTY(Transient) TObjectPtr<UNexusSettingsPanel> SettingsPanel;
	UPROPERTY(Transient) TObjectPtr<UNexusControlsPanel> ControlsPanel;
	UPROPERTY(Transient) TObjectPtr<UWidget> StartButton;
	UPROPERTY(Transient) TObjectPtr<UWidget> SectorPage;
	UPROPERTY(Transient) TObjectPtr<UWidget> SectorFirstButton;
	UPROPERTY(Transient) TObjectPtr<UWidget> MainDefaultFocus;
	UPROPERTY(Transient) TArray<TObjectPtr<UNexusSectorClickProxy>> SectorProxies;
	UPROPERTY(Transient) TObjectPtr<UWidget> Backdrop;
	UPROPERTY(Transient) TObjectPtr<UImage> BackdropImage;
	float BackdropOpacity = 1.0f;
	float BackdropBrightness = 1.0f;
	double BackdropShownAt = 0.0;
	bool bBackdropRevealing = false;
	bool bStarting = false;
};

/** In-game pause: Resume, Restart Sector, Settings, Controls, Main Menu, Quit */
UCLASS()
class UNexusPauseMenuWidget : public UNexusMenuWidgetBase
{
	GENERATED_BODY()

protected:

	virtual void Build() override;
	virtual void HandleBack() override;
	/** Refreshes the sector line and the current objective each time the menu opens */
	virtual void NativeConstruct() override;

	UFUNCTION() void HandleResume();
	UFUNCTION() void HandleRestart();
	UFUNCTION() void HandleSettings();
	UFUNCTION() void HandleControls();
	UFUNCTION() void HandleMainMenu();
	UFUNCTION() void HandleQuit();

private:

	void ShowMain();
	/** The sector and objective lines show on the main pause page only */
	void UpdateInfoLines();

	UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> Switcher;
	UPROPERTY(Transient) TObjectPtr<UNexusSettingsPanel> SettingsPanel;
	UPROPERTY(Transient) TObjectPtr<UNexusControlsPanel> ControlsPanel;
	UPROPERTY(Transient) TObjectPtr<UWidget> ResumeButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PausedTitle;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SectorText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ObjectiveText;
};

/**
 *  Level results (ADR-024). A level that is not the last shows SECTOR n / N SECURED with Next Sector, Replay Sector and
 *  Main Menu. The last level shows MISSION COMPLETE with the run's totals, Play Again and Main Menu.
 */
UCLASS()
class UNexusEndScreenWidget : public UNexusMenuWidgetBase
{
	GENERATED_BODY()

public:

	void SetResult(const FNexusLevelResult& Result);

	/** Same path as clicking Next Sector (or Play Again on the final screen). Used by the autopilot's campaign runs. */
	void PressPrimary() { HandlePrimary(); }

	bool IsFinalScreen() const { return bFinal; }

protected:

	virtual void Build() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION() void HandlePrimary();
	UFUNCTION() void HandleReplay();
	UFUNCTION() void HandleMainMenu();

private:

	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeaderText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> EpilogueText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatsText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PrimaryLabel;
	UPROPERTY(Transient) TObjectPtr<UWidget> ReplayButton;
	UPROPERTY(Transient) TObjectPtr<UWidget> ContentRoot;
	float Elapsed = 0.0f;
	bool bFinal = true;
	bool bLeaving = false;
};

/**
 *  Shown over the warm-up's black hold while a level's shaders get ready (ADR-024): the sector number, its title and
 *  one line about it, so a level load reads as a briefing rather than a black screen. Removed when the scene is ready.
 */
UCLASS()
class UNexusLoadingCardWidget : public UNexusMenuWidgetBase
{
	GENERATED_BODY()

public:

	/** Starts the fade-out; the card removes itself when done */
	void Dismiss() { bDismissing = true; }

protected:

	virtual void Build() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:

	float Opacity = 1.0f;
	bool bDismissing = false;
};
