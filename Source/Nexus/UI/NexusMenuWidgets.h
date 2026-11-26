// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NexusMenuWidgets.generated.h"

class UButton;
class UTextBlock;
class USlider;
class UCheckBox;
class UWidgetSwitcher;
class UVerticalBox;

/** Shared behavior for focusable menu screens: default focus, UI sounds, Escape/B = back */
UCLASS(Abstract)
class UNexusMenuWidgetBase : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Gives keyboard/gamepad focus to the primary button */
	void FocusDefault();

protected:

	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	/** Subclasses build their widget tree here */
	virtual void Build() {}

	/** Escape / gamepad B */
	virtual void HandleBack() {}

	/** Creates a styled button wired to hover/click sounds */
	UButton* MakeMenuButton(const FText& Label, UTextBlock** OutLabel = nullptr);

	UFUNCTION() void PlayHoverSound();
	void PlayClickSound();

	UPROPERTY(Transient) TObjectPtr<UWidget> DefaultFocusWidget;
};

/** Settings panel embedded in the main and pause menus. Every control applies and saves immediately. */
UCLASS()
class UNexusSettingsPanel : public UNexusMenuWidgetBase
{
	GENERATED_BODY()

public:

	DECLARE_DELEGATE(FOnBack);
	FOnBack OnBack;

	/** Re-reads current values into the controls */
	void RefreshFromSettings();

protected:

	virtual void Build() override;
	virtual void HandleBack() override;

	UFUNCTION() void HandleVolumeChanged(float Value);
	UFUNCTION() void HandleSensitivityChanged(float Value);
	UFUNCTION() void HandleInvertChanged(bool bChecked);
	UFUNCTION() void HandleQualityClicked();
	UFUNCTION() void HandleWindowClicked();
	UFUNCTION() void HandleBackClicked();

private:

	void UpdateLabels();

	UPROPERTY(Transient) TObjectPtr<USlider> VolumeSlider;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VolumeValue;
	UPROPERTY(Transient) TObjectPtr<USlider> SensitivitySlider;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SensitivityValue;
	UPROPERTY(Transient) TObjectPtr<UCheckBox> InvertCheck;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> QualityLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> WindowLabel;
	bool bRefreshing = false;
};

/** Static list of controls (keyboard/mouse and gamepad) */
UCLASS()
class UNexusControlsPanel : public UNexusMenuWidgetBase
{
	GENERATED_BODY()

public:

	DECLARE_DELEGATE(FOnBack);
	FOnBack OnBack;

protected:

	virtual void Build() override;
	virtual void HandleBack() override;

	UFUNCTION() void HandleBackClicked();
};
