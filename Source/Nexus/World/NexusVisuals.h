// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "NexusTypes.h"

class UStaticMeshComponent;
class USkeletalMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USoundBase;
class UAudioComponent;
class USceneComponent;
class UObject;

/** Small helpers shared by world actors and enemies for meshes, energy materials and sounds */
namespace NexusVisuals
{
	/** Assigns a mesh (if non-null) and an optional material override to every slot */
	void ApplyMesh(UStaticMeshComponent* Component, UStaticMesh* Mesh, UMaterialInterface* Material = nullptr);

	/** Puts the energy material on the given slot and returns a dynamic instance (or nullptr) */
	UMaterialInstanceDynamic* MakeEnergyMaterial(UStaticMeshComponent* Component, int32 SlotIndex = 0);

	/** Sets "Color" and "Intensity" on an energy material instance (null-safe) */
	void SetEnergy(UMaterialInstanceDynamic* Material, const FLinearColor& Color, float Intensity);

	/** Plays a one-shot at a location with the project's world attenuation (null-safe) */
	void PlayAt(const UObject* WorldContext, USoundBase* Sound, const FVector& Location, float Volume = 1.0f, float Pitch = 1.0f);

	/** Plays a non-spatialized UI/one-shot sound (null-safe) */
	void Play2D(const UObject* WorldContext, USoundBase* Sound, float Volume = 1.0f, float Pitch = 1.0f);

	/** Spawns a looping sound attached to a component with world attenuation; returns the audio component */
	UAudioComponent* PlayLoopAttached(USoundBase* Sound, USceneComponent* AttachTo, float Volume = 1.0f);

	/** Creates static mesh components for armor/shell pieces and attaches them to skeleton sockets */
	void AttachPieces(USkeletalMeshComponent* Skeleton, const TArray<FNexusAttachedPiece>& Pieces, TArray<TObjectPtr<UStaticMeshComponent>>& OutComponents);

	/** Overrides skeletal mesh materials by slot index (null entries keep the original) */
	void ApplyBodyMaterials(USkeletalMeshComponent* Skeleton, const TArray<TObjectPtr<UMaterialInterface>>& Materials);
}
