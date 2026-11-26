// NEXUS: Beyond the Future

#include "NexusInteractionComponent.h"
#include "NexusInteractable.h"
#include "Nexus.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "TimerManager.h"
#include "GameFramework/Pawn.h"

UNexusInteractionComponent::UNexusInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UNexusInteractionComponent::BeginPlay()
{
	Super::BeginPlay();
	GetWorld()->GetTimerManager().SetTimer(ScanTimer, this, &UNexusInteractionComponent::RefreshFocus, ScanInterval, true);
}

void UNexusInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ScanTimer);
	}
	SetFocus(nullptr);
	Super::EndPlay(EndPlayReason);
}

void UNexusInteractionComponent::RefreshFocus()
{
	const AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return;
	}

	// Dead or disabled owners can't interact
	if (const APawn* Pawn = Cast<APawn>(Owner); Pawn && !Pawn->IsPlayerControlled() && !Pawn->GetController())
	{
		SetFocus(nullptr);
		return;
	}

	const FVector Origin = Owner->GetActorLocation();
	const FVector Forward = Owner->GetActorForwardVector().GetSafeNormal2D();
	const float CosLimit = FMath::Cos(FMath::DegreesToRadians(MaxFacingAngle));

	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(NexusInteractionScan), false, Owner);
	World->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity, ObjectParams, FCollisionShape::MakeSphere(InteractionRadius), QueryParams);

	AActor* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	TSet<AActor*> Seen;

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Candidate = Overlap.GetActor();
		if (!Candidate || Seen.Contains(Candidate))
		{
			continue;
		}
		Seen.Add(Candidate);

		INexusInteractable* Interactable = Cast<INexusInteractable>(Candidate);
		if (!Interactable || !Interactable->CanInteract(Owner))
		{
			continue;
		}

		const FVector FocusPoint = Interactable->GetInteractionFocusPoint();
		FVector ToTarget = FocusPoint - Origin;
		const float Distance2D = ToTarget.Size2D();
		ToTarget.Z = 0.0f;
		const FVector Dir = ToTarget.GetSafeNormal();
		const float Facing = Distance2D < 60.0f ? 1.0f : FVector::DotProduct(Forward, Dir);
		if (Facing < CosLimit)
		{
			continue;
		}

		// Line of sight from roughly chest height; anything other than the target itself blocks
		FHitResult Hit;
		FCollisionQueryParams LosParams(SCENE_QUERY_STAT(NexusInteractionLOS), false, Owner);
		const FVector Eye = Origin + FVector(0, 0, 50.0f);
		if (World->LineTraceSingleByChannel(Hit, Eye, FocusPoint, ECC_Visibility, LosParams) && Hit.GetActor() != Candidate)
		{
			continue;
		}

		const float Score = Distance2D + (1.0f - Facing) * 300.0f;
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Candidate;
		}
	}

	SetFocus(Best);

	// The prompt can change while focused (e.g. a node finishing activation)
	if (INexusInteractable* Focused = Cast<INexusInteractable>(FocusedActor.Get()))
	{
		const FText Prompt = Focused->GetInteractionPrompt();
		if (!Prompt.EqualTo(FocusedPrompt))
		{
			FocusedPrompt = Prompt;
			OnFocusChanged.Broadcast(FocusedActor.Get(), FocusedPrompt);
		}
	}
}

void UNexusInteractionComponent::SetFocus(AActor* NewFocus)
{
	if (FocusedActor.Get() == NewFocus)
	{
		return;
	}

	if (INexusInteractable* Old = Cast<INexusInteractable>(FocusedActor.Get()))
	{
		Old->SetInteractionHighlight(false);
	}

	FocusedActor = NewFocus;
	FocusedPrompt = FText::GetEmpty();

	if (INexusInteractable* New = Cast<INexusInteractable>(NewFocus))
	{
		New->SetInteractionHighlight(true);
		FocusedPrompt = New->GetInteractionPrompt();
	}

	OnFocusChanged.Broadcast(NewFocus, FocusedPrompt);
}

bool UNexusInteractionComponent::TryInteract()
{
	AActor* Target = FocusedActor.Get();
	INexusInteractable* Interactable = Cast<INexusInteractable>(Target);
	if (!Interactable || !Interactable->CanInteract(GetOwner()))
	{
		return false;
	}

	UE_LOG(LogNexus, Log, TEXT("%s interacts with %s"), *GetNameSafe(GetOwner()), *GetNameSafe(Target));
	Interactable->Interact(GetOwner());
	RefreshFocus();
	return true;
}
