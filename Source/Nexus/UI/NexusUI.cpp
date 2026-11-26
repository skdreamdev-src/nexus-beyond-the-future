// NEXUS: Beyond the Future

#include "NexusUI.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateColorBrush.h"

namespace NexusUI
{
	FSlateFontInfo Font(int32 Size, const TCHAR* Typeface, int32 LetterSpacing)
	{
		FSlateFontInfo Info = FCoreStyle::GetDefaultFontStyle(Typeface, FMath::Max(Size, MinFontSize));
		Info.LetterSpacing = LetterSpacing;
		return Info;
	}

	FSlateBrush RoundedBrush(const FLinearColor& Fill, const FLinearColor& Outline, float Radius, float OutlineWidth)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
		Brush.OutlineSettings.Color = FSlateColor(Outline);
		Brush.OutlineSettings.Width = OutlineWidth;
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		return Brush;
	}

	UTextBlock* Text(UWidgetTree* Tree, const FText& Content, int32 Size, const FLinearColor& Color, const TCHAR* Typeface, int32 LetterSpacing)
	{
		UTextBlock* Block = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Block->SetText(Content);
		Block->SetFont(Font(Size, Typeface, LetterSpacing));
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetShadowOffset(FVector2D(1.0f, 1.0f));
		Block->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.6f));
		return Block;
	}

	UBorder* Panel(UWidgetTree* Tree, const FLinearColor& Fill, const FLinearColor& Outline, const FMargin& Padding, float Radius)
	{
		UBorder* Border = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Border->SetBrush(RoundedBrush(Fill, Outline, Radius, 1.0f));
		Border->SetPadding(Padding);
		return Border;
	}

	FButtonStyle ButtonStyle(bool bHighlighted)
	{
		const FSlateBrush Normal = RoundedBrush(FLinearColor(0.015f, 0.04f, 0.075f, 0.88f), FLinearColor(0.08f, 0.38f, 0.55f, 0.7f), 4.0f);
		const FSlateBrush Hovered = RoundedBrush(FLinearColor(0.0f, 0.28f, 0.42f, 0.95f), Color::Cyan, 4.0f, 1.5f);
		FButtonStyle Style;
		Style.SetNormal(bHighlighted ? Hovered : Normal);
		Style.SetHovered(Hovered);
		Style.SetPressed(RoundedBrush(FLinearColor(0.0f, 0.5f, 0.7f, 1.0f), Color::Cyan, 4.0f, 2.0f));
		Style.SetDisabled(RoundedBrush(FLinearColor(0.02f, 0.02f, 0.03f, 0.6f), FLinearColor(0.2f, 0.2f, 0.25f, 0.5f), 4.0f));
		Style.SetNormalPadding(FMargin(20.0f, 10.0f));
		Style.SetPressedPadding(FMargin(20.0f, 11.0f, 20.0f, 9.0f));
		return Style;
	}

	UButton* Button(UWidgetTree* Tree, const FText& Label, UTextBlock** OutLabel, int32 FontSize)
	{
		UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass());
		Btn->SetStyle(ButtonStyle(false));

		UTextBlock* Txt = Text(Tree, Label, FontSize, Color::Text, TEXT("Bold"), 60);
		Txt->SetJustification(ETextJustify::Center);
		Btn->SetContent(Txt);
		if (OutLabel)
		{
			*OutLabel = Txt;
		}
		return Btn;
	}

	UImage* ColorRect(UWidgetTree* Tree, const FLinearColor& InColor, const FVector2D& Size)
	{
		UImage* Img = Tree->ConstructWidget<UImage>(UImage::StaticClass());
		FSlateColorBrush Brush(FLinearColor::White);
		Brush.ImageSize = Size;
		Img->SetBrush(Brush);
		Img->SetColorAndOpacity(InColor);
		Img->SetDesiredSizeOverride(Size);
		return Img;
	}

	UProgressBar* Bar(UWidgetTree* Tree, const FLinearColor& Fill, const FLinearColor& Background)
	{
		UProgressBar* Progress = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		FProgressBarStyle Style;
		Style.SetBackgroundImage(RoundedBrush(Background, FLinearColor(0.1f, 0.3f, 0.4f, 0.6f), 2.0f));
		Style.SetFillImage(FSlateColorBrush(FLinearColor::White));
		Style.SetMarqueeImage(FSlateColorBrush(FLinearColor::White));
		Progress->SetWidgetStyle(Style);
		Progress->SetFillColorAndOpacity(Fill);
		Progress->SetPercent(1.0f);
		return Progress;
	}

	UCanvasPanelSlot* Place(UCanvasPanel* Canvas, UWidget* Widget, const FAnchors& Anchors, const FVector2D& Alignment, const FVector2D& Position, bool bAutoSize, const FVector2D& Size)
	{
		UCanvasPanelSlot* PanelSlot = Canvas->AddChildToCanvas(Widget);
		PanelSlot->SetAnchors(Anchors);
		PanelSlot->SetAlignment(Alignment);
		PanelSlot->SetPosition(Position);
		PanelSlot->SetAutoSize(bAutoSize);
		if (!bAutoSize)
		{
			PanelSlot->SetSize(Size);
		}
		return PanelSlot;
	}

	UVerticalBoxSlot* AddV(UVerticalBox* Box, UWidget* Widget, const FMargin& Padding, EHorizontalAlignment HAlign)
	{
		UVerticalBoxSlot* BoxSlot = Box->AddChildToVerticalBox(Widget);
		BoxSlot->SetPadding(Padding);
		BoxSlot->SetHorizontalAlignment(HAlign);
		return BoxSlot;
	}

	UHorizontalBoxSlot* AddH(UHorizontalBox* Box, UWidget* Widget, const FMargin& Padding, EVerticalAlignment VAlign, bool bFill)
	{
		UHorizontalBoxSlot* BoxSlot = Box->AddChildToHorizontalBox(Widget);
		BoxSlot->SetPadding(Padding);
		BoxSlot->SetVerticalAlignment(VAlign);
		if (bFill)
		{
			BoxSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
		return BoxSlot;
	}

	FString FormatTime(float Seconds)
	{
		const int32 Total = FMath::Max(0, FMath::RoundToInt(Seconds));
		return FString::Printf(TEXT("%02d:%02d"), Total / 60, Total % 60);
	}
}
