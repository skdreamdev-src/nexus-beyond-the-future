// NEXUS: Beyond the Future

#include "NexusMainMenuWidget.h"
#include "NexusUI.h"
#include "NexusGameInstance.h"
#include "NexusPlayerController.h"
#include "NexusGradient.h"
#include "NexusGameData.h"
#include "NexusWarmupComponent.h"
#include "NexusObjectiveSubsystem.h"
#include "Nexus.h"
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

	// Page 0: main buttons. CONTINUE exists only when there is progress to continue (ADR-024).
	const UNexusGameInstance* GI = UNexusGameInstance::Get(this);
	const bool bCanContinue = GI && GI->HasProgress();
	UVerticalBox* Buttons = WidgetTree->ConstructWidget<UVerticalBox>();
	UButton* Continue = bCanContinue ? MakeMenuButton(LOCTEXT("Continue", "CONTINUE")) : nullptr;
	UButton* Start = MakeMenuButton(LOCTEXT("Start", "NEW GAME"));
	UButton* Sectors = MakeMenuButton(LOCTEXT("Sectors", "SELECT SECTOR"));
	UButton* Settings = MakeMenuButton(LOCTEXT("Settings", "SETTINGS"));
	UButton* Controls = MakeMenuButton(LOCTEXT("Controls", "CONTROLS"));
	UButton* Quit = MakeMenuButton(LOCTEXT("Quit", "QUIT"));
	if (Continue)
	{
		Continue->OnClicked.AddDynamic(this, &UNexusMainMenuWidget::HandleContinue);
	}
	Start->OnClicked.AddDynamic(this, &UNexusMainMenuWidget::HandleStart);
	Sectors->OnClicked.AddDynamic(this, &UNexusMainMenuWidget::HandleSectors);
	Settings->OnClicked.AddDynamic(this, &UNexusMainMenuWidget::HandleSettings);
	Controls->OnClicked.AddDynamic(this, &UNexusMainMenuWidget::HandleControls);
	Quit->OnClicked.AddDynamic(this, &UNexusMainMenuWidget::HandleQuit);
	for (UButton* Btn : { Continue, Start, Sectors, Settings, Controls, Quit })
	{
		if (Btn)
		{
			AddV(Buttons, Fixed(WidgetTree, Btn, 340.0f), FMargin(0, 0, 0, 10), HAlign_Left);
		}
	}
	Switcher->AddChild(Buttons);
	StartButton = Start;
	MainDefaultFocus = Continue ? static_cast<UWidget*>(Continue) : static_cast<UWidget*>(Start);
	DefaultFocusWidget = MainDefaultFocus;

	// Page 1: settings, Page 2: controls, Page 3: sector select
	SettingsPanel = CreateWidget<UNexusSettingsPanel>(GetOwningPlayer(), UNexusSettingsPanel::StaticClass());
	SettingsPanel->OnBack.BindUObject(this, &UNexusMainMenuWidget::ShowMain);
	Switcher->AddChild(SettingsPanel);
	ControlsPanel = CreateWidget<UNexusControlsPanel>(GetOwningPlayer(), UNexusControlsPanel::StaticClass());
	ControlsPanel->OnBack.BindUObject(this, &UNexusMainMenuWidget::ShowMain);
	Switcher->AddChild(ControlsPanel);
	BuildSectorPage();

	// Footer
	Place(Root, Text(WidgetTree,
		LOCTEXT("Footer", "Restore the power stations. Evade the security network. Open the gateways, sector by sector.\nA game by Sude Karatas  |  Unreal Engine 5.8"),
		13, Color::TextDim, TEXT("Regular")), FAnchors(0.0f, 1.0f), FVector2D(0.0f, 1.0f), FVector2D(110, -40));
}

void UNexusMainMenuWidget::BuildSectorPage()
{
	const UNexusGameInstance* GI = UNexusGameInstance::Get(this);
	UVerticalBox* Page = WidgetTree->ConstructWidget<UVerticalBox>();
	AddV(Page, Text(WidgetTree, LOCTEXT("SectorsTitle", "SELECT SECTOR"), 22, Color::Cyan, TEXT("Bold"), 300), FMargin(0, 0, 0, 14), HAlign_Left);

	const int32 Count = GI ? GI->GetLevelCount() : 0;
	const int32 Unlocked = GI ? GI->GetHighestUnlocked() : 0;
	for (int32 i = 0; i < Count; ++i)
	{
		const FNexusCampaignLevel& Level = GI->GetLevels()[i];
		const bool bLocked = i > Unlocked;
		const float Best = GI->GetBestTime(i);
		const FString Label = FString::Printf(TEXT("%02d   %s"), i + 1, bLocked ? TEXT("LOCKED") : *Level.Title.ToUpper());
		UButton* Btn = MakeMenuButton(FText::FromString(Label));
		Btn->SetIsEnabled(!bLocked);
		UNexusSectorClickProxy* Proxy = NewObject<UNexusSectorClickProxy>(this);
		Proxy->Menu = this;
		Proxy->Index = i;
		Btn->OnClicked.AddDynamic(Proxy, &UNexusSectorClickProxy::HandleClicked);
		SectorProxies.Add(Proxy);
		AddV(Page, Fixed(WidgetTree, Btn, 460.0f), FMargin(0, 0, 0, 4), HAlign_Left);

		const FString Info = bLocked ? FString(TEXT("Complete the previous sector to unlock"))
			: Best > 0.0f ? FString::Printf(TEXT("%s   |   best %s"), *Level.Summary, *FormatTime(Best)) : Level.Summary;
		AddV(Page, Text(WidgetTree, FText::FromString(Info), 14, Color::TextDim, TEXT("Regular")), FMargin(8, 0, 0, 10), HAlign_Left);
		if (!SectorFirstButton)
		{
			SectorFirstButton = Btn;
		}
	}

	UButton* Back = MakeMenuButton(LOCTEXT("SectorsBack", "BACK"));
	Back->OnClicked.AddDynamic(this, &UNexusMainMenuWidget::HandleSectorsBack);
	AddV(Page, Fixed(WidgetTree, Back, 340.0f), FMargin(0, 8, 0, 0), HAlign_Left);
	if (!SectorFirstButton)
	{
		SectorFirstButton = Back;
	}
	SectorPage = Page;
	Switcher->AddChild(Page);
}

void UNexusSectorClickProxy::HandleClicked()
{
	if (UNexusMainMenuWidget* Owner = Menu.Get())
	{
		Owner->HandleSectorChosen(Index);
	}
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
	DefaultFocusWidget = MainDefaultFocus;
	FocusDefault();
}

void UNexusMainMenuWidget::HandleBack()
{
	if (Switcher && Switcher->GetActiveWidgetIndex() != 0)
	{
		ShowMain();
	}
}

void UNexusMainMenuWidget::BeginTravel(TFunction<void(UNexusGameInstance*)> Travel)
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
	GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, Travel]()
	{
		if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
		{
			Travel(GI);
		}
	}), 0.65f, false);
}

void UNexusMainMenuWidget::HandleStart()
{
	BeginTravel([](UNexusGameInstance* GI) { GI->StartMission(); });
}

void UNexusMainMenuWidget::HandleContinue()
{
	BeginTravel([](UNexusGameInstance* GI) { GI->ContinueCampaign(); });
}

void UNexusMainMenuWidget::HandleSectorChosen(int32 Index)
{
	BeginTravel([Index](UNexusGameInstance* GI) { GI->StartLevel(Index); });
}

void UNexusMainMenuWidget::HandleSectors()
{
	PlayClickSound();
	Switcher->SetActiveWidget(SectorPage);
	DefaultFocusWidget = SectorFirstButton;
	FocusDefault();
}

void UNexusMainMenuWidget::HandleSectorsBack()
{
	PlayClickSound();
	ShowMain();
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

	PausedTitle = Text(WidgetTree, LOCTEXT("Paused", "PAUSED"), 40, Color::Cyan, TEXT("Bold"), 400);
	AddV(Column, PausedTitle, FMargin(0, 0, 0, 10), HAlign_Center);
	// Where the player is and what to do next (filled in NativeConstruct, each time the menu opens)
	SectorText = Text(WidgetTree, FText::GetEmpty(), 16, Color::Yellow, TEXT("Bold"), 200);
	AddV(Column, SectorText, FMargin(0, 0, 0, 4), HAlign_Center);
	ObjectiveText = Text(WidgetTree, FText::GetEmpty(), 16, Color::TextDim, TEXT("Regular"));
	ObjectiveText->SetJustification(ETextJustify::Center);
	AddV(Column, ObjectiveText, FMargin(0, 0, 0, 22), HAlign_Center);

	Switcher = WidgetTree->ConstructWidget<UWidgetSwitcher>();
	AddV(Column, Switcher, FMargin(0), HAlign_Center);

	UVerticalBox* Buttons = WidgetTree->ConstructWidget<UVerticalBox>();
	UButton* Resume = MakeMenuButton(LOCTEXT("Resume", "RESUME"));
	UButton* Restart = MakeMenuButton(LOCTEXT("Restart", "RESTART SECTOR"));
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

void UNexusPauseMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (SectorText)
	{
		FString Line;
		if (const UNexusGameInstance* GI = UNexusGameInstance::Get(this))
		{
			if (const FNexusCampaignLevel* Level = GI->GetCurrentLevel())
			{
				Line = FString::Printf(TEXT("SECTOR %d / %d  —  %s  —  %s"), GI->GetCurrentLevelIndex() + 1, GI->GetLevelCount(), *Level->Title.ToUpper(),
					*NexusDifficulty::Name(GI->GetDifficulty()).ToString());
			}
		}
		SectorText->SetText(FText::FromString(Line));
	}
	if (ObjectiveText)
	{
		const UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this);
		ObjectiveText->SetText(Objectives ? Objectives->GetObjectiveText() : FText::GetEmpty());
	}
	UpdateInfoLines();
}

void UNexusPauseMenuWidget::UpdateInfoLines()
{
	// Only on the main pause page: the settings and controls pages are taller and carry their own titles, and with these
	// lines the column reached up into the HUD's announcement banner (the fullscreen layout audit, ADR-030; again with
	// the Difficulty row, ADR-032, so the PAUSED title goes too)
	const bool bMainPage = !Switcher || Switcher->GetActiveWidgetIndex() == 0;
	if (PausedTitle)
	{
		PausedTitle->SetVisibility(bMainPage ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	for (UTextBlock* Line : { SectorText.Get(), ObjectiveText.Get() })
	{
		if (Line)
		{
			Line->SetVisibility(bMainPage && !Line->GetText().IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	}
}

void UNexusPauseMenuWidget::ShowMain()
{
	Switcher->SetActiveWidgetIndex(0);
	UpdateInfoLines();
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
		UpdateInfoLines();
		PC->ResumeGame();
	}
}

void UNexusPauseMenuWidget::HandleRestart()
{
	PlayClickSound();
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->RestartLevel();
	}
}

void UNexusPauseMenuWidget::HandleSettings()
{
	PlayClickSound();
	SettingsPanel->RefreshFromSettings();
	Switcher->SetActiveWidget(SettingsPanel);
	UpdateInfoLines();
	SettingsPanel->FocusDefault();
}

void UNexusPauseMenuWidget::HandleControls()
{
	PlayClickSound();
	Switcher->SetActiveWidget(ControlsPanel);
	UpdateInfoLines();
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

	HeaderText = Text(WidgetTree, LOCTEXT("Complete", "MISSION COMPLETE"), 18, Color::Yellow, TEXT("Bold"), 500);
	AddV(Column, HeaderText, FMargin(0, 0, 0, 6), HAlign_Center);
	TitleText = Text(WidgetTree, LOCTEXT("Restored", "SIGNAL RESTORED"), 56, Color::Text, TEXT("Bold"), 300);
	AddV(Column, TitleText, FMargin(0), HAlign_Center);
	EpilogueText = Text(WidgetTree, LOCTEXT("Epilogue", "The NEXUS gateway is open. Whatever lies beyond the future is waiting."), 18, Color::Cyan, TEXT("Regular"));
	EpilogueText->SetJustification(ETextJustify::Center);
	AddV(Column, EpilogueText, FMargin(0, 8, 0, 24), HAlign_Center);
	AddV(Column, ColorRect(WidgetTree, Color::CyanDim, FVector2D(520, 2)), FMargin(0, 0, 0, 20), HAlign_Center);

	StatsText = Text(WidgetTree, FText::GetEmpty(), 18, Color::Text, TEXT("Regular"), 40);
	StatsText->SetJustification(ETextJustify::Center);
	AddV(Column, StatsText, FMargin(0, 0, 0, 28), HAlign_Center);

	UTextBlock* Label = nullptr;
	UButton* Primary = MakeMenuButton(LOCTEXT("PlayAgain", "PLAY AGAIN"), &Label);
	PrimaryLabel = Label;
	UButton* Replay = MakeMenuButton(LOCTEXT("Replay", "REPLAY SECTOR"));
	UButton* Menu = MakeMenuButton(LOCTEXT("MainMenu", "MAIN MENU"));
	Primary->OnClicked.AddDynamic(this, &UNexusEndScreenWidget::HandlePrimary);
	Replay->OnClicked.AddDynamic(this, &UNexusEndScreenWidget::HandleReplay);
	Menu->OnClicked.AddDynamic(this, &UNexusEndScreenWidget::HandleMainMenu);
	AddV(Column, Fixed(WidgetTree, Primary, 340.0f), FMargin(0, 0, 0, 10), HAlign_Center);
	ReplayButton = Fixed(WidgetTree, Replay, 340.0f);
	AddV(Column, ReplayButton, FMargin(0, 0, 0, 10), HAlign_Center);
	ReplayButton->SetVisibility(ESlateVisibility::Collapsed);
	AddV(Column, Fixed(WidgetTree, Menu, 340.0f), FMargin(0), HAlign_Center);
	DefaultFocusWidget = Primary;
}

void UNexusEndScreenWidget::SetResult(const FNexusLevelResult& Result)
{
	if (!StatsText)
	{
		return;
	}
	bFinal = Result.bFinal;
	const FNexusMissionStats& S = Result.Stats;
	// A level completed before shows its best time under this run's, unless this run beat it ("(new best)" instead)
	const bool bShowBest = !Result.bNewBestTime && Result.PreviousBestTime > 0.0f;
	const FString BestLine = bShowBest ? FString::Printf(TEXT("\nBest time   %s"), *FormatTime(Result.PreviousBestTime)) : FString();
	// The difficulty the run was played on (ADR-032); best times are kept per difficulty
	const FString DifficultyLine = FString::Printf(TEXT("\nDifficulty   %s"), *NexusDifficulty::Name(NexusDifficulty::Current(this)).ToString());
	FString Lines = FString::Printf(
		TEXT("Sector time   %s%s%s\nPower stations   %d / %d\nSecurity units disabled   %d\nData logs recovered   %d / %d\nSystem reboots   %d%s"),
		*FormatTime(S.ElapsedSeconds), Result.bNewBestTime ? TEXT("   (new best)") : TEXT(""), *BestLine, S.NodesActivated, S.NodesTotal,
		S.EnemiesDisabled, S.LogsFound, S.LogsTotal, S.Respawns, *DifficultyLine);

	if (bFinal)
	{
		HeaderText->SetText(LOCTEXT("Complete", "MISSION COMPLETE"));
		TitleText->SetText(LOCTEXT("Restored", "SIGNAL RESTORED"));
		EpilogueText->SetText(LOCTEXT("Epilogue", "The NEXUS gateway is open. Whatever lies beyond the future is waiting."));
		PrimaryLabel->SetText(LOCTEXT("PlayAgain", "PLAY AGAIN"));
		ReplayButton->SetVisibility(ESlateVisibility::Collapsed);
		if (Result.LevelsPlayed > 1)
		{
			const FNexusMissionStats& T = Result.RunTotals;
			Lines = FString::Printf(
				TEXT("Sectors cleared   %d\nTotal time   %s\nPower stations   %d / %d\nSecurity units disabled   %d\nData logs recovered   %d / %d\nSystem reboots   %d%s"),
				Result.LevelsPlayed, *FormatTime(T.ElapsedSeconds), T.NodesActivated, T.NodesTotal, T.EnemiesDisabled, T.LogsFound, T.LogsTotal, T.Respawns,
				*DifficultyLine);
		}
	}
	else
	{
		HeaderText->SetText(FText::FromString(FString::Printf(TEXT("SECTOR %d / %d SECURED"), Result.LevelIndex + 1, Result.LevelCount)));
		TitleText->SetText(FText::FromString(Result.LevelTitle.ToUpper()));
		EpilogueText->SetText(FText::FromString(FString::Printf(TEXT("The gateway opens onto the next sector: %s."), *Result.NextTitle)));
		PrimaryLabel->SetText(LOCTEXT("NextSector", "NEXT SECTOR"));
		ReplayButton->SetVisibility(ESlateVisibility::Visible);
	}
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

void UNexusEndScreenWidget::HandlePrimary()
{
	UE_LOG(LogNexus, Log, TEXT("End screen: primary (NEXT SECTOR / PLAY AGAIN) pressed%s"), bLeaving ? TEXT(" (ignored: already leaving)") : TEXT(""));
	if (bLeaving)
	{
		return;
	}
	bLeaving = true;
	PlayClickSound();
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		if (bFinal)
		{
			GI->StartMission();
		}
		else
		{
			GI->AdvanceToNextLevel();
		}
	}
}

void UNexusEndScreenWidget::HandleReplay()
{
	UE_LOG(LogNexus, Log, TEXT("End screen: REPLAY SECTOR pressed%s"), bLeaving ? TEXT(" (ignored: already leaving)") : TEXT(""));
	if (bLeaving)
	{
		return;
	}
	bLeaving = true;
	PlayClickSound();
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->RestartLevel();
	}
}

void UNexusEndScreenWidget::HandleMainMenu()
{
	UE_LOG(LogNexus, Log, TEXT("End screen: MAIN MENU pressed%s"), bLeaving ? TEXT(" (ignored: already leaving)") : TEXT(""));
	if (bLeaving)
	{
		return;
	}
	bLeaving = true;
	PlayClickSound();
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->ReturnToMainMenu();
	}
}

// ---------------------------------------------------------------------------
// Loading card
// ---------------------------------------------------------------------------

void UNexusLoadingCardWidget::Build()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;
	SetVisibility(ESlateVisibility::HitTestInvisible);

	const UNexusGameInstance* GI = UNexusGameInstance::Get(this);
	const FNexusCampaignLevel* Level = GI ? GI->GetCurrentLevel() : nullptr;
	const int32 Index = GI ? GI->GetCurrentLevelIndex() : INDEX_NONE;

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Place(Root, Column, FAnchors(0.0f, 1.0f), FVector2D(0.0f, 1.0f), FVector2D(110, -120));
	const FString Sector = (GI && Index != INDEX_NONE) ? FString::Printf(TEXT("SECTOR %d / %d"), Index + 1, GI->GetLevelCount()) : FString(TEXT("NEXUS"));
	AddV(Column, Text(WidgetTree, FText::FromString(Sector), 18, Color::Yellow, TEXT("Bold"), 500), FMargin(0, 0, 0, 6), HAlign_Left);
	AddV(Column, Text(WidgetTree, FText::FromString(Level ? Level->Title.ToUpper() : FString(TEXT("ESTABLISHING LINK"))), 48, Color::Text, TEXT("Bold"), 300),
		FMargin(0), HAlign_Left);
	AddV(Column, ColorRect(WidgetTree, Color::CyanDim, FVector2D(460, 2)), FMargin(0, 14, 0, 14), HAlign_Left);
	if (Level && !Level->Summary.IsEmpty())
	{
		AddV(Column, Text(WidgetTree, FText::FromString(Level->Summary), 18, Color::Cyan, TEXT("Regular")), FMargin(0, 0, 0, 8), HAlign_Left);
	}
	AddV(Column, Text(WidgetTree, LOCTEXT("Linking", "Establishing link..."), 14, Color::TextDim, TEXT("Regular")), FMargin(0), HAlign_Left);
}

void UNexusLoadingCardWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bDismissing)
	{
		return;
	}
	Opacity = FMath::Max(0.0f, Opacity - NexusUI::FrameDelta(InDeltaTime) / 0.8f);
	SetRenderOpacity(Opacity);
	if (Opacity <= 0.0f)
	{
		RemoveFromParent();
	}
}

#undef LOCTEXT_NAMESPACE
