// NEXUS: Beyond the Future

#include "NexusPoweredLight.h"
#include "Nexus.h"
#include "NexusObjectiveSubsystem.h"
#include "NexusGameData.h"
#include "NexusVisuals.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"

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
	if (!bCaught)
	{
		bCaught = true;
		PlayRelayClunk();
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

void ANexusPoweredLight::PlayRelayClunk()
{
	const float HearingRange = 3600.0f;   // SA_World is silent beyond this (4 m radius + 32 m falloff)
	const float MinGap = 0.08f;           // the clunk lasts 0.15 s, so at most two overlap
	const float ClunkPitch = 0.4f;        // the short UI click, slowed down into a low knock

	const UNexusGameData* Data = UNexusGameData::Get();
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this);
	if (!Data || !Data->UIClick || !Player || !Objectives || RelayClunkVolume <= 0.0f)
	{
		return;
	}
	// Out of earshot lights must not use up the gap of one the player can hear
	const float Distance = FVector::Dist(Player->GetActorLocation(), GetActorLocation());
	if (Distance > HearingRange || !Objectives->TryClaimRelayClunk(GetWorld()->GetTimeSeconds(), MinGap))
	{
		return;
	}
	NexusVisuals::PlayAt(this, Data->UIClick, GetActorLocation(), RelayClunkVolume, ClunkPitch);
	UE_LOG(LogNexus, Log, TEXT("Powered light %s: relay clunk, %.0f m from the player"), *GetName(), Distance / 100.0f);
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
