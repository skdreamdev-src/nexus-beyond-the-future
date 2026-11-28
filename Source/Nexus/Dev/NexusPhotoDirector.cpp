// NEXUS: Beyond the Future

#include "NexusPhotoDirector.h"
#include "NexusPlayerController.h"
#include "NexusHUDWidget.h"
#include "NexusGameInstance.h"
#include "NexusGateway.h"
#include "NexusInteractable.h"
#include "NexusSecurityDrone.h"
#include "Nexus.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"

UNexusPhotoDirector::UNexusPhotoDirector()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
}

void UNexusPhotoDirector::Request(const FString& Tag, AActor* Subject, EFraming Framing, float Delay)
{
	if (Seen.Contains(Tag))
	{
		return;
	}
	Seen.Add(Tag);
	Queue.Add({ Tag, Subject, Framing, Clock + Delay });
}

void UNexusPhotoDirector::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	switch (Phase)
	{
	case EPhase::Idle:
		Clock += DeltaTime;
		for (int32 i = 0; i < Queue.Num(); ++i)
		{
			if (Queue[i].At <= Clock)
			{
				const FRequest Photo = Queue[i];
				Queue.RemoveAt(i);
				Begin(Photo);
				break;
			}
		}
		break;

	case EPhase::Settling:
		// Time is frozen; these frames let temporal anti-aliasing converge after the camera cut
		if (++Frames >= 14)
		{
			if (APlayerController* PC = Cast<APlayerController>(GetOwner()))
			{
				PC->ConsoleCommand(FString::Printf(TEXT("HighResShot %s filename=%s"), *Size, *CurrentName), false);
			}
			Phase = EPhase::Capturing;
			Frames = 0;
		}
		break;

	case EPhase::Capturing:
		if (++Frames >= 8 && !GIsHighResScreenshot)
		{
			End();
		}
		break;
	}
}

void UNexusPhotoDirector::Begin(const FRequest& Photo)
{
	ANexusPlayerController* PC = Cast<ANexusPlayerController>(GetOwner());
	if (!PC || !PC->GetPawn())
	{
		return;
	}
	CurrentName = FString::Printf(TEXT("Photo_%02d_%s.png"), Index, *Photo.Tag);
	UGameplayStatics::SetGlobalTimeDilation(this, 0.0001f);
	if (UNexusHUDWidget* HUD = PC->GetHUDWidget())
	{
		HUDVisibility = HUD->GetVisibility();
		HUD->SetVisibility(ESlateVisibility::Hidden);
	}

	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	float Fov = 70.0f;
	// A cinematic (the ending) owns the view: photograph what it shows rather than cutting its blend short
	const bool bCinematicView = PC->IsInCinematic() || PC->GetViewTarget() != PC->GetPawn()
		|| (PC->PlayerCameraManager && PC->PlayerCameraManager->PendingViewTarget.Target != nullptr);
	PreviousViewTarget = PC->GetViewTarget();
	bOwnCamera = !bCinematicView && Compose(Photo, Location, Rotation, Fov);
	if (bOwnCamera)
	{
		if (!Camera)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Camera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(Rotation, Location), Params);
		}
		if (Camera)
		{
			Camera->SetActorLocationAndRotation(Location, Rotation);
			Camera->GetCameraComponent()->SetFieldOfView(Fov);
			Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
			PC->SetViewTarget(Camera);
		}
		else
		{
			bOwnCamera = false;
		}
	}
	const FString Line = FString::Printf(TEXT("photo %s with %s"), *CurrentName,
		bOwnCamera ? TEXT("a framed camera") : (bCinematicView ? TEXT("the cinematic camera") : TEXT("the gameplay camera")));
	UE_LOG(LogNexus, Display, TEXT("NEXUS_PHOTO: %s"), *Line);
	if (const UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->Trace(Line);
	}
	Phase = EPhase::Settling;
	Frames = 0;
}

void UNexusPhotoDirector::End()
{
	if (ANexusPlayerController* PC = Cast<ANexusPlayerController>(GetOwner()))
	{
		if (bOwnCamera)
		{
			AActor* Back = PreviousViewTarget ? PreviousViewTarget.Get() : PC->GetPawn();
			if (Back)
			{
				PC->SetViewTarget(Back);
			}
		}
		PreviousViewTarget = nullptr;
		if (UNexusHUDWidget* HUD = PC->GetHUDWidget())
		{
			HUD->SetVisibility(HUDVisibility);
		}
	}
	UGameplayStatics::SetGlobalTimeDilation(this, 1.0f);
	++Index;
	Phase = EPhase::Idle;
}

bool UNexusPhotoDirector::Clear(const FVector& From, const FVector& To, const AActor* IgnoreA, const AActor* IgnoreB) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NexusPhotoLine), false);
	if (IgnoreA)
	{
		Params.AddIgnoredActor(IgnoreA);
	}
	if (IgnoreB)
	{
		Params.AddIgnoredActor(IgnoreB);
	}
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params);
}

bool UNexusPhotoDirector::Compose(const FRequest& Photo, FVector& OutLocation, FRotator& OutRotation, float& OutFov) const
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	const APawn* Hero = PC ? PC->GetPawn() : nullptr;
	if (!Hero)
	{
		return false;
	}
	const AActor* Subject = Photo.Subject.Get();
	const FVector Chest = Hero->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f);
	const FVector Forward = Hero->GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	const FVector Target = Subject ? FocusPoint(Subject) : Chest;

	// Candidate camera positions and the point each one looks at, best first
	TArray<TPair<FVector, FVector>> Candidates;
	switch (Photo.Framing)
	{
	case EFraming::OverShoulder:
		for (const float Side : { 1.0f, -1.0f })
		{
			Candidates.Add({ Chest - Forward * 330.0f + Right * Side * 110.0f + FVector(0.0f, 0.0f, 90.0f), Chest + Forward * 2500.0f + FVector(0.0f, 0.0f, 250.0f) });
		}
		OutFov = 75.0f;
		break;

	case EFraming::HeroFront:
		for (const float Side : { 1.0f, -1.0f })
		{
			for (const float Distance : { 380.0f, 300.0f })
			{
				Candidates.Add({ Chest + (Forward * 0.8f + Right * Side * 0.6f).GetSafeNormal() * Distance + FVector(0.0f, 0.0f, 30.0f), Chest });
			}
		}
		OutFov = 60.0f;
		break;

	case EFraming::Pair:
	{
		if (!Subject)
		{
			return false;
		}
		const FVector Dir = (Target - Chest).GetSafeNormal2D();
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Dir);
		const float Separation = FVector::Dist2D(Chest, Target);
		const FVector Mid = (Chest + Target) * 0.5f;
		for (const float Sign : { 1.0f, -1.0f })
		{
			for (const float Scale : { 1.0f, 1.3f, 0.8f })
			{
				const float Distance = FMath::Clamp(Separation * 0.9f * Scale + 250.0f, 350.0f, 1600.0f);
				Candidates.Add({ Mid - Dir * Separation * 0.35f + Side * Sign * Distance + FVector(0.0f, 0.0f, 110.0f), Mid });
			}
		}
		OutFov = 60.0f;
		break;
	}

	case EFraming::Shoulder:
	{
		if (!Subject)
		{
			return false;
		}
		const FVector Dir = (Target - Chest).GetSafeNormal2D();
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Dir);
		for (const float Sign : { 1.0f, -1.0f })
		{
			for (const float Back : { 300.0f, 220.0f })
			{
				Candidates.Add({ Chest - Dir * Back + Side * Sign * 110.0f + FVector(0.0f, 0.0f, 70.0f), FMath::Lerp(Chest, Target, 0.6f) });
			}
		}
		OutFov = 65.0f;
		break;
	}

	case EFraming::Gateway:
	{
		if (!Subject)
		{
			return false;
		}
		const FVector Dir = (Target - Chest).GetSafeNormal2D();
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Dir);
		for (const float Sign : { 1.0f, -1.0f })
		{
			for (const float Back : { 520.0f, 380.0f })
			{
				Candidates.Add({ Chest - Dir * Back + Side * Sign * 160.0f + FVector(0.0f, 0.0f, 120.0f), FMath::Lerp(Chest, Target, 0.55f) });
			}
		}
		OutFov = 70.0f;
		break;
	}
	}

	for (const TPair<FVector, FVector>& Candidate : Candidates)
	{
		const FVector& Location = Candidate.Key;
		if (GetWorld()->OverlapAnyTestByChannel(Location, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(30.0f)))
		{
			continue;   // inside a wall or a prop
		}
		if (!Clear(Location, Chest, Hero, Subject))
		{
			continue;
		}
		if (Subject && Photo.Framing != EFraming::OverShoulder && !Clear(Location, Target, Hero, Subject))
		{
			continue;
		}
		OutLocation = Location;
		OutRotation = (Candidate.Value - Location).Rotation();
		return true;
	}
	return false;
}

FVector UNexusPhotoDirector::FocusPoint(const AActor* Subject) const
{
	// Not the actor's component bounds: they include the gateway's 90 m beacon and the drone's stretched laser beam
	if (const ANexusGateway* Gate = Cast<ANexusGateway>(Subject))
	{
		return Gate->GetPortalCenter();
	}
	if (const INexusInteractable* Interactable = Cast<INexusInteractable>(Subject))
	{
		return Interactable->GetInteractionFocusPoint();
	}
	if (const ANexusSecurityDrone* Drone = Cast<ANexusSecurityDrone>(Subject))
	{
		return Drone->GetActorLocation() + FVector(0.0f, 0.0f, Drone->HoverHeight);
	}
	return Subject->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f);
}
