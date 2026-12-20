// NEXUS: Beyond the Future

#include "NexusPoweredLight.h"
#include "Nexus.h"
#include "NexusObjectiveSubsystem.h"
#include "NexusGameData.h"
#include "NexusVisuals.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

ANexusPoweredLight::ANexusPoweredLight()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Fixture = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Fixture"));
	Fixture->SetupAttachment(Root);
	Fixture->SetMobility(EComponentMobility::Movable);
	Fixture->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Fixture->SetCastShadow(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Root);
	Light->SetRelativeLocation(FVector(0, 0, -30));
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetCastShadows(false);
	Light->SetIntensityUnits(ELightUnits::Candelas);
}

void ANexusPoweredLight::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Light->SetAttenuationRadius(Radius);
	Fixture->SetVisibility(bShowFixture);
	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::ApplyMesh(Fixture, Data->LightFixtureMesh, Data->EnergyMaterial);
	}
}

void ANexusPoweredLight::BeginPlay()
{
	Super::BeginPlay();
	FixtureMaterial = NexusVisuals::MakeEnergyMaterial(Fixture);
	ApplyLevel(0.0f, bEmergencyWhileUnpowered);

	if (UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this))
	{
		Objectives->OnNodeProgress.AddDynamic(this, &ANexusPoweredLight::HandleProgress);
		HandleProgress(Objectives->GetActivatedCount(), Objectives->GetTotalCount());
	}
}

void ANexusPoweredLight::HandleProgress(int32 Activated, int32 Total)
{
	if (!bPowered && Activated >= RequiredActiveNodes)
	{
		bPowered = true;
		float Delay = 0.0f;
		const UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this);
		if (const AActor* Node = Objectives ? Objectives->GetLastActivatedNode() : nullptr)
		{
			const float Distance = FVector::Dist(Node->GetActorLocation(), GetActorLocation());
			Delay = ComputeWaveDelay(Distance, PowerWaveSpeed, MaxPowerWaveDelay);
			UE_LOG(LogNexus, Log, TEXT("Powered light %s: %.0f m from %s, power arrives in %.2f s"), *GetName(), Distance / 100.0f, *Node->GetName(), Delay);
		}
		PowerUpElapsed = -Delay;
		SetActorTickEnabled(true);
	}
}

float ANexusPoweredLight::ComputeWaveDelay(float Distance, float Speed, float MaxDelay)
{
	return Speed > 0.0f ? FMath::Clamp(Distance / Speed, 0.0f, FMath::Max(0.0f, MaxDelay)) : 0.0f;
}

void ANexusPoweredLight::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	PowerUpElapsed += DeltaSeconds;
	if (PowerUpElapsed < 0.0f)
	{
		return;   // the wave is still on its way: stay dark (or amber)
	}
	// Short fluorescent-style flicker, then steady
	const float Duration = 1.2f;
	if (PowerUpElapsed < Duration)
	{
		const float Flicker = FMath::FRand() < 0.55f ? 1.0f : 0.1f;
		ApplyLevel((PowerUpElapsed / Duration) * Flicker, false);
	}
	else
	{
		ApplyLevel(1.0f, false);
		SetActorTickEnabled(false);
	}
}

void ANexusPoweredLight::ApplyLevel(float Level, bool bEmergency)
{
	if (bEmergency)
	{
		const FLinearColor Amber(1.0f, 0.38f, 0.06f);
		Light->SetLightColor(Amber);
		Light->SetIntensity(PoweredIntensity * 0.15f);
		Light->SetVisibility(true);
		NexusVisuals::SetEnergy(FixtureMaterial, Amber, 3.0f);
		return;
	}
	Light->SetVisibility(Level > 0.01f);
	Light->SetLightColor(PoweredColor);
	Light->SetIntensity(PoweredIntensity * Level);
	NexusVisuals::SetEnergy(FixtureMaterial, PoweredColor, FMath::Lerp(0.15f, 10.0f, Level));
}
