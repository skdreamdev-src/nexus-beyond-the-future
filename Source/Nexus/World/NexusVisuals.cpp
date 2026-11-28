// NEXUS: Beyond the Future

#include "NexusVisuals.h"
#include "NexusGameData.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace NexusVisuals
{
	FNexusOnSoundPlayed& OnSoundPlayed()
	{
		static FNexusOnSoundPlayed Delegate;
		return Delegate;
	}

	FNexusOnSoundStopped& OnSoundStopped()
	{
		static FNexusOnSoundStopped Delegate;
		return Delegate;
	}

	void StopSound(UAudioComponent* Component)
	{
		if (!Component)
		{
			return;
		}
		Component->Stop();
		if (OnSoundStopped().IsBound())
		{
			OnSoundStopped().Broadcast(Component);
		}
	}

	void ReportSound(const FNexusSoundEvent& Event)
	{
		if (Event.Sound && OnSoundPlayed().IsBound())
		{
			OnSoundPlayed().Broadcast(Event);
		}
	}

	void ApplyMesh(UStaticMeshComponent* Component, UStaticMesh* Mesh, UMaterialInterface* Material)
	{
		if (!Component || !Mesh)
		{
			return;
		}
		Component->SetStaticMesh(Mesh);
		if (Material)
		{
			for (int32 Slot = 0; Slot < Component->GetNumMaterials(); ++Slot)
			{
				Component->SetMaterial(Slot, Material);
			}
		}
	}

	UMaterialInstanceDynamic* MakeEnergyMaterial(UStaticMeshComponent* Component, int32 SlotIndex)
	{
		const UNexusGameData* Data = UNexusGameData::Get();
		if (!Component || !Data || !Data->EnergyMaterial || !Component->GetStaticMesh())
		{
			return nullptr;
		}
		Component->SetMaterial(SlotIndex, Data->EnergyMaterial);
		return Component->CreateDynamicMaterialInstance(SlotIndex, Data->EnergyMaterial);
	}

	void SetEnergy(UMaterialInstanceDynamic* Material, const FLinearColor& Color, float Intensity)
	{
		if (Material)
		{
			Material->SetVectorParameterValue(TEXT("Color"), Color);
			Material->SetScalarParameterValue(TEXT("Intensity"), Intensity);
		}
	}

	void PlayAt(const UObject* WorldContext, USoundBase* Sound, const FVector& Location, float Volume, float Pitch)
	{
		if (!Sound || !WorldContext)
		{
			return;
		}
		const UNexusGameData* Data = UNexusGameData::Get();
		UGameplayStatics::PlaySoundAtLocation(WorldContext, Sound, Location, FRotator::ZeroRotator, Volume, Pitch, 0.0f,
			Data ? Data->WorldAttenuation.Get() : nullptr);
		ReportSound({ Sound, Location, false, false, Volume, Pitch, nullptr });
	}

	void Play2D(const UObject* WorldContext, USoundBase* Sound, float Volume, float Pitch)
	{
		if (Sound && WorldContext)
		{
			UGameplayStatics::PlaySound2D(WorldContext, Sound, Volume, Pitch);
			ReportSound({ Sound, FVector::ZeroVector, true, false, Volume, Pitch, nullptr });
		}
	}

	UAudioComponent* PlayLoopAttached(USoundBase* Sound, USceneComponent* AttachTo, float Volume)
	{
		if (!Sound || !AttachTo)
		{
			return nullptr;
		}
		const UNexusGameData* Data = UNexusGameData::Get();
		UAudioComponent* Component = UGameplayStatics::SpawnSoundAttached(Sound, AttachTo, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
			true, Volume, 1.0f, 0.0f, Data ? Data->WorldAttenuation.Get() : nullptr);
		if (Component)
		{
			// Some attached sounds do not loop (the drone's laser charge): those are logged as one-shots
			ReportSound({ Sound, AttachTo->GetComponentLocation(), false, Sound->IsLooping(), Volume, 1.0f, Component });
		}
		return Component;
	}

	void AttachPieces(USkeletalMeshComponent* Skeleton, const TArray<FNexusAttachedPiece>& Pieces, TArray<TObjectPtr<UStaticMeshComponent>>& OutComponents)
	{
		if (!Skeleton || !Skeleton->GetOwner())
		{
			return;
		}
		AActor* Owner = Skeleton->GetOwner();
		const FQuat ActorRotation = Owner->GetActorQuat();
		for (const FNexusAttachedPiece& Piece : Pieces)
		{
			if (!Piece.Mesh || Skeleton->GetBoneIndex(Piece.Socket) == INDEX_NONE)
			{
				continue;
			}

			// Build the placement frame in world space from the current pose
			const FTransform BoneWorld = Skeleton->GetSocketTransform(Piece.Socket, RTS_World);
			FTransform Frame(ActorRotation, BoneWorld.GetLocation());
			float BoneLength = 0.0f;
			if (Piece.AlignToBone != NAME_None && Skeleton->GetBoneIndex(Piece.AlignToBone) != INDEX_NONE)
			{
				const FVector ChildWorld = Skeleton->GetSocketLocation(Piece.AlignToBone);
				const FVector Along = ChildWorld - BoneWorld.GetLocation();
				BoneLength = Along.Size();
				if (BoneLength > KINDA_SMALL_NUMBER)
				{
					// X along the limb, Z toward the actor's front (limbs are never parallel to the facing direction in the reference pose)
					const FMatrix Basis = FRotationMatrix::MakeFromXZ(Along / BoneLength, ActorRotation.GetForwardVector());
					Frame = FTransform(Basis.ToQuat(), BoneWorld.GetLocation() + Along * 0.5f);
				}
			}
			FTransform Local = Piece.Offset;
			if (Piece.LengthScale > 0.0f && BoneLength > 0.0f)
			{
				FVector Scale = Local.GetScale3D();
				Scale.X = BoneLength * Piece.LengthScale / 100.0f;
				Local.SetScale3D(Scale);
			}
			const FTransform DesiredWorld = Local * Frame;
			const FTransform Relative = DesiredWorld.GetRelativeTransform(BoneWorld);
			UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
			Comp->SetStaticMesh(Piece.Mesh);
			Comp->SetMobility(EComponentMobility::Movable);
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Comp->SetGenerateOverlapEvents(false);
			Comp->bReceivesDecals = false;
			if (Piece.Material)
			{
				for (int32 Slot = 0; Slot < Comp->GetNumMaterials(); ++Slot)
				{
					Comp->SetMaterial(Slot, Piece.Material);
				}
			}
			Comp->SetupAttachment(Skeleton, Piece.Socket);
			Comp->SetRelativeTransform(Relative);
			Comp->RegisterComponent();
			Owner->AddInstanceComponent(Comp);
			OutComponents.Add(Comp);
		}
	}

	void ApplyBodyMaterials(USkeletalMeshComponent* Skeleton, const TArray<TObjectPtr<UMaterialInterface>>& Materials)
	{
		if (!Skeleton)
		{
			return;
		}
		for (int32 Slot = 0; Slot < Materials.Num() && Slot < Skeleton->GetNumMaterials(); ++Slot)
		{
			if (Materials[Slot])
			{
				Skeleton->SetMaterial(Slot, Materials[Slot]);
			}
		}
	}
}
