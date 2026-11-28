// NEXUS: Beyond the Future

#include "NexusMainMenuWidget.h"
#include "NexusUI.h"
#include "NexusGameInstance.h"
#include "NexusPlayerController.h"
#include "NexusGradient.h"
#include "NexusGameData.h"
#include "NexusWarmupComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/VerticalBox.h"
#include "Components/SizeBox.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/Texture2D.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "NexusMainMenu"

using namespace NexusUI;

namespace
{
	/** Wraps content in a fixed-width box */
	USizeBox* Fixed(UWidgetTree* Tree, UWidget* Content, float Width)
	{
		USizeBox* Size = Tree->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(Width);
		Size->SetContent(Content);
		return Size;
	}
}

// ---------------------------------------------------------------------------
// Main menu
// ---------------------------------------------------------------------------

void UNexusMainMenuWidget::Build()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	BuildWarmupBackdrop(Root);   // bottom of the stack, under the shade

	// Left-side readability gradient: dark behind the title and buttons, fading out over the gateway instead of the
	// hard edge the former flat band drew through the portal
	const FLinearColor ShadeColor(0.0f, 0.005f, 0.015f, 1.0f);
	UNexusGradient* Shade = WidgetTree->ConstructWidget<UNexusGradient>();
	Shade->SetStops({ { 0.0f, ShadeColor.CopyWithNewOpacity(0.62f) }, { 0.55f, ShadeColor.CopyWithNewOpacity(0.55f) }, { 1.0f, ShadeColor.CopyWithNewOpacity(0.0f) } });
	Place(Root, Shade, FAnchors(0, 0, 0, 1), FVector2D(0, 0), FVector2D(0, 0), false, FVector2D(900, 0))->SetOffsets(FMargin(0, 0, 900, 0));

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Place(Root, Column, FAnchors(0.0f, 0.5f), FVector2D(0.0f, 0.5f), FVector2D(110, 0));

	AddV(Column, Text(WidgetTree, LOCTEXT("Title", "NEXUS"), 96, Color::Text, TEXT("Bold"), 300), FMargin(0), HAlign_Left);
	AddV(Column, Text(WidgetTree, LOCTEXT("Subtitle", "BEYOND THE FUTURE"), 24, Color::Cyan, TEXT("Regular"), 600), FMargin(4, 0, 0, 0), HAlign_Left);
	AddV(Column, ColorRect(WidgetTree, Color::CyanDim, FVector2D(460, 2)), FMargin(4, 18, 0, 30), HAlign_Left);

	Switcher = WidgetTree->ConstructWidget<UWidgetSwitcher>();
	AddV(Column, Switcher, FMargin(0), HAlign_Left);

	// Page 0: main buttons
	UVerticalBox* Buttons = WidgetTree->ConstructWidget<UVerticalBox>();
	UButton* Start = MakeMenuButton(LOCTEXT("Start", "START MISSION"));
	UButton* Settings = MakeMenuButton(LOCTEXT("Settings", "SETTINGS"));
	UButton* Controls = MakeMenuButton(LOCTEXT("Controls", "CONTROLS"));
	UButton* Quit = MakeMenuButton(LOCTEXT("Quit", "QUIT"));
	Start->OnClicked.AddDynamic(this, &UNexusMainMenuWidget::HandleStart);
	Settings->OnClicked.AddDynamic(this, &UNexusMainMenuWidget::HandleSettings);
	Controls->OnClicked.AddDynamic(this, &UNexusMainMenuWidget::HandleControls);
	Quit->OnClicked.AddDynamic(this, &UNexusMainMenuWidget::HandleQuit);
	for (UButton* Btn : { Start, Settings, Controls, Quit })
	{
		AddV(Buttons, Fixed(WidgetTree, Btn, 340.0f), FMargin(0, 0, 0, 10), HAlign_Left);
	}
	Switcher->AddChild(Buttons);
	StartButton = Start;
	DefaultFocusWidget = Start;

	// Page 1: settings, Page 2: controls
	SettingsPanel = CreateWidget<UNexusSettingsPanel>(GetOwningPlayer(), UNexusSettingsPanel::StaticClass());
	SettingsPanel->OnBack.BindUObject(this, &UNexusMainMenuWidget::ShowMain);
	Switcher->AddChild(SettingsPanel);
	ControlsPanel = CreateWidget<UNexusControlsPanel>(GetOwningPlayer(), UNexusControlsPanel::StaticClass());
	ControlsPanel->OnBack.BindUObject(this, &UNexusMainMenuWidget::ShowMain);
	Switcher->AddChild(ControlsPanel);

	// Footer
	Place(Root, Text(WidgetTree,
		LOCTEXT("Footer", "Restore three power stations. Evade district security. Open the gateway.\nUnreal Engine 5.8 vertical slice"),
		13, Color::TextDim, TEXT("Regular")), FAnchors(0.0f, 1.0f), FVector2D(0.0f, 1.0f), FVector2D(110, -40));
}

void UNexusMainMenuWidget::BuildWarmupBackdrop(UCanvasPanel* Root)
{
	const UNexusGameData* Data = UNexusGameData::Get();
	APlayerController* PC = GetOwningPlayer();
	UNexusWarmupComponent* Warmup = PC ? PC->FindComponentByClass<UNexusWarmupComponent>() : nullptr;
	if (!Data || !Data->MenuBackdrop || !Warmup || Warmup->IsSceneReady())
	{
		return;
	}

	// Framed like the camera: the engine keeps the vertical field of view (AspectRatio_MaintainYFOV), so the 16:9
	// still is scaled to the screen height. Narrower screens crop its sides; wider ones show the live scene (black
	// during the warm-up) beside it.
	BackdropImage = WidgetTree->ConstructWidget<UImage>();
	BackdropImage->SetBrushFromTexture(Data->MenuBackdrop, true);
	UScaleBox* Fill = WidgetTree->ConstructWidget<UScaleBox>();
	Fill->SetStretch(EStretch::ScaleToFitY);
	Fill->SetContent(BackdropImage);
	Fill->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* FillSlot = Root->AddChildToCanvas(Fill))
	{
		FillSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		FillSlot->SetOffsets(FMargin(0.0f));
	}
	Backdrop = Fill;
	BackdropShownAt = FPlatformTime::Seconds();

	Warmup->WhenSceneReady(FSimpleDelegate::CreateWeakLambda(this, [this]()
	{
		if (bStarting)
		{
			return;   // Start Mission was pressed first: the still keeps fading to black (NativeTick)
		}
		// The live view now matches the still (the menu camera holds its start pose until this moment): drop the
		// warm-up's black camera fade at once and fade the still out instead, a cross-fade without a dip to black
		if (APlayerController* Owner = GetOwningPlayer(); Owner && Owner->PlayerCameraManager)
		{
			Owner->PlayerCameraManager->StopCameraFade();
		}
		bBackdropRevealing = true;
		if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
		{
			GI->Trace(FString::Printf(TEXT("menu warm-up backdrop shown for %.1f s, cross-fading to the live scene"),
				FPlatformTime::Seconds() - BackdropShownAt));
		}
	}));
}

void UNexusMainMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!Backdrop)
	{
		return;
	}
	if (bStarting)
	{
		// Start Mission while the still is up: darken it like the camera fade it covers
		BackdropBrightness = FMath::Max(0.0f, BackdropBrightness - NexusUI::FrameDelta(InDeltaTime) / 0.6f);
		BackdropImage->SetColorAndOpacity(FLinearColor(BackdropBrightness, BackdropBrightness, BackdropBrightness, 1.0f));
	}
	else if (bBackdropRevealing)
	{
		constexpr float CrossFadeTime = 1.2f;
		BackdropOpacity = FMath::Max(0.0f, BackdropOpacity - NexusUI::FrameDelta(InDeltaTime) / CrossFadeTime);
		Backdrop->SetRenderOpacity(BackdropOpacity);
		if (BackdropOpacity <= 0.0f)
		{
			Backdrop->RemoveFromParent();
			Backdrop = nullptr;
			BackdropImage = nullptr;
		}
	}
}

void UNexusMainMenuWidget::ShowMain()
{
	Switcher->SetActiveWidgetIndex(0);
	FocusDefault();
}

void UNexusMainMenuWidget::HandleBack()
{
	if (Switcher && Switcher->GetActiveWidgetIndex() != 0)
	{
		ShowMain();
	}
}

void UNexusMainMenuWidget::HandleStart()
{
	if (bStarting)
	{
		return;
	}
	bStarting = true;
	PlayClickSound();
	if (APlayerController* PC = GetOwningPlayer(); PC && PC->PlayerCameraManager)
	{
		PC->PlayerCameraManager->StartCameraFade(0.0f, 1.0f, 0.6f, FLinearColor::Black, false, true);
	}
	FTimerHandle Handle;
	GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
		{
			GI->StartMission();
		}
	}), 0.65f, false);
}

void UNexusMainMenuWidget::HandleSettings()
{
	PlayClickSound();
	SettingsPanel->RefreshFromSettings();
	Switcher->SetActiveWidget(SettingsPanel);
	SettingsPanel->FocusDefault();
}

void UNexusMainMenuWidget::HandleControls()
{
	PlayClickSound();
	Switcher->SetActiveWidget(ControlsPanel);
	ControlsPanel->FocusDefault();
}

void UNexusMainMenuWidget::HandleQuit()
{
	PlayClickSound();
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->QuitToDesktop();
	}
}

// ---------------------------------------------------------------------------
// Pause menu
// ---------------------------------------------------------------------------

void UNexusPauseMenuWidget::Build()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	UImage* Dim = ColorRect(WidgetTree, FLinearColor(0.0f, 0.005f, 0.015f, 0.72f), FVector2D(8, 8));
	Place(Root, Dim, FAnchors(0, 0, 1, 1), FVector2D::ZeroVector, FVector2D::ZeroVector, false)->SetOffsets(FMargin(0));

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Place(Root, Column, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);

	AddV(Column, Text(WidgetTree, LOCTEXT("Paused", "PAUSED"), 40, Color::Cyan, TEXT("Bold"), 400), FMargin(0, 0, 0, 24), HAlign_Center);

	Switcher = WidgetTree->ConstructWidget<UWidgetSwitcher>();
	AddV(Column, Switcher, FMargin(0), HAlign_Center);

	UVerticalBox* Buttons = WidgetTree->ConstructWidget<UVerticalBox>();
	UButton* Resume = MakeMenuButton(LOCTEXT("Resume", "RESUME"));
	UButton* Restart = MakeMenuButton(LOCTEXT("Restart", "RESTART MISSION"));
	UButton* Settings = MakeMenuButton(LOCTEXT("Settings", "SETTINGS"));
	UButton* Controls = MakeMenuButton(LOCTEXT("Controls", "CONTROLS"));
	UButton* Menu = MakeMenuButton(LOCTEXT("MainMenu", "MAIN MENU"));
	UButton* Quit = MakeMenuButton(LOCTEXT("QuitDesktop", "QUIT TO DESKTOP"));
	Resume->OnClicked.AddDynamic(this, &UNexusPauseMenuWidget::HandleResume);
	Restart->OnClicked.AddDynamic(this, &UNexusPauseMenuWidget::HandleRestart);
	Settings->OnClicked.AddDynamic(this, &UNexusPauseMenuWidget::HandleSettings);
	Controls->OnClicked.AddDynamic(this, &UNexusPauseMenuWidget::HandleControls);
	Menu->OnClicked.AddDynamic(this, &UNexusPauseMenuWidget::HandleMainMenu);
	Quit->OnClicked.AddDynamic(this, &UNexusPauseMenuWidget::HandleQuit);
	for (UButton* Btn : { Resume, Restart, Settings, Controls, Menu, Quit })
	{
		AddV(Buttons, Fixed(WidgetTree, Btn, 360.0f), FMargin(0, 0, 0, 10), HAlign_Center);
	}
	Switcher->AddChild(Buttons);
	ResumeButton = Resume;
	DefaultFocusWidget = Resume;

	SettingsPanel = CreateWidget<UNexusSettingsPanel>(GetOwningPlayer(), UNexusSettingsPanel::StaticClass());
	SettingsPanel->OnBack.BindUObject(this, &UNexusPauseMenuWidget::ShowMain);
	Switcher->AddChild(SettingsPanel);
	ControlsPanel = CreateWidget<UNexusControlsPanel>(GetOwningPlayer(), UNexusControlsPanel::StaticClass());
	ControlsPanel->OnBack.BindUObject(this, &UNexusPauseMenuWidget::ShowMain);
	Switcher->AddChild(ControlsPanel);
}

void UNexusPauseMenuWidget::ShowMain()
{
	Switcher->SetActiveWidgetIndex(0);
	FocusDefault();
}

void UNexusPauseMenuWidget::HandleBack()
{
	if (Switcher && Switcher->GetActiveWidgetIndex() != 0)
	{
		ShowMain();
	}
	else
	{
		HandleResume();
	}
}

void UNexusPauseMenuWidget::HandleResume()
{
	PlayClickSound();
	if (ANexusPlayerController* PC = Cast<ANexusPlayerController>(GetOwningPlayer()))
	{
		Switcher->SetActiveWidgetIndex(0);
		PC->ResumeGame();
	}
}

void UNexusPauseMenuWidget::HandleRestart()
{
	PlayClickSound();
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->StartMission();
	}
}

void UNexusPauseMenuWidget::HandleSettings()
{
	PlayClickSound();
	SettingsPanel->RefreshFromSettings();
	Switcher->SetActiveWidget(SettingsPanel);
	SettingsPanel->FocusDefault();
}

void UNexusPauseMenuWidget::HandleControls()
{
	PlayClickSound();
	Switcher->SetActiveWidget(ControlsPanel);
	ControlsPanel->FocusDefault();
}

void UNexusPauseMenuWidget::HandleMainMenu()
{
	PlayClickSound();
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->ReturnToMainMenu();
	}
}

void UNexusPauseMenuWidget::HandleQuit()
{
	PlayClickSound();
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->QuitToDesktop();
	}
}

// ---------------------------------------------------------------------------
// End screen
// ---------------------------------------------------------------------------

void UNexusEndScreenWidget::Build()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	UImage* Background = ColorRect(WidgetTree, FLinearColor(0.004f, 0.012f, 0.03f, 0.94f), FVector2D(8, 8));
	Place(Root, Background, FAnchors(0, 0, 1, 1), FVector2D::ZeroVector, FVector2D::ZeroVector, false)->SetOffsets(FMargin(0));

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Place(Root, Column, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);
	ContentRoot = Column;
	ContentRoot->SetRenderOpacity(0.0f);

	AddV(Column, Text(WidgetTree, LOCTEXT("Complete", "MISSION COMPLETE"), 18, Color::Yellow, TEXT("Bold"), 500), FMargin(0, 0, 0, 6), HAlign_Center);
	AddV(Column, Text(WidgetTree, LOCTEXT("Restored", "SIGNAL RESTORED"), 56, Color::Text, TEXT("Bold"), 300), FMargin(0), HAlign_Center);
	AddV(Column, Text(WidgetTree, LOCTEXT("Epilogue", "The NEXUS gateway is open. Whatever lies beyond the future is waiting."), 18, Color::Cyan, TEXT("Regular")), FMargin(0, 8, 0, 24), HAlign_Center);
	AddV(Column, ColorRect(WidgetTree, Color::CyanDim, FVector2D(520, 2)), FMargin(0, 0, 0, 20), HAlign_Center);

	StatsText = Text(WidgetTree, FText::GetEmpty(), 18, Color::Text, TEXT("Regular"), 40);
	StatsText->SetJustification(ETextJustify::Center);
	AddV(Column, StatsText, FMargin(0, 0, 0, 28), HAlign_Center);

	UButton* Again = MakeMenuButton(LOCTEXT("PlayAgain", "PLAY AGAIN"));
	UButton* Menu = MakeMenuButton(LOCTEXT("MainMenu", "MAIN MENU"));
	Again->OnClicked.AddDynamic(this, &UNexusEndScreenWidget::HandleRestart);
	Menu->OnClicked.AddDynamic(this, &UNexusEndScreenWidget::HandleMainMenu);
	AddV(Column, Fixed(WidgetTree, Again, 340.0f), FMargin(0, 0, 0, 10), HAlign_Center);
	AddV(Column, Fixed(WidgetTree, Menu, 340.0f), FMargin(0), HAlign_Center);
	DefaultFocusWidget = Again;
}

void UNexusEndScreenWidget::SetStats(const FNexusMissionStats& Stats)
{
	if (!StatsText)
	{
		return;
	}
	const FString Lines = FString::Printf(
		TEXT("Mission time   %s\nPower stations   %d / %d\nSecurity units disabled   %d\nData logs recovered   %d / %d\nSystem reboots   %d"),
		*FormatTime(Stats.ElapsedSeconds), Stats.NodesActivated, Stats.NodesTotal, Stats.EnemiesDisabled, Stats.LogsFound, Stats.LogsTotal, Stats.Respawns);
	StatsText->SetText(FText::FromString(Lines));
}

void UNexusEndScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Elapsed += NexusUI::FrameDelta(InDeltaTime);
	if (ContentRoot)
	{
		ContentRoot->SetRenderOpacity(FMath::Clamp(Elapsed / 1.2f, 0.0f, 1.0f));
	}
}

void UNexusEndScreenWidget::HandleRestart()
{
	PlayClickSound();
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->StartMission();
	}
}

void UNexusEndScreenWidget::HandleMainMenu()
{
	PlayClickSound();
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->ReturnToMainMenu();
	}
}

#undef LOCTEXT_NAMESPACE
