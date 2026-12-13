// NEXUS: Beyond the Future

#include "NexusPowerNode.h"
#include "NexusObjectiveSubsystem.h"
#include "NexusGameData.h"
#include "NexusVisuals.h"
#include "NexusGameInstance.h"
#include "Nexus.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/AudioComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "NexusPowerNode"

namespace
{
	// Core light and core glow at full power (the active level the online surge settles to)
	constexpr float ActiveLightIntensity = 60.0f;
	constexpr float ActiveCoreGlow = 14.0f;
}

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

	// Layout per docs/art/specs/PR-01_PowerStation.md: glass energy tube on a stepped base (origin),
	// separate angled console with a round screen 110 cm in front (+X)
	BaseMesh    = MakeMesh(TEXT("BaseMesh"),    FVector::ZeroVector, true);   // base tiers, tube ribs, cap (slot 2 = cap light)
	CoreMesh    = MakeMesh(TEXT("CoreMesh"),    FVector(0, 0, 40), true);     // energy column
	GlassMesh   = MakeMesh(TEXT("GlassMesh"),   FVector(0, 0, 36), false);    // additive fresnel shell
	RingLower   = MakeMesh(TEXT("RingLower"),   FVector(0, 0, 70), false);
	RingUpper   = MakeMesh(TEXT("RingUpper"),   FVector(0, 0, 200), false);
	ConsoleMesh = MakeMesh(TEXT("ConsoleMesh"), FVector(110, 0, 0), true);
	ScreenMesh  = MakeMesh(TEXT("ScreenMesh"),  FVector(123, 0, 101), false);
	ScreenMesh->SetRelativeRotation(FRotator(-35, 0, 0));
	GlassMesh->SetCastShadow(false);

	CoreLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CoreLight"));
	CoreLight->SetupAttachment(Root);
	CoreLight->SetRelativeLocation(FVector(0, 0, 140));
	CoreLight->SetMobility(EComponentMobility::Movable);
	CoreLight->SetCastShadows(false);
	CoreLight->SetAttenuationRadius(650.0f);
	CoreLight->SetIntensityUnits(ELightUnits::Candelas);
	CoreLight->SetIntensity(4.0f);

	InteractionVolume = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionVolume"));
	InteractionVolume->SetupAttachment(Root);
	InteractionVolume->SetRelativeLocation(FVector(100, 0, 100));
	InteractionVolume->InitSphereRadius(140.0f);
	InteractionVolume->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionVolume->SetGenerateOverlapEvents(false);

	NodeName = LOCTEXT("DefaultName", "Power Station");
}

void ANexusPowerNode::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Meshes carry their own per-slot materials (Scripts/Editor/build_content.py); only energy slots are driven at runtime
	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::ApplyMesh(BaseMesh, Data->NodeBaseMesh);
		NexusVisuals::ApplyMesh(CoreMesh, Data->NodeCoreMesh);
		NexusVisuals::ApplyMesh(GlassMesh, Data->NodeGlassMesh);
		NexusVisuals::ApplyMesh(RingLower, Data->NodeRingMesh);
		NexusVisuals::ApplyMesh(RingUpper, Data->NodeRingMesh);
		NexusVisuals::ApplyMesh(ConsoleMesh, Data->NodeConsoleMesh);
		NexusVisuals::ApplyMesh(ScreenMesh, Data->NodeScreenMesh);
	}
}

void ANexusPowerNode::BeginPlay()
{
	Super::BeginPlay();

	CoreMaterial = NexusVisuals::MakeEnergyMaterial(CoreMesh);
	ScreenMaterial = NexusVisuals::MakeEnergyMaterial(ScreenMesh);
	if (BaseMesh->GetNumMaterials() > 2)
	{
		CapMaterial = NexusVisuals::MakeEnergyMaterial(BaseMesh, 2);
	}
	if (GlassMesh->GetStaticMesh() && GlassMesh->GetMaterial(0))
	{
		GlassMaterial = GlassMesh->CreateDynamicMaterialInstance(0, GlassMesh->GetMaterial(0));
	}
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
	return GetActorLocation() + GetActorForwardVector() * 270.0f; // in front of the console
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
		// Online surge: the core spikes when the node comes online and eases back to its active level
		const bool bWasSurging = ActiveElapsed < OnlineSurgeDuration;
		ActiveElapsed += DeltaSeconds;
		const float SurgeLeft = OnlineSurgeDuration > 0.0f ? FMath::Clamp(1.0f - ActiveElapsed / OnlineSurgeDuration, 0.0f, 1.0f) : 0.0f;
		const float Surge = 1.0f + (FMath::Max(OnlineSurgeScale, 1.0f) - 1.0f) * FMath::Square(SurgeLeft);
		if (bWasSurging && CoreLight)
		{
			CoreLight->SetIntensity(ActiveLightIntensity * Surge); // the last surging frame lands exactly on the active level
		}
		if (!bWasSurging && !bSurgeLogged)
		{
			bSurgeLogged = true;
			UE_LOG(LogNexus, Log, TEXT("Power node %s: online surge peaked at %.0f cd, settled to %.0f cd after %.2f s"),
				*GetName(), SurgePeakIntensity, CoreLight ? CoreLight->Intensity : 0.0f, ActiveElapsed);
		}
		// gentle pulse
		const float Pulse = 0.9f + 0.1f * FMath::Sin(GetWorld()->GetTimeSeconds() * 2.0f);
		NexusVisuals::SetEnergy(CoreMaterial, ActiveColor, ActiveCoreGlow * Pulse * Surge);
	}
}

void ANexusPowerNode::FinishActivation()
{
	State = ENexusPowerNodeState::Active;
	ApplyVisuals(1.0f);
	SetActorTickEnabled(true); // keeps rings spinning and plays the online surge

	ActiveElapsed = 0.0f;
	bSurgeLogged = false;
	SurgePeakIntensity = ActiveLightIntensity * (OnlineSurgeDuration > 0.0f ? FMath::Max(OnlineSurgeScale, 1.0f) : 1.0f);
	if (CoreLight)
	{
		CoreLight->SetIntensity(SurgePeakIntensity); // the surge starts at its peak on the frame the node comes online
	}

	if (HumAudio)
	{
		HumAudio->SetPitchMultiplier(1.0f);
		HumAudio->SetVolumeMultiplier(0.45f);
	}

	UE_LOG(LogNexus, Log, TEXT("Power node %s: ACTIVE"), *GetName());

	// A short, crisp tick on the small motors when the node comes online, for the player who activated it
	// (gamepad only; softer and shorter than the damage rumble, distinct from the gateway's long large-motor rumble)
	if (const APawn* Pawn = Cast<APawn>(ActivatingInstigator.Get()))
	{
		if (APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
		{
			const bool bSent = UNexusGameInstance::PlayRumble(PC, 0.4f, 0.25f, false, true, false, true);
			UE_LOG(LogNexus, Log, TEXT("Power node %s: online rumble %s %s"), *GetName(), bSent ? TEXT("sent to") : TEXT("not sent (Vibration off) to"), *PC->GetName());
		}
	}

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
	NexusVisuals::SetEnergy(CoreMaterial, Color, FMath::Lerp(1.0f, 16.0f, PowerAlpha) * HighlightBoost);
	NexusVisuals::SetEnergy(ScreenMaterial, Color, FMath::Lerp(2.0f, 7.0f, PowerAlpha) * HighlightBoost);
	NexusVisuals::SetEnergy(CapMaterial, Color, FMath::Lerp(1.0f, 10.0f, PowerAlpha));
	NexusVisuals::SetEnergy(GlassMaterial, Color, FMath::Lerp(0.3f, 1.2f, PowerAlpha));
	if (CoreLight)
	{
		CoreLight->SetLightColor(Color);
		CoreLight->SetIntensity(FMath::Lerp(1.5f, ActiveLightIntensity, PowerAlpha) * (HighlightBoost > 1.0f ? 1.5f : 1.0f));
	}
}

#undef LOCTEXT_NAMESPACE
