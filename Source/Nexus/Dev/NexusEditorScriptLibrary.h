// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "NexusEditorScriptLibrary.generated.h"

class AVolume;

/**
 *  Editor-only helpers for the headless level builder (Scripts/Editor/build_levels.py).
 *  Volumes spawned from script have no brush and navigation cannot be built by the resave
 *  commandlet for classic maps, so these do what the editor UI would do. No-ops in game builds.
 */
UCLASS()
class UNexusEditorScriptLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	/** Gives a volume a box brush with the given half extent (cm). Returns false outside the editor. */
	UFUNCTION(BlueprintCallable, Category="NEXUS|Editor Scripting")
	static bool MakeBoxVolume(AVolume* Volume, FVector HalfExtent);

	/** Builds navigation for the world synchronously. Returns the number of navigation data actors built. */
	UFUNCTION(BlueprintCallable, Category="NEXUS|Editor Scripting", meta=(WorldContext="WorldContextObject"))
	static int32 BuildNavigationNow(UObject* WorldContextObject);
};
