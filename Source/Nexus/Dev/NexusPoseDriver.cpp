// NEXUS: Beyond the Future

#include "NexusPoseDriver.h"
#include "Nexus.h"
#include "AnimNotify_DoAttackTrace.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"

namespace
{
	struct FPieceBox
	{
		FVector Center;
		FVector Axis[3];
		FVector Extent;
		FString Name;
	};

	bool MakePieceBox(const UStaticMeshComponent* Piece, FPieceBox& Out)
	{
		const UStaticMesh* Mesh = Piece ? Piece->GetStaticMesh() : nullptr;
		if (!Mesh || !Piece->IsVisible())
		{
			return false;
		}
		const FBox Local = Mesh->GetBoundingBox();
		const FTransform T = Piece->GetComponentTransform();
		Out.Center = T.TransformPosition(Local.GetCenter());
		Out.Axis[0] = T.GetUnitAxis(EAxis::X);
		Out.Axis[1] = T.GetUnitAxis(EAxis::Y);
		Out.Axis[2] = T.GetUnitAxis(EAxis::Z);
		Out.Extent = Local.GetExtent() * T.GetScale3D().GetAbs();
		Out.Name = FString::Printf(TEXT("%s@%s"), *Mesh->GetName(), *Piece->GetAttachSocketName().ToString());
		return true;
	}

	/** Separating-axis test for two oriented boxes: 0 when apart, otherwise the smallest overlap over the 15 axes */
	float Interpenetration(const FPieceBox& A, const FPieceBox& B)
	{
		const FVector D = B.Center - A.Center;
		float Depth = TNumericLimits<float>::Max();
		auto Overlap = [&](const FVector& RawAxis) -> bool
		{
			const double Len = RawAxis.Size();
			if (Len < 1e-4)
			{
				return true;   // parallel edges: this axis is covered by the face axes
			}
			const FVector N = RawAxis / Len;
			double Ra = 0.0, Rb = 0.0;
			for (int32 I = 0; I < 3; ++I)
			{
				Ra += A.Extent[I] * FMath::Abs(FVector::DotProduct(A.Axis[I], N));
				Rb += B.Extent[I] * FMath::Abs(FVector::DotProduct(B.Axis[I], N));
			}
			const double Amount = Ra + Rb - FMath::Abs(FVector::DotProduct(D, N));
			Depth = FMath::Min(Depth, static_cast<float>(Amount));
			return Amount > 0.0;
		};
		for (int32 I = 0; I < 3; ++I)
		{
			if (!Overlap(A.Axis[I]) || !Overlap(B.Axis[I]))
			{
				return 0.0f;
			}
		}
		for (int32 I = 0; I < 3; ++I)
		{
			for (int32 J = 0; J < 3; ++J)
			{
				if (!Overlap(FVector::CrossProduct(A.Axis[I], B.Axis[J])))
				{
					return 0.0f;
				}
			}
		}
		return Depth;
	}
}

ANexusPoseDriver::ANexusPoseDriver()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

float ANexusPoseDriver::StrikeTime(const UAnimMontage* InMontage, int32 Index)
{
	if (!InMontage || Index < 0)
	{
		return -1.0f;
	}
	TArray<float> Times;
	for (const FAnimNotifyEvent& Event : InMontage->Notifies)
	{
		if (Cast<UAnimNotify_DoAttackTrace>(Event.Notify))
		{
			Times.Add(Event.GetTriggerTime());
		}
	}
	Times.Sort();
	return Times.IsValidIndex(Index) ? Times[Index] : -1.0f;
}

void ANexusPoseDriver::BeginPlay()
{
	Super::BeginPlay();

	// The subject's anim instance needs a tick before it accepts a montage
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateUObject(this, &ANexusPoseDriver::ApplyPose), 0.2f, false);
}

void ANexusPoseDriver::ApplyPose()
{
	UAnimInstance* Anim = Subject && Subject->GetMesh() ? Subject->GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || !Montage)
	{
		UE_LOG(LogNexus, Warning, TEXT("NEXUS_POSE: %s has no subject, anim instance or montage"), *PoseLabel);
		return;
	}

	const float Strike = StrikeTime(Montage, StrikeIndex);
	if (StrikeIndex >= 0 && Strike < 0.0f)
	{
		UE_LOG(LogNexus, Warning, TEXT("NEXUS_POSE: %s: %s has no strike %d"), *PoseLabel, *Montage->GetName(), StrikeIndex);
		return;
	}
	const float Time = FMath::Clamp((StrikeIndex >= 0 ? Strike : FreezeTime) + TimeOffset, 0.0f, Montage->GetPlayLength());

	IdleDepths = MeasurePairs();
	if (Anim->Montage_Play(Montage, 1.0f) <= 0.0f)
	{
		UE_LOG(LogNexus, Warning, TEXT("NEXUS_POSE: %s: %s did not play"), *PoseLabel, *Montage->GetName());
		return;
	}
	Anim->Montage_SetPosition(Montage, Time);
	Anim->Montage_Pause(Montage);

	const int32 Section = Montage->GetSectionIndexFromPosition(Time);
	UE_LOG(LogNexus, Display, TEXT("NEXUS_POSE: %s = %s at %.2f s (section %s, strike %d %+.2f s)"), *PoseLabel, *Montage->GetName(), Time,
		*Montage->GetSectionName(Section).ToString(), StrikeIndex, TimeOffset);

	// Measure once the montage has fully blended in (the pose stays frozen)
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateUObject(this, &ANexusPoseDriver::CheckClearance), 0.6f, false);
}

TMap<FString, float> ANexusPoseDriver::MeasurePairs() const
{
	TMap<FString, float> Depths;
	const USkeletalMeshComponent* Body = Subject ? Subject->GetMesh() : nullptr;
	if (!Body)
	{
		return Depths;
	}
	TArray<FPieceBox> Boxes;
	for (const USceneComponent* Child : Body->GetAttachChildren())
	{
		FPieceBox Box;
		if (MakePieceBox(Cast<UStaticMeshComponent>(Child), Box))
		{
			Boxes.Add(Box);
		}
	}
	for (int32 I = 0; I < Boxes.Num(); ++I)
	{
		for (int32 J = I + 1; J < Boxes.Num(); ++J)
		{
			const float Depth = Interpenetration(Boxes[I], Boxes[J]);
			const FString Key = Boxes[I].Name < Boxes[J].Name ? Boxes[I].Name + TEXT(" | ") + Boxes[J].Name : Boxes[J].Name + TEXT(" | ") + Boxes[I].Name;
			// Several identical pieces can share a bone; keep the deepest
			Depths.FindOrAdd(Key) = FMath::Max(Depths.FindRef(Key), Depth);
		}
	}
	return Depths;
}

void ANexusPoseDriver::CheckClearance()
{
	const TMap<FString, float> Depths = MeasurePairs();
	TArray<TPair<FString, float>> Clips;
	for (const TPair<FString, float>& Pair : Depths)
	{
		const float Gain = Pair.Value - IdleDepths.FindRef(Pair.Key);
		if (Gain > ClearanceTolerance)
		{
			Clips.Emplace(Pair.Key, Gain);
		}
	}
	Clips.Sort([](const TPair<FString, float>& A, const TPair<FString, float>& B) { return A.Value > B.Value; });
	UE_LOG(LogNexus, Display, TEXT("NEXUS_POSE_CLEARANCE: %s: %d piece pairs, %d gained more than %.1f cm of overlap over idle"),
		*PoseLabel, Depths.Num(), Clips.Num(), ClearanceTolerance);
	for (const TPair<FString, float>& Clip : Clips)
	{
		UE_LOG(LogNexus, Display, TEXT("NEXUS_POSE_CLIP: %s: %s +%.1f cm (now %.1f cm)"), *PoseLabel, *Clip.Key, Clip.Value, Depths.FindRef(Clip.Key));
	}
}
