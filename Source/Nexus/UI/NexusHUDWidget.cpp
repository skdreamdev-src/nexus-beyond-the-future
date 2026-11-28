// NEXUS: Beyond the Future

#include "NexusHUDWidget.h"
#include "NexusUI.h"
#include "NexusGameInstance.h"
#include "NexusCharacter.h"
#include "NexusInteractionComponent.h"
#include "NexusObjectiveSubsystem.h"
#include "NexusEncounterSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"

#define LOCTEXT_NAMESPACE "NexusHUD"

using namespace NexusUI;

void UNexusHUDWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Build();

	if (UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this))
	{
		Objectives->OnNodeProgress.AddDynamic(this, &UNexusHUDWidget::HandleNodeProgress);
		Objectives->OnStageChanged.AddDynamic(this, &UNexusHUDWidget::HandleStageChanged);
	}
	if (UNexusEncounterSubsystem* Encounters = UNexusEncounterSubsystem::Get(this))
	{
		Encounters->OnThreatChanged.AddDynamic(this, &UNexusHUDWidget::HandleThreatChanged);
	}
	RefreshObjective();
}

void UNexusHUDWidget::NativeDestruct()
{
	if (UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this))
	{
		Objectives->OnNodeProgress.RemoveAll(this);
		Objectives->OnStageChanged.RemoveAll(this);
	}
	if (UNexusEncounterSubsystem* Encounters = UNexusEncounterSubsystem::Get(this))
	{
		Encounters->OnThreatChanged.RemoveAll(this);
	}
	Super::NativeDestruct();
}

void UNexusHUDWidget::Build()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;
	SetVisibility(ESlateVisibility::HitTestInvisible);

	// --- Damage flash (full screen, behind everything)
	DamageFlash = ColorRect(WidgetTree, FLinearColor(0.8f, 0.02f, 0.0f, 0.0f), FVector2D(8.0f, 8.0f));
	Place(Root, DamageFlash, FAnchors(0, 0, 1, 1), FVector2D::ZeroVector, FVector2D::ZeroVector, false, FVector2D::ZeroVector)->SetOffsets(FMargin(0));

	// --- Vitals (top-left)
	{
		UBorder* PanelBorder = Panel(WidgetTree, Color::Panel, Color::CyanDim, FMargin(16, 12), 6);
		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
		PanelBorder->SetContent(Box);

		UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
		AddH(Header, ColorRect(WidgetTree, Color::Cyan, FVector2D(4, 16)), FMargin(0, 0, 8, 0));
		AddH(Header, Text(WidgetTree, LOCTEXT("Vitals", "VITALS"), 13, Color::Cyan, TEXT("Bold"), 200));
		AddV(Box, Header, FMargin(0, 0, 0, 8));

		USizeBox* BarSize = WidgetTree->ConstructWidget<USizeBox>();
		BarSize->SetWidthOverride(300.0f);
		BarSize->SetHeightOverride(14.0f);
		HealthBar = Bar(WidgetTree, Color::Red, FLinearColor(0.05f, 0.02f, 0.02f, 0.9f));
		BarSize->SetContent(HealthBar);
		AddV(Box, BarSize);

		HealthText = Text(WidgetTree, FText::GetEmpty(), 13, Color::TextDim, TEXT("Regular"), 80);
		AddV(Box, HealthText, FMargin(0, 6, 0, 0));

		Place(Root, PanelBorder, FAnchors(0, 0), FVector2D(0, 0), FVector2D(40, 36));
	}

	// --- Objective (top-right)
	{
		UBorder* PanelBorder = Panel(WidgetTree, Color::Panel, FLinearColor(0.6f, 0.45f, 0.05f, 0.6f), FMargin(18, 14), 6);
		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
		PanelBorder->SetContent(Box);

		// Which sector of the campaign this is (ADR-024); a one-level campaign shows nothing
		if (const UNexusGameInstance* GI = UNexusGameInstance::Get(this); GI && GI->GetLevelCount() > 1 && GI->GetCurrentLevel())
		{
			const FString Sector = FString::Printf(TEXT("SECTOR %d / %d   %s"), GI->GetCurrentLevelIndex() + 1, GI->GetLevelCount(),
				*GI->GetCurrentLevel()->Title.ToUpper());
			AddV(Box, Text(WidgetTree, FText::FromString(Sector), 14, Color::TextDim, TEXT("Bold"), 150), FMargin(0, 0, 0, 8));
		}

		UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
		UImage* Diamond = ColorRect(WidgetTree, Color::Yellow, FVector2D(12, 12));
		Diamond->SetRenderTransformAngle(45.0f);
		AddH(Header, Diamond, FMargin(2, 0, 12, 0));
		AddH(Header, Text(WidgetTree, LOCTEXT("MainQuest", "MAIN OBJECTIVE"), 14, Color::Yellow, TEXT("Bold"), 150));
		AddV(Box, Header, FMargin(0, 0, 0, 8));

		ObjectiveText = Text(WidgetTree, FText::GetEmpty(), 17, Color::Text, TEXT("Regular"));
		// Explicit wrap width (the size box below): auto-wrap measures with the previous frame's width, so a panel
		// sized itself too short on the frame its text changed and the text spilled out (ADR-021)
		ObjectiveText->SetWrapTextAt(360.0f);
		USizeBox* TextSize = WidgetTree->ConstructWidget<USizeBox>();
		TextSize->SetWidthOverride(360.0f);
		TextSize->SetContent(ObjectiveText);
		AddV(Box, TextSize);

		NodePips = WidgetTree->ConstructWidget<UHorizontalBox>();
		AddV(Box, NodePips, FMargin(0, 10, 0, 0), HAlign_Left);

		ThreatText = Text(WidgetTree, FText::GetEmpty(), 15, Color::Red, TEXT("Bold"), 200);
		AddV(Box, ThreatText, FMargin(0, 10, 0, 0));

		Place(Root, PanelBorder, FAnchors(1, 0), FVector2D(1, 0), FVector2D(-40, 36));
	}

	// --- Banner (top-center)
	{
		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
		BannerTitle = Text(WidgetTree, FText::GetEmpty(), 34, Color::Cyan, TEXT("Bold"), 250);
		BannerTitle->SetJustification(ETextJustify::Center);
		BannerSubtitle = Text(WidgetTree, FText::GetEmpty(), 18, Color::Text, TEXT("Regular"), 40);
		BannerSubtitle->SetJustification(ETextJustify::Center);
		AddV(Box, BannerTitle, FMargin(0), HAlign_Center);
		AddV(Box, ColorRect(WidgetTree, Color::CyanDim, FVector2D(420, 2)), FMargin(0, 6, 0, 6), HAlign_Center);
		AddV(Box, BannerSubtitle, FMargin(0), HAlign_Center);
		BannerRoot = Box;
		BannerRoot->SetRenderOpacity(0.0f);
		Place(Root, Box, FAnchors(0.5f, 0.0f), FVector2D(0.5f, 0.0f), FVector2D(0, 150));
	}

	// --- Interaction prompt (bottom-center)
	{
		UBorder* PanelBorder = Panel(WidgetTree, Color::Panel, Color::CyanDim, FMargin(14, 10), 6);
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		PanelBorder->SetContent(Row);
		UBorder* Key = Panel(WidgetTree, FLinearColor(0.9f, 0.95f, 1.0f, 0.95f), Color::Cyan, FMargin(10, 3), 4);
		Key->SetContent(Text(WidgetTree, LOCTEXT("KeyE", "E"), 16, FLinearColor(0.02f, 0.04f, 0.08f), TEXT("Bold")));
		AddH(Row, Key, FMargin(0, 0, 12, 0));
		PromptText = Text(WidgetTree, FText::GetEmpty(), 18, Color::Text, TEXT("Regular"), 20);
		AddH(Row, PromptText);
		PromptRoot = PanelBorder;
		PromptRoot->SetVisibility(ESlateVisibility::Collapsed);
		Place(Root, PanelBorder, FAnchors(0.5f, 1.0f), FVector2D(0.5f, 1.0f), FVector2D(0, -150));
	}

	// --- Terminal reader (left-center)
	{
		UBorder* PanelBorder = Panel(WidgetTree, Color::PanelSolid, Color::Cyan, FMargin(24, 20), 8);
		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
		PanelBorder->SetContent(Box);
		AddV(Box, Text(WidgetTree, LOCTEXT("TerminalHeader", "NEXUS DISTRICT NETWORK // TERMINAL"), 11, Color::TextDim, TEXT("Bold"), 200), FMargin(0, 0, 0, 6));
		TerminalTitle = Text(WidgetTree, FText::GetEmpty(), 22, Color::Cyan, TEXT("Bold"), 60);
		AddV(Box, TerminalTitle, FMargin(0, 0, 0, 10));
		TerminalBody = Text(WidgetTree, FText::GetEmpty(), 16, Color::Text, TEXT("Regular"));
		TerminalBody->SetWrapTextAt(520.0f);   // explicit, see ObjectiveText
		USizeBox* BodySize = WidgetTree->ConstructWidget<USizeBox>();
		BodySize->SetWidthOverride(520.0f);
		BodySize->SetContent(TerminalBody);
		AddV(Box, BodySize);
		AddV(Box, Text(WidgetTree, LOCTEXT("TerminalFooter", "Move away to close"), 12, Color::TextDim, TEXT("Italic")), FMargin(0, 14, 0, 0));
		TerminalRoot = PanelBorder;
		TerminalRoot->SetVisibility(ESlateVisibility::Collapsed);
		Place(Root, PanelBorder, FAnchors(0.0f, 0.5f), FVector2D(0.0f, 0.5f), FVector2D(40, 0));
	}

	// --- Controls hint (bottom-left, fades out)
	{
		UBorder* PanelBorder = Panel(WidgetTree, FLinearColor(0.01f, 0.02f, 0.04f, 0.55f), FLinearColor(0, 0, 0, 0), FMargin(12, 8), 4);
		PanelBorder->SetContent(Text(WidgetTree,
			LOCTEXT("ControlsHint", "WASD Move   Mouse Look   Space Jump   Shift Sprint   Ctrl Dodge\nLMB Strike   RMB (hold) Charged Strike   E Interact   Esc Pause"),
			13, Color::TextDim, TEXT("Regular")));
		ControlsHint = PanelBorder;
		Place(Root, PanelBorder, FAnchors(0.0f, 1.0f), FVector2D(0.0f, 1.0f), FVector2D(40, -36));
	}

	// --- Death overlay (center)
	{
		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
		UTextBlock* Title = Text(WidgetTree, LOCTEXT("SignalLost", "SIGNAL LOST"), 44, Color::Red, TEXT("Bold"), 300);
		UTextBlock* Sub = Text(WidgetTree, LOCTEXT("Rebooting", "Rebooting at last checkpoint..."), 18, Color::Text);
		AddV(Box, Title, FMargin(0), HAlign_Center);
		AddV(Box, Sub, FMargin(0, 8, 0, 0), HAlign_Center);
		DeathOverlay = Box;
		DeathOverlay->SetVisibility(ESlateVisibility::Collapsed);
		Place(Root, Box, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D(0, 0));
	}
}

void UNexusHUDWidget::BindToCharacter(ANexusCharacter* Character)
{
	if (ANexusCharacter* Old = BoundCharacter.Get())
	{
		Old->OnHealthChanged.RemoveAll(this);
		Old->OnPlayerDied.RemoveAll(this);
		if (Old->GetInteraction())
		{
			Old->GetInteraction()->OnFocusChanged.RemoveAll(this);
		}
	}

	BoundCharacter = Character;
	LastHealth = -1.0f;
	if (DeathOverlay)
	{
		DeathOverlay->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (!Character)
	{
		return;
	}

	Character->OnHealthChanged.AddDynamic(this, &UNexusHUDWidget::HandleHealthChanged);
	Character->OnPlayerDied.AddDynamic(this, &UNexusHUDWidget::HandlePlayerDied);
	if (Character->GetInteraction())
	{
		Character->GetInteraction()->OnFocusChanged.AddDynamic(this, &UNexusHUDWidget::HandleFocusChanged);
	}
	HandleHealthChanged(Character->GetCurrentHP(), Character->GetMaxHP());
}

void UNexusHUDWidget::HandleHealthChanged(float Current, float Max)
{
	if (LastHealth >= 0.0f && Current < LastHealth - 0.01f)
	{
		DamageFlashAlpha = 0.35f;
	}
	LastHealth = Current;
	if (HealthBar)
	{
		HealthBar->SetPercent(Max > 0.0f ? Current / Max : 0.0f);
	}
	if (HealthText)
	{
		HealthText->SetText(FText::Format(LOCTEXT("HP", "INTEGRITY  {0} / {1}"), FMath::CeilToInt(Current), FMath::RoundToInt(Max)));
	}
}

void UNexusHUDWidget::HandlePlayerDied()
{
	if (DeathOverlay)
	{
		DeathOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (PromptRoot)
	{
		PromptRoot->SetVisibility(ESlateVisibility::Collapsed);
	}
	HideTerminal();
}

void UNexusHUDWidget::HandleFocusChanged(AActor* FocusedActor, FText Prompt)
{
	if (!PromptRoot)
	{
		return;
	}
	if (FocusedActor && !Prompt.IsEmpty())
	{
		PromptText->SetText(Prompt);
		PromptRoot->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		PromptRoot->SetVisibility(ESlateVisibility::Collapsed);
	}
}

FText UNexusHUDWidget::GetPromptText() const
{
	return (PromptRoot && PromptRoot->GetVisibility() != ESlateVisibility::Collapsed && PromptText) ? PromptText->GetText() : FText::GetEmpty();
}

void UNexusHUDWidget::HandleNodeProgress(int32 Activated, int32 Total)
{
	RefreshObjective();
}

void UNexusHUDWidget::HandleStageChanged(ENexusObjectiveStage NewStage)
{
	RefreshObjective();
}

void UNexusHUDWidget::RefreshObjective()
{
	const UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this);
	if (!Objectives || !ObjectiveText || !NodePips)
	{
		return;
	}
	ObjectiveText->SetText(Objectives->GetObjectiveText());

	NodePips->ClearChildren();
	const int32 Total = Objectives->GetTotalCount();
	const int32 Active = Objectives->GetActivatedCount();
	for (int32 i = 0; i < Total; ++i)
	{
		const bool bOn = i < Active;
		AddH(NodePips, ColorRect(WidgetTree, bOn ? Color::Cyan : FLinearColor(0.15f, 0.2f, 0.25f, 0.9f), FVector2D(34, 8)), FMargin(0, 0, 6, 0));
	}
	AddH(NodePips, Text(WidgetTree, FText::Format(LOCTEXT("Pips", "POWER {0}/{1}"), Active, Total), 12, Color::TextDim, TEXT("Bold"), 120), FMargin(6, 0, 0, 0));
}

void UNexusHUDWidget::HandleThreatChanged(ENexusThreatLevel NewLevel)
{
	Threat = NewLevel;
	if (!ThreatText)
	{
		return;
	}
	switch (NewLevel)
	{
	case ENexusThreatLevel::Detected:
		ThreatText->SetText(LOCTEXT("Detected", "/// SECURITY ALERT: DETECTED"));
		ThreatText->SetColorAndOpacity(FSlateColor(Color::Red));
		break;
	case ENexusThreatLevel::Searching:
		ThreatText->SetText(LOCTEXT("Searching", "/// SECURITY SEARCHING"));
		ThreatText->SetColorAndOpacity(FSlateColor(Color::Amber));
		break;
	default:
		ThreatText->SetText(FText::GetEmpty());
		break;
	}
}

void UNexusHUDWidget::ShowBanner(const FText& Title, const FText& Subtitle, float Duration)
{
	if (!BannerRoot)
	{
		return;
	}
	BannerTitle->SetText(Title);
	BannerSubtitle->SetText(Subtitle);
	BannerSubtitle->SetVisibility(Subtitle.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	BannerDuration = FMath::Max(Duration, 0.5f);
	BannerRemaining = BannerDuration;
}

void UNexusHUDWidget::ShowTerminal(AActor* Source, const FText& Title, const FText& Body)
{
	if (!TerminalRoot)
	{
		return;
	}
	TerminalSource = Source;
	TerminalElapsed = 0.0f;
	TerminalTitle->SetText(Title);
	TerminalBody->SetText(Body);
	TerminalRoot->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UNexusHUDWidget::HideTerminal()
{
	if (TerminalRoot)
	{
		TerminalRoot->SetVisibility(ESlateVisibility::Collapsed);
	}
	TerminalSource = nullptr;
}

void UNexusHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const float Dt = NexusUI::FrameDelta(InDeltaTime);

	// Banner fade in/out
	if (BannerRemaining > 0.0f)
	{
		BannerRemaining -= Dt;
		const float Shown = BannerDuration - BannerRemaining;
		const float Alpha = FMath::Min(FMath::Clamp(Shown / 0.35f, 0.0f, 1.0f), FMath::Clamp(BannerRemaining / 0.6f, 0.0f, 1.0f));
		BannerRoot->SetRenderOpacity(Alpha);
	}
	else if (BannerRoot && BannerRoot->GetRenderOpacity() > 0.0f)
	{
		BannerRoot->SetRenderOpacity(0.0f);
	}

	// Damage flash decay
	if (DamageFlashAlpha > 0.0f)
	{
		DamageFlashAlpha = FMath::Max(0.0f, DamageFlashAlpha - Dt * 0.9f);
		DamageFlash->SetColorAndOpacity(FLinearColor(0.8f, 0.02f, 0.0f, DamageFlashAlpha));
	}

	// Terminal closes when the player walks away or after a while
	if (TerminalRoot && TerminalRoot->GetVisibility() != ESlateVisibility::Collapsed)
	{
		TerminalElapsed += Dt;
		const AActor* Source = TerminalSource.Get();
		const ANexusCharacter* Hero = BoundCharacter.Get();
		const bool bFar = Source && Hero && FVector::Dist2D(Source->GetActorLocation(), Hero->GetActorLocation()) > 450.0f;
		if (bFar || TerminalElapsed > 25.0f || !Hero)
		{
			HideTerminal();
		}
	}

	// Controls hint fades after the opening
	if (ControlsHint)
	{
		HintElapsed += Dt;
		const float Opacity = FMath::Clamp(1.0f - (HintElapsed - 30.0f) / 3.0f, 0.0f, 1.0f);
		ControlsHint->SetRenderOpacity(Opacity);
		if (Opacity <= 0.0f)
		{
			ControlsHint->SetVisibility(ESlateVisibility::Collapsed);
			ControlsHint = nullptr;
		}
	}

	// Pulse the threat label
	if (Threat == ENexusThreatLevel::Detected && ThreatText)
	{
		ThreatPulse += Dt * 6.0f;
		ThreatText->SetRenderOpacity(0.6f + 0.4f * FMath::Abs(FMath::Sin(ThreatPulse)));
	}
	else if (ThreatText)
	{
		ThreatText->SetRenderOpacity(1.0f);
	}
}

#undef LOCTEXT_NAMESPACE
