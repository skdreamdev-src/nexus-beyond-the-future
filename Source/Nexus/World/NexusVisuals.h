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

/** A sound the game started. The trailer recorder (Dev/NexusCaptureSubsystem, ADR-023) logs these to rebuild the mix. */
struct FNexusSoundEvent
{
	const USoundBase* Sound = nullptr;
	FVector Location = FVector::ZeroVector;
	bool b2D = false;
	/** A looping sound; Component follows its owner and stops with it */
	bool bLoop = false;
	float Volume = 1.0f;
	float Pitch = 1.0f;
	const UAudioComponent* Component = nullptr;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FNexusOnSoundPlayed, const FNexusSoundEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FNexusOnSoundStopped, const UAudioComponent*);

/** Small helpers shared by world actors and enemies for meshes, energy materials and sounds */
namespace NexusVisuals
{
	/** Fires for every sound played through the helpers below (and the game modes' music and ambience loops) */
	FNexusOnSoundPlayed& OnSoundPlayed();

	/** Broadcasts to OnSoundPlayed if anything listens (only the trailer recorder does) */
	void ReportSound(const FNexusSoundEvent& Event);

	/** Fires when game code stops a sound through StopSound */
	FNexusOnSoundStopped& OnSoundStopped();

	/** Stops a sound started with PlayLoopAttached and reports when (game time), for the trailer recorder (null-safe) */
	void StopSound(UAudioComponent* Component);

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
