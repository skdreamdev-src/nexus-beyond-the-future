// NEXUS: Beyond the Future

#include "NexusMenuWidgets.h"
#include "NexusUI.h"
#include "NexusGameInstance.h"
#include "NexusGameData.h"
#include "NexusVisuals.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Slider.h"
#include "Components/CheckBox.h"
#include "Components/VerticalBox.h"
#include "Components/HorizontalBox.h"
#include "Components/SizeBox.h"
#include "Input/Reply.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Framework/Application/SlateApplication.h"

#define LOCTEXT_NAMESPACE "NexusMenus"

using namespace NexusUI;

// ---------------------------------------------------------------------------
// Base
// ---------------------------------------------------------------------------

void UNexusMenuWidgetBase::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Build();
	}
}

void UNexusMenuWidgetBase::FocusDefault()
{
	if (DefaultFocusWidget)
	{
		DefaultFocusWidget->SetKeyboardFocus();
	}
	else
	{
		SetKeyboardFocus();
	}
}

void UNexusMenuWidgetBase::EnterMenuInput()
{
	APlayerController* PC = GetOwningPlayer();
	if (!PC)
	{
		return;
	}
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(DefaultFocusWidget ? DefaultFocusWidget->TakeWidget() : TakeWidget());
	PC->SetInputMode(Mode);
	PC->SetShowMouseCursor(true);
	// The UI-only mode releases the viewport's mouse capture through a reply Slate applies on the viewport's next input
	// event, and with the capture still held that event can be the player's first click, which then reaches the
	// viewport instead of the button under the cursor. Two one-off UI flow failures looked like this (ADR-030).
	// Release the capture now.
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().ReleaseAllPointerCapture();
	}
	FocusDefault();
}

FReply UNexusMenuWidgetBase::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right)
	{
		HandleBack();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

UButton* UNexusMenuWidgetBase::MakeMenuButton(const FText& Label, UTextBlock** OutLabel)
{
	UButton* Btn = Button(WidgetTree, Label, OutLabel);
	Btn->OnHovered.AddDynamic(this, &UNexusMenuWidgetBase::PlayHoverSound);
	RegisterFocusable(Btn);
	return Btn;
}

void UNexusMenuWidgetBase::RegisterFocusable(UWidget* Widget)
{
	if (Widget)
	{
		Focusables.AddUnique(Widget);
	}
}

void UNexusMenuWidgetBase::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Keyboard and gamepad players need to see the selected control; Slate draws no visible focus for these
	// styles (found by the UI flow QA, ADR-021). Only a change of focus touches the styles.
	UWidget* Focused = nullptr;
	for (UWidget* Widget : Focusables)
	{
		if (Widget && Widget->HasKeyboardFocus())
		{
			Focused = Widget;
			break;
		}
	}
	if (Focused != Highlighted.Get())
	{
		SetHighlighted(Highlighted.Get(), false);
		SetHighlighted(Focused, true);
		Highlighted = Focused;
	}
}

void UNexusMenuWidgetBase::SetHighlighted(UWidget* Widget, bool bOn)
{
	if (UButton* Btn = Cast<UButton>(Widget))
	{
		Btn->SetStyle(ButtonStyle(bOn));
	}
	else if (USlider* Slider = Cast<USlider>(Widget))
	{
		Slider->SetSliderBarColor(bOn ? Color::Cyan : Color::CyanDim);
		Slider->SetSliderHandleColor(bOn ? FLinearColor::White : Color::Cyan);
	}
	else if (UCheckBox* Box = Cast<UCheckBox>(Widget))
	{
		if (!CheckBoxStyle.IsSet())
		{
			CheckBoxStyle = Box->GetWidgetStyle();
		}
		FCheckBoxStyle Style = CheckBoxStyle.GetValue();
		if (bOn)
		{
			Style.UncheckedImage = Style.UncheckedHoveredImage;
			Style.CheckedImage = Style.CheckedHoveredImage;
			Style.UndeterminedImage = Style.UndeterminedHoveredImage;
		}
		Box->SetWidgetStyle(Style);
	}
}

void UNexusMenuWidgetBase::PlayHoverSound()
{
	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::Play2D(this, Data->UIHover, 0.35f);
	}
}

void UNexusMenuWidgetBase::PlayClickSound()
{
	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::Play2D(this, Data->UIClick, 0.6f);
	}
}

// ---------------------------------------------------------------------------
// Settings
// ---------------------------------------------------------------------------

namespace
{
	FText QualityName(int32 Level)
	{
		switch (Level)
		{
		case 0: return LOCTEXT("Low", "LOW");
		case 1: return LOCTEXT("Medium", "MEDIUM");
		case 2: return LOCTEXT("High", "HIGH");
		default: return LOCTEXT("Epic", "EPIC");
		}
	}
}

void UNexusSettingsPanel::Build()
{
	UBorder* Root = Panel(WidgetTree, Color::PanelSolid, Color::CyanDim, FMargin(28, 24), 8);
	WidgetTree->RootWidget = Root;
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	Root->SetContent(Box);

	AddV(Box, Text(WidgetTree, LOCTEXT("SettingsTitle", "SETTINGS"), 26, Color::Cyan, TEXT("Bold"), 250), FMargin(0, 0, 0, 18));

	auto AddRow = [this, Box](const FText& Label, UWidget* Control, UWidget* Value)
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		USizeBox* LabelSize = WidgetTree->ConstructWidget<USizeBox>();
		LabelSize->SetWidthOverride(220.0f);
		LabelSize->SetContent(Text(WidgetTree, Label, 16, Color::Text, TEXT("Regular"), 40));
		AddH(Row, LabelSize);
		USizeBox* ControlSize = WidgetTree->ConstructWidget<USizeBox>();
		ControlSize->SetWidthOverride(260.0f);
		ControlSize->SetContent(Control);
		AddH(Row, ControlSize);
		if (Value)
		{
			AddH(Row, Value, FMargin(14, 0, 0, 0));
		}
		AddV(Box, Row, FMargin(0, 6));
	};

	VolumeSlider = WidgetTree->ConstructWidget<USlider>();
	VolumeSlider->SetMinValue(0.0f);
	VolumeSlider->SetMaxValue(1.0f);
	VolumeSlider->SetStepSize(0.05f);
	VolumeSlider->SetSliderBarColor(Color::CyanDim);
	VolumeSlider->SetSliderHandleColor(Color::Cyan);
	VolumeSlider->OnValueChanged.AddDynamic(this, &UNexusSettingsPanel::HandleVolumeChanged);
	RegisterFocusable(VolumeSlider);
	VolumeValue = Text(WidgetTree, FText::GetEmpty(), 15, Color::TextDim);
	AddRow(LOCTEXT("Volume", "Master volume"), VolumeSlider, VolumeValue);

	SensitivitySlider = WidgetTree->ConstructWidget<USlider>();
	// The clamp's range, so any saved value sits on the slider where its label says
	SensitivitySlider->SetMinValue(UNexusGameInstance::MinLookSensitivity);
	SensitivitySlider->SetMaxValue(UNexusGameInstance::MaxLookSensitivity);
	SensitivitySlider->SetStepSize(0.05f);
	SensitivitySlider->SetSliderBarColor(Color::CyanDim);
	SensitivitySlider->SetSliderHandleColor(Color::Cyan);
	SensitivitySlider->OnValueChanged.AddDynamic(this, &UNexusSettingsPanel::HandleSensitivityChanged);
	RegisterFocusable(SensitivitySlider);
	SensitivityValue = Text(WidgetTree, FText::GetEmpty(), 15, Color::TextDim);
	AddRow(LOCTEXT("Sensitivity", "Look sensitivity"), SensitivitySlider, SensitivityValue);

	InvertCheck = WidgetTree->ConstructWidget<UCheckBox>();
	InvertCheck->OnCheckStateChanged.AddDynamic(this, &UNexusSettingsPanel::HandleInvertChanged);
	RegisterFocusable(InvertCheck);
	AddRow(LOCTEXT("Invert", "Invert look Y"), InvertCheck, nullptr);

	// Second checkbox: the UI flow QA finds the boxes in this order (0 = invert, 1 = vibration)
	VibrationCheck = WidgetTree->ConstructWidget<UCheckBox>();
	VibrationCheck->OnCheckStateChanged.AddDynamic(this, &UNexusSettingsPanel::HandleVibrationChanged);
	RegisterFocusable(VibrationCheck);
	AddRow(LOCTEXT("Vibration", "Vibration"), VibrationCheck, nullptr);

	// Difficulty first among the buttons: it changes the game, the two below change the picture (ADR-032)
	UTextBlock* DifficultyText = nullptr;
	DifficultyButton = MakeMenuButton(FText::GetEmpty(), &DifficultyText);
	DifficultyLabel = DifficultyText;
	DifficultyButton->OnClicked.AddDynamic(this, &UNexusSettingsPanel::HandleDifficultyClicked);
	DifficultyValue = Text(WidgetTree, FText::GetEmpty(), 15, Color::TextDim);
	AddRow(LOCTEXT("Difficulty", "Difficulty"), DifficultyButton, DifficultyValue);

	UTextBlock* QualityText = nullptr;
	QualityButton = MakeMenuButton(FText::GetEmpty(), &QualityText);
	QualityLabel = QualityText;
	QualityButton->OnClicked.AddDynamic(this, &UNexusSettingsPanel::HandleQualityClicked);
	AddRow(LOCTEXT("Quality", "Graphics quality"), QualityButton, nullptr);

	UTextBlock* WindowText = nullptr;
	UButton* WindowButton = MakeMenuButton(FText::GetEmpty(), &WindowText);
	WindowLabel = WindowText;
	WindowButton->OnClicked.AddDynamic(this, &UNexusSettingsPanel::HandleWindowClicked);
	AddRow(LOCTEXT("Window", "Display mode"), WindowButton, nullptr);

	AddV(Box, Text(WidgetTree, LOCTEXT("SettingsNote", "Changes apply immediately and are saved."), 12, Color::TextDim, TEXT("Italic")), FMargin(0, 12, 0, 12));

	UButton* BackButton = MakeMenuButton(LOCTEXT("Back", "BACK"));
	BackButton->OnClicked.AddDynamic(this, &UNexusSettingsPanel::HandleBackClicked);
	AddV(Box, BackButton);

	DefaultFocusWidget = VolumeSlider;
	RefreshFromSettings();
}

void UNexusSettingsPanel::RefreshFromSettings()
{
	const UNexusGameInstance* GI = UNexusGameInstance::Get(this);
	if (!GI || !VolumeSlider)
	{
		return;
	}
	bRefreshing = true;
	VolumeSlider->SetValue(GI->GetPlayerSettings().MasterVolume);
	SensitivitySlider->SetValue(GI->GetPlayerSettings().LookSensitivity);
	InvertCheck->SetIsChecked(GI->GetPlayerSettings().bInvertLookY);
	VibrationCheck->SetIsChecked(GI->GetPlayerSettings().bVibration);
	bRefreshing = false;
	UpdateLabels();
}

void UNexusSettingsPanel::UpdateLabels()
{
	const UNexusGameInstance* GI = UNexusGameInstance::Get(this);
	if (!GI)
	{
		return;
	}
	VolumeValue->SetText(FText::AsPercent(GI->GetPlayerSettings().MasterVolume));
	SensitivityValue->SetText(FText::FromString(FString::Printf(TEXT("%.2fx"), GI->GetPlayerSettings().LookSensitivity)));
	QualityLabel->SetText(QualityName(GI->GetGraphicsQuality()));
	DifficultyLabel->SetText(NexusDifficulty::Name(GI->GetDifficulty()));
	DifficultyValue->SetText(NexusDifficulty::Description(GI->GetDifficulty()));
	WindowLabel->SetText(GI->IsFullscreen() ? LOCTEXT("Fullscreen", "FULLSCREEN") : LOCTEXT("Windowed", "WINDOWED"));
}

void UNexusSettingsPanel::HandleVolumeChanged(float Value)
{
	if (bRefreshing) { return; }
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		FNexusPlayerSettings S = GI->GetPlayerSettings();
		S.MasterVolume = Value;
		GI->SetPlayerSettings(S);
		UpdateLabels();
	}
}

void UNexusSettingsPanel::HandleSensitivityChanged(float Value)
{
	if (bRefreshing) { return; }
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		FNexusPlayerSettings S = GI->GetPlayerSettings();
		S.LookSensitivity = Value;
		GI->SetPlayerSettings(S);
		UpdateLabels();
	}
}

void UNexusSettingsPanel::HandleInvertChanged(bool bChecked)
{
	if (bRefreshing) { return; }
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		FNexusPlayerSettings S = GI->GetPlayerSettings();
		S.bInvertLookY = bChecked;
		GI->SetPlayerSettings(S);
		PlayClickSound();
	}
}

void UNexusSettingsPanel::HandleVibrationChanged(bool bChecked)
{
	if (bRefreshing) { return; }
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		FNexusPlayerSettings S = GI->GetPlayerSettings();
		S.bVibration = bChecked;
		GI->SetPlayerSettings(S);
		PlayClickSound();
		// A short tick as feedback when it is turned on (gamepad only)
		if (bChecked)
		{
			UNexusGameInstance::PlayRumble(GetOwningPlayer(), 0.3f, 0.15f, false, true, false, true);
		}
	}
}

void UNexusSettingsPanel::HandleQualityClicked()
{
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->SetGraphicsQuality((GI->GetGraphicsQuality() + 1) % 4);
		PlayClickSound();
		UpdateLabels();
	}
}

void UNexusSettingsPanel::HandleDifficultyClicked()
{
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		// Easy -> Medium -> Hard -> Easy
		const int32 Next = (static_cast<int32>(GI->GetDifficulty()) + 1) % 3;
		GI->SetDifficulty(static_cast<ENexusDifficulty>(Next));
		PlayClickSound();
		UpdateLabels();
	}
}

void UNexusSettingsPanel::HandleWindowClicked()
{
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->SetFullscreen(!GI->IsFullscreen());
		PlayClickSound();
		UpdateLabels();
	}
}

void UNexusSettingsPanel::HandleBackClicked()
{
	PlayClickSound();
	OnBack.ExecuteIfBound();
}

void UNexusSettingsPanel::HandleBack()
{
	HandleBackClicked();
}

// ---------------------------------------------------------------------------
// Controls
// ---------------------------------------------------------------------------

void UNexusControlsPanel::Build()
{
	UBorder* Root = Panel(WidgetTree, Color::PanelSolid, Color::CyanDim, FMargin(28, 24), 8);
	WidgetTree->RootWidget = Root;
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	Root->SetContent(Box);

	AddV(Box, Text(WidgetTree, LOCTEXT("ControlsTitle", "CONTROLS"), 26, Color::Cyan, TEXT("Bold"), 250), FMargin(0, 0, 0, 16));

	struct FRowDef { const TCHAR* Action; const TCHAR* Keyboard; const TCHAR* Pad; };
	const FRowDef Rows[] = {
		{ TEXT("Move"), TEXT("W A S D"), TEXT("Left stick") },
		{ TEXT("Look"), TEXT("Mouse"), TEXT("Right stick") },
		{ TEXT("Jump"), TEXT("Space"), TEXT("A") },
		{ TEXT("Sprint (hold)"), TEXT("Left Shift"), TEXT("L3") },
		{ TEXT("Dodge"), TEXT("Left Ctrl"), TEXT("B") },
		{ TEXT("Strike / combo"), TEXT("Left mouse"), TEXT("X") },
		{ TEXT("Charged strike (hold)"), TEXT("Right mouse"), TEXT("Y") },
		{ TEXT("Interact"), TEXT("E"), TEXT("RB") },
		{ TEXT("Pause"), TEXT("Esc / P"), TEXT("Menu") },
	};

	auto MakeCell = [this](const FText& Content, float Width, const FLinearColor& InColor, const TCHAR* Face)
	{
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(Width);
		Size->SetContent(Text(WidgetTree, Content, 15, InColor, Face));
		return Size;
	};

	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
	AddH(Header, MakeCell(LOCTEXT("ColAction", "ACTION"), 230, Color::TextDim, TEXT("Bold")));
	// 220: at 190 the bold "KEYBOARD / MOUSE" filled its column and ran into "GAMEPAD" (ADR-021)
	AddH(Header, MakeCell(LOCTEXT("ColKeyboard", "KEYBOARD / MOUSE"), 220, Color::TextDim, TEXT("Bold")));
	AddH(Header, MakeCell(LOCTEXT("ColPad", "GAMEPAD"), 140, Color::TextDim, TEXT("Bold")));
	AddV(Box, Header, FMargin(0, 0, 0, 6));

	for (const FRowDef& Row : Rows)
	{
		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
		AddH(Line, MakeCell(FText::FromString(Row.Action), 230, Color::Text, TEXT("Regular")));
		AddH(Line, MakeCell(FText::FromString(Row.Keyboard), 220, Color::Cyan, TEXT("Bold")));
		AddH(Line, MakeCell(FText::FromString(Row.Pad), 140, Color::Cyan, TEXT("Bold")));
		AddV(Box, Line, FMargin(0, 3));
	}

	AddV(Box, Text(WidgetTree,
		LOCTEXT("ControlsTips", "Tip: security units telegraph their attacks. Watch for the amber flare, then dodge or break line of sight."),
		13, Color::TextDim, TEXT("Italic")), FMargin(0, 14, 0, 14));

	UButton* BackButton = MakeMenuButton(LOCTEXT("Back", "BACK"));
	BackButton->OnClicked.AddDynamic(this, &UNexusControlsPanel::HandleBackClicked);
	AddV(Box, BackButton);
	DefaultFocusWidget = BackButton;
}

void UNexusControlsPanel::HandleBackClicked()
{
	PlayClickSound();
	OnBack.ExecuteIfBound();
}

void UNexusControlsPanel::HandleBack()
{
	HandleBackClicked();
}

#undef LOCTEXT_NAMESPACE
