// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "NexusMenuWidgets.h"
#include "NexusTypes.h"
#include "NexusMainMenuWidget.generated.h"

class UWidgetSwitcher;
class UNexusSettingsPanel;
class UNexusControlsPanel;

/** Title screen: Start Mission, Settings, Controls, Quit */
UCLASS()
class UNexusMainMenuWidget : public UNexusMenuWidgetBase
{
	GENERATED_BODY()

public:

	/** Same path as clicking Start Mission (click sound, fade, StartMission). Used by the autopilot. */
	void PressStart() { HandleStart(); }

protected:

	virtual void Build() override;
	virtual void HandleBack() override;

	UFUNCTION() void HandleStart();
	UFUNCTION() void HandleSettings();
	UFUNCTION() void HandleControls();
	UFUNCTION() void HandleQuit();

private:

	void ShowMain();

	UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> Switcher;
	UPROPERTY(Transient) TObjectPtr<UNexusSettingsPanel> SettingsPanel;
	UPROPERTY(Transient) TObjectPtr<UNexusControlsPanel> ControlsPanel;
	UPROPERTY(Transient) TObjectPtr<UWidget> StartButton;
	bool bStarting = false;
};

/** In-game pause: Resume, Restart, Settings, Controls, Main Menu, Quit */
UCLASS()
class UNexusPauseMenuWidget : public UNexusMenuWidgetBase
{
	GENERATED_BODY()

protected:

	virtual void Build() override;
	virtual void HandleBack() override;

	UFUNCTION() void HandleResume();
	UFUNCTION() void HandleRestart();
	UFUNCTION() void HandleSettings();
	UFUNCTION() void HandleControls();
	UFUNCTION() void HandleMainMenu();
	UFUNCTION() void HandleQuit();

private:

	void ShowMain();

	UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> Switcher;
	UPROPERTY(Transient) TObjectPtr<UNexusSettingsPanel> SettingsPanel;
	UPROPERTY(Transient) TObjectPtr<UNexusControlsPanel> ControlsPanel;
	UPROPERTY(Transient) TObjectPtr<UWidget> ResumeButton;
};

/** Mission results with Play Again / Main Menu */
UCLASS()
class UNexusEndScreenWidget : public UNexusMenuWidgetBase
{
	GENERATED_BODY()

public:

	void SetStats(const FNexusMissionStats& Stats);

protected:

	virtual void Build() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION() void HandleRestart();
	UFUNCTION() void HandleMainMenu();

private:

	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatsText;
	UPROPERTY(Transient) TObjectPtr<UWidget> ContentRoot;
	float Elapsed = 0.0f;
};
