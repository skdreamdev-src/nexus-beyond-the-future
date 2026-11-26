// NEXUS: Beyond the Future

#include "NexusInfoTerminal.h"
#include "NexusObjectiveSubsystem.h"
#include "NexusGameData.h"
#include "NexusVisuals.h"
#include "NexusGameMode.h"
#include "NexusPlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/Pawn.h"

#define LOCTEXT_NAMESPACE "NexusTerminal"

ANexusInfoTerminal::ANexusInfoTerminal()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(Root);
	BodyMesh->SetMobility(EComponentMobility::Movable);

	ScreenMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ScreenMesh"));
	ScreenMesh->SetupAttachment(Root);
	ScreenMesh->SetMobility(EComponentMobility::Movable);
	ScreenMesh->SetRelativeLocation(FVector(19.0f, 0.0f, 135.0f));
	ScreenMesh->SetRelativeRotation(FRotator(8.0f, 0.0f, 0.0f));
	ScreenMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	ScreenLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ScreenLight"));
	ScreenLight->SetupAttachment(Root);
	ScreenLight->SetMobility(EComponentMobility::Movable);
	ScreenLight->SetRelativeLocation(FVector(70.0f, 0.0f, 140.0f));
	ScreenLight->SetCastShadows(false);
	ScreenLight->SetAttenuationRadius(320.0f);
	ScreenLight->SetIntensityUnits(ELightUnits::Candelas);
	ScreenLight->SetIntensity(6.0f);

	InteractionVolume = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionVolume"));
	InteractionVolume->SetupAttachment(Root);
	InteractionVolume->SetRelativeLocation(FVector(0, 0, 120));
	InteractionVolume->InitSphereRadius(90.0f);
	InteractionVolume->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionVolume->SetGenerateOverlapEvents(false);

	Title = LOCTEXT("DefaultTitle", "Terminal");
}

void ANexusInfoTerminal::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::ApplyMesh(BodyMesh, Data->TerminalMesh);
		NexusVisuals::ApplyMesh(ScreenMesh, Data->TerminalScreenMesh);
	}
}

void ANexusInfoTerminal::BeginPlay()
{
	Super::BeginPlay();
	// The screen mesh carries the portrait hologram material (MI_Holo_Terminal: Color/Intensity like energy);
	// fall back to the plain energy material if no mesh material is set
	if (ScreenMesh->GetStaticMesh() && ScreenMesh->GetMaterial(0))
	{
		ScreenMaterial = ScreenMesh->CreateDynamicMaterialInstance(0, ScreenMesh->GetMaterial(0));
	}
	else
	{
		ScreenMaterial = NexusVisuals::MakeEnergyMaterial(ScreenMesh);
	}
	UpdateScreen();
}

FText ANexusInfoTerminal::GetInteractionPrompt() const
{
	return bIsBriefing ? LOCTEXT("PromptBriefing", "Access control terminal") : FText::Format(LOCTEXT("PromptLog", "Read: {0}"), Title);
}

FVector ANexusInfoTerminal::GetInteractionFocusPoint() const
{
	return ScreenMesh->GetComponentLocation();
}

FVector ANexusInfoTerminal::GetApproachLocation() const
{
	return GetActorLocation() + GetActorForwardVector() * 130.0f;
}

void ANexusInfoTerminal::SetInteractionHighlight(bool bInHighlighted)
{
	bHighlighted = bInHighlighted;
	UpdateScreen();
}

void ANexusInfoTerminal::Interact(AActor* InteractingActor)
{
	const bool bFirstRead = !bHasBeenRead;
	bHasBeenRead = true;
	UpdateScreen();

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::PlayAt(this, Data->TerminalBeep, ScreenMesh->GetComponentLocation());
	}

	if (const APawn* Pawn = Cast<APawn>(InteractingActor))
	{
		if (ANexusPlayerController* PC = Cast<ANexusPlayerController>(Pawn->GetController()))
		{
			PC->ShowTerminal(this, Title, Body);
		}
	}

	if (bFirstRead)
	{
		if (bIsBriefing)
		{
			if (UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this))
			{
				Objectives->NotifyBriefingRead();
			}
		}
		if (bIsDataLog)
		{
			if (ANexusGameMode* GM = GetWorld()->GetAuthGameMode<ANexusGameMode>())
			{
				GM->NotifyLogRead(this);
			}
		}
	}
}

void ANexusInfoTerminal::UpdateScreen()
{
	const FLinearColor Unread(1.0f, 0.55f, 0.08f);
	const FLinearColor Read(0.06f, 0.30f, 0.95f);
	const FLinearColor Color = bHasBeenRead ? Read : Unread;
	const float Intensity = bHighlighted ? 4.5f : 2.5f;
	NexusVisuals::SetEnergy(ScreenMaterial, Color, Intensity);
	ScreenLight->SetLightColor(Color);
	ScreenLight->SetIntensity(bHighlighted ? 14.0f : 6.0f);
}

#undef LOCTEXT_NAMESPACE
