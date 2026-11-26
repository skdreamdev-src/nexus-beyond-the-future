// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "NexusGradient.generated.h"

/**
 *  Horizontal colour gradient drawn by Slate (no texture or material). Decorative: never takes the mouse.
 *  Used for the main menu's readability shade, which fades out instead of ending in a hard edge.
 */
UCLASS()
class UNexusGradient : public UWidget
{
	GENERATED_BODY()

public:

	UNexusGradient();

	/** Colour stops across the width; each key is 0..1 of the widget's width */
	void SetStops(const TArray<TPair<float, FLinearColor>>& InStops);

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:

	TArray<TPair<float, FLinearColor>> Stops;
	TSharedPtr<class SNexusGradient> MyGradient;
};
