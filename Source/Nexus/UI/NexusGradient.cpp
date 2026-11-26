// NEXUS: Beyond the Future

#include "NexusGradient.h"
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"

class SNexusGradient : public SLeafWidget
{
public:

	SLATE_BEGIN_ARGS(SNexusGradient) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
	}

	void SetStops(const TArray<TPair<float, FLinearColor>>& InStops)
	{
		Stops = InStops;
		Invalidate(EInvalidateWidgetReason::Paint);
	}

	virtual FVector2D ComputeDesiredSize(float) const override
	{
		return FVector2D(8.0f, 8.0f);
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		if (Stops.Num() < 2)
		{
			return LayerId;
		}
		const float Width = AllottedGeometry.GetLocalSize().X;
		TArray<FSlateGradientStop> GradientStops;
		for (const TPair<float, FLinearColor>& Stop : Stops)
		{
			GradientStops.Add(FSlateGradientStop(FVector2f(Stop.Key * Width, 0.0f), Stop.Value * InWidgetStyle.GetColorAndOpacityTint()));
		}
		// Orient_Vertical: the gradient's bands are vertical, so the colour changes from left to right
		FSlateDrawElement::MakeGradient(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), MoveTemp(GradientStops), Orient_Vertical);
		return LayerId;
	}

private:

	TArray<TPair<float, FLinearColor>> Stops;
};

UNexusGradient::UNexusGradient()
{
	SetVisibilityInternal(ESlateVisibility::HitTestInvisible);
}

void UNexusGradient::SetStops(const TArray<TPair<float, FLinearColor>>& InStops)
{
	Stops = InStops;
	if (MyGradient.IsValid())
	{
		MyGradient->SetStops(Stops);
	}
}

TSharedRef<SWidget> UNexusGradient::RebuildWidget()
{
	MyGradient = SNew(SNexusGradient);
	MyGradient->SetStops(Stops);
	return MyGradient.ToSharedRef();
}

void UNexusGradient::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	MyGradient.Reset();
}
