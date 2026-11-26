// NEXUS: Beyond the Future

#include "NexusPowerNode.h"
#include "NexusObjectiveSubsystem.h"
#include "NexusGameData.h"
#include "NexusVisuals.h"
#include "Nexus.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/AudioComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

#define LOCTEXT_NAMESPACE "NexusPowerNode"

ANexusPowerNode::ANexusPowerNode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	auto MakeMesh = [this](const TCHAR* Name, const FVector& Location, bool bCollide)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(Root);
		Mesh->SetRelativeLocation(Location);
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetCollisionProfileName(bCollide ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
		return Mesh;
	};

	BaseMesh   = MakeMesh(TEXT("BaseMesh"),   FVector::ZeroVector, true);
	CoreMesh   = MakeMesh(TEXT("CoreMesh"),   FVector(0, 0, 95), true);
	RingLower  = MakeMesh(TEXT("RingLower"),  FVector(0, 0, 115), false);
	RingUpper  = MakeMesh(TEXT("RingUpper"),  FVector(0, 0, 235), false);
	ScreenMesh = MakeMesh(TEXT("ScreenMesh"), FVector(62, 0, 98), false);
	ScreenMesh->SetRelativeRotation(FRotator(-35, 0, 0));

	CoreLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CoreLight"));
	CoreLight->SetupAttachment(Root);
	CoreLight->SetRelativeLocation(FVector(0, 0, 175));
	CoreLight->SetMobility(EComponentMobility::Movable);
	CoreLight->SetCastShadows(false);
	CoreLight->SetAttenuationRadius(650.0f);
	CoreLight->SetIntensityUnits(ELightUnits::Candelas);
	CoreLight->SetIntensity(4.0f);

	InteractionVolume = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionVolume"));
	InteractionVolume->SetupAttachment(Root);
	InteractionVolume->SetRelativeLocation(FVector(0, 0, 100));
	InteractionVolume->InitSphereRadius(110.0f);
	InteractionVolume->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionVolume->SetGenerateOverlapEvents(false);

	NodeName = LOCTEXT("DefaultName", "Power Station");
}

void ANexusPowerNode::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::ApplyMesh(BaseMesh, Data->NodeBaseMesh, Data->DarkMetalMaterial);
		NexusVisuals::ApplyMesh(CoreMesh, Data->NodeCoreMesh, Data->EnergyMaterial);
		NexusVisuals::ApplyMesh(RingLower, Data->NodeRingMesh, Data->SteelMaterial);
		NexusVisuals::ApplyMesh(RingUpper, Data->NodeRingMesh, Data->SteelMaterial);
		NexusVisuals::ApplyMesh(ScreenMesh, Data->NodeScreenMesh, Data->EnergyMaterial);
	}
}

void ANexusPowerNode::BeginPlay()
{
	Super::BeginPlay();

	CoreMaterial = NexusVisuals::MakeEnergyMaterial(CoreMesh);
	ScreenMaterial = NexusVisuals::MakeEnergyMaterial(ScreenMesh);
	ApplyVisuals(0.0f);

	if (UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this))
	{
		Objectives->RegisterPowerNode(this);
	}

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		HumAudio = NexusVisuals::PlayLoopAttached(Data->NodeHum, CoreMesh, 0.25f);
		if (HumAudio)
		{
			HumAudio->SetPitchMultiplier(0.6f);
		}
	}
}

void ANexusPowerNode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this))
	{
		Objectives->UnregisterPowerNode(this);
	}
	Super::EndPlay(EndPlayReason);
}

bool ANexusPowerNode::CanInteract(const AActor* InteractingActor) const
{
	return State == ENexusPowerNodeState::Inactive;
}

FText ANexusPowerNode::GetInteractionPrompt() const
{
	return FText::Format(LOCTEXT("Prompt", "Activate {0}"), NodeName);
}

FVector ANexusPowerNode::GetInteractionFocusPoint() const
{
	return ScreenMesh ? ScreenMesh->GetComponentLocation() : GetActorLocation() + FVector(0, 0, 100);
}

FVector ANexusPowerNode::GetApproachLocation() const
{
	return GetActorLocation() + GetActorForwardVector() * 170.0f;
}

void ANexusPowerNode::SetInteractionHighlight(bool bInHighlighted)
{
	bHighlighted = bInHighlighted;
	if (State == ENexusPowerNodeState::Inactive)
	{
		ApplyVisuals(0.0f);
	}
}

void ANexusPowerNode::Interact(AActor* InteractingActor)
{
	if (!CanInteract(InteractingActor))
	{
		return;
	}

	State = ENexusPowerNodeState::Activating;
	ActivationElapsed = 0.0f;
	ActivatingInstigator = InteractingActor;
	SetActorTickEnabled(true);

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::PlayAt(this, Data->NodeActivate, GetActorLocation() + FVector(0, 0, 120));
	}
	UE_LOG(LogNexus, Log, TEXT("Power node %s: activation started"), *GetName());

	if (ActivationDuration <= 0.0f)
	{
		FinishActivation();
	}
}

void ANexusPowerNode::ActivateImmediately(AActor* InteractingActor)
{
	if (State == ENexusPowerNodeState::Active)
	{
		return;
	}
	ActivatingInstigator = InteractingActor;
	FinishActivation();
}

void ANexusPowerNode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (State == ENexusPowerNodeState::Activating)
	{
		ActivationElapsed += DeltaSeconds;
		const float Alpha = FMath::Clamp(ActivationElapsed / FMath::Max(ActivationDuration, KINDA_SMALL_NUMBER), 0.0f, 1.0f);
		// Flicker while charging up
		const float Flicker = Alpha < 0.85f ? (0.6f + 0.4f * FMath::Abs(FMath::Sin(ActivationElapsed * 37.0f))) : 1.0f;
		ApplyVisuals(Alpha * Flicker);
		RingLower->AddLocalRotation(FRotator(0, 360.0f * Alpha * DeltaSeconds, 0));
		RingUpper->AddLocalRotation(FRotator(0, -360.0f * Alpha * DeltaSeconds, 0));
		if (Alpha >= 1.0f)
		{
			FinishActivation();
		}
	}
	else if (State == ENexusPowerNodeState::Active)
	{
		RingLower->AddLocalRotation(FRotator(0, 45.0f * DeltaSeconds, 0));
		RingUpper->AddLocalRotation(FRotator(0, -30.0f * DeltaSeconds, 0));
		// gentle pulse
		const float Pulse = 0.9f + 0.1f * FMath::Sin(GetWorld()->GetTimeSeconds() * 2.0f);
		NexusVisuals::SetEnergy(CoreMaterial, ActiveColor, 14.0f * Pulse);
	}
}

void ANexusPowerNode::FinishActivation()
{
	State = ENexusPowerNodeState::Active;
	ApplyVisuals(1.0f);
	SetActorTickEnabled(true); // keeps rings spinning

	if (HumAudio)
	{
		HumAudio->SetPitchMultiplier(1.0f);
		HumAudio->SetVolumeMultiplier(0.45f);
	}

	UE_LOG(LogNexus, Log, TEXT("Power node %s: ACTIVE"), *GetName());

	if (UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this))
	{
		Objectives->ReportNodeActivated(this);
	}
	OnActivated.Broadcast(this);
}

void ANexusPowerNode::ApplyVisuals(float PowerAlpha)
{
	const FLinearColor Color = FLinearColor::LerpUsingHSV(InactiveColor, ActiveColor, PowerAlpha);
	const float HighlightBoost = (bHighlighted && State == ENexusPowerNodeState::Inactive) ? 3.0f : 1.0f;
	NexusVisuals::SetEnergy(CoreMaterial, Color, FMath::Lerp(0.6f, 14.0f, PowerAlpha) * HighlightBoost);
	NexusVisuals::SetEnergy(ScreenMaterial, Color, FMath::Lerp(1.5f, 6.0f, PowerAlpha) * HighlightBoost);
	if (CoreLight)
	{
		CoreLight->SetLightColor(Color);
		CoreLight->SetIntensity(FMath::Lerp(1.5f, 60.0f, PowerAlpha) * (HighlightBoost > 1.0f ? 1.5f : 1.0f));
	}
}

#undef LOCTEXT_NAMESPACE
