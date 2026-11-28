// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "Layout/Margin.h"
#include "Widgets/Layout/Anchors.h"
#include "Types/SlateEnums.h"
#include "Misc/App.h"

class UWidgetTree;
class UWidget;
class UTextBlock;
class UBorder;
class UButton;
class UImage;
class UCanvasPanel;
class UCanvasPanelSlot;
class UVerticalBox;
class UVerticalBoxSlot;
class UHorizontalBox;
class UHorizontalBoxSlot;
class UProgressBar;
struct FButtonStyle;

/**
 *  NEXUS UI style and widget-building helpers (ADR-009).
 *  Palette follows the art bible: dark navy panels, cyan energy accents, yellow objective marker,
 *  red health/threat. Fonts are the engine's bundled Roboto.
 */
namespace NexusUI
{
	/**
	 *  The time a UI timer (banner, fade, flash) should advance this frame. Normally Slate's delta. During a fixed-step
	 *  recording (ADR-023) the game advances 1/30 s per frame however long the frame takes, while Slate's clock follows
	 *  real time; the engine's step keeps the HUD in game time there, so the footage matches real play.
	 */
	inline float FrameDelta(float SlateDelta)
	{
		return FApp::UseFixedTimeStep() ? static_cast<float>(FApp::GetDeltaTime()) : SlateDelta;
	}

	namespace Color
	{
		const FLinearColor Cyan(0.021f, 0.451f, 0.871f, 1.0f);   // measured UI cyan #28B3F0
		const FLinearColor CyanDim(0.03f, 0.26f, 0.55f, 0.75f);
		const FLinearColor Panel(0.008f, 0.016f, 0.035f, 0.78f);
		const FLinearColor PanelSolid(0.006f, 0.012f, 0.028f, 0.96f);
		const FLinearColor Text(0.9f, 0.95f, 1.0f, 1.0f);
		const FLinearColor TextDim(0.55f, 0.66f, 0.78f, 1.0f);
		const FLinearColor Yellow(0.855f, 0.658f, 0.009f, 1.0f); // measured #EED417
		const FLinearColor Red(0.871f, 0.019f, 0.018f, 1.0f);   // measured #F02624
		const FLinearColor Amber(1.0f, 0.55f, 0.05f, 1.0f);
	}

	/** Smallest text size in points: 18.7 px at 1080p, 12.4 px at 720p (UI scale 0.667). Smaller sizes are raised to it (T17). */
	constexpr int32 MinFontSize = 14;

	FSlateFontInfo Font(int32 Size, const TCHAR* Typeface = TEXT("Regular"), int32 LetterSpacing = 0);

	/** Menu button look; highlighted = the hover look, also used for keyboard/gamepad focus */
	FButtonStyle ButtonStyle(bool bHighlighted = false);

	FSlateBrush RoundedBrush(const FLinearColor& Fill, const FLinearColor& Outline, float Radius, float OutlineWidth = 1.0f);

	UTextBlock* Text(UWidgetTree* Tree, const FText& Content, int32 Size, const FLinearColor& Color, const TCHAR* Typeface = TEXT("Regular"), int32 LetterSpacing = 0);

	UBorder* Panel(UWidgetTree* Tree, const FLinearColor& Fill, const FLinearColor& Outline, const FMargin& Padding, float Radius = 6.0f);

	/** Styled menu button with a label; returns the button, label through OutLabel */
	UButton* Button(UWidgetTree* Tree, const FText& Label, UTextBlock** OutLabel = nullptr, int32 FontSize = 18);

	UImage* ColorRect(UWidgetTree* Tree, const FLinearColor& Color, const FVector2D& Size);

	UProgressBar* Bar(UWidgetTree* Tree, const FLinearColor& Fill, const FLinearColor& Background);

	UCanvasPanelSlot* Place(UCanvasPanel* Canvas, UWidget* Widget, const FAnchors& Anchors, const FVector2D& Alignment, const FVector2D& Position, bool bAutoSize = true, const FVector2D& Size = FVector2D::ZeroVector);

	UVerticalBoxSlot* AddV(UVerticalBox* Box, UWidget* Widget, const FMargin& Padding = FMargin(0.0f), EHorizontalAlignment HAlign = HAlign_Fill);

	UHorizontalBoxSlot* AddH(UHorizontalBox* Box, UWidget* Widget, const FMargin& Padding = FMargin(0.0f), EVerticalAlignment VAlign = VAlign_Center, bool bFill = false);

	FString FormatTime(float Seconds);
}
