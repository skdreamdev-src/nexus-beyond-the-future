// NEXUS: Beyond the Future

#include "NexusHubReactor.h"
#include "NexusObjectiveSubsystem.h"
#include "NexusGameData.h"
#include "NexusVisuals.h"
#include "Nexus.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	// Energy slot on the reactor base (tier strips, crown light) and on the halo rings; see build_content.py
	constexpr int32 BaseEnergySlot = 2;
	constexpr int32 RingEnergySlot = 2;
}

ANexusHubReactor::ANexusHubReactor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	// The dais, glass and core never move, so they take baked lighting; only the halo rings and the light are movable
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Static);
	RootComponent = Root;

	auto MakeMesh = [this](const TCHAR* Name, const FVector& Location, bool bCollide, EComponentMobility::Type Mobility)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(Root);
		Mesh->SetRelativeLocation(Location);
		Mesh->SetMobility(Mobility);
		Mesh->SetCollisionProfileName(bCollide ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
		return Mesh;
	};

	// Layout per docs/art/specs/ENV_ModularKit.md (ENV-06): stepped dais and ribbed frame (origin), glass column
	// and energy core from 180 to 1050, halo rings at 6 m and 9 m
	BaseMesh  = MakeMesh(TEXT("BaseMesh"),  FVector::ZeroVector,     true,  EComponentMobility::Static);
	GlassMesh = MakeMesh(TEXT("GlassMesh"), FVector(0, 0, 180),      true,  EComponentMobility::Static);   // also blocks the gaps between the ribs
	CoreMesh  = MakeMesh(TEXT("CoreMesh"),  FVector(0, 0, 180),      false, EComponentMobility::Static);
	RingLower = MakeMesh(TEXT("RingLower"), FVector(0, 0, 600),      false, EComponentMobility::Movable);
	RingUpper = MakeMesh(TEXT("RingUpper"), FVector(0, 0, 900),      false, EComponentMobility::Movable);
	RingUpper->SetRelativeScale3D(FVector(0.86f, 0.86f, 1.0f));
	GlassMesh->SetCastShadow(false);
	CoreMesh->SetCastShadow(false);
	RingLower->SetCastShadow(false);
	RingUpper->SetCastShadow(false);

	CoreLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CoreLight"));
	CoreLight->SetupAttachment(Root);
	CoreLight->SetRelativeLocation(FVector(0, 0, 620));
	CoreLight->SetMobility(EComponentMobility::Movable);
	CoreLight->SetCastShadows(false);
	// Radius covers the dais. 2000 also reached the lane and mezzanine, where the camera sat inside the light volume and
	// paid for it on every pixel (perf probe 2026-11-26: up to 1.5 ms on the lane view, 1.0 ms on the hub view).
	CoreLight->SetAttenuationRadius(850.0f);
	CoreLight->SetAffectTranslucentLighting(false);
	CoreLight->SetIntensityUnits(ELightUnits::Candelas);
	CoreLight->SetIntensity(3.0f);
}

float ANexusHubReactor::LevelForProgress(int32 Activated, int32 Total, float Dormant)
{
	if (Total <= 0 || Activated <= 0)
	{
		return Dormant;
	}
	if (Activated >= Total)
	{
		return 1.0f;
	}
	// Partial power stays clearly below full: 1/3 -> 0.3, 2/3 -> 0.5 (with the default dormant level)
	const float Share = static_cast<float>(Activated) / static_cast<float>(FMath::Max(Total - 1, 1));
	return Dormant + (0.5f - Dormant) * FMath::Clamp(Share, 0.0f, 1.0f);
}

void ANexusHubReactor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Spawned during play (tests, scripted spawns): static components cannot take a new mesh at runtime and have
	// no baked lighting anyway, so they become movable. Placed reactors keep static mobility and their lightmaps.
	if (const UWorld* World = GetWorld(); World && World->IsGameWorld())
	{
		for (UStaticMeshComponent* Mesh : { BaseMesh.Get(), GlassMesh.Get(), CoreMesh.Get() })
		{
			Mesh->SetMobility(EComponentMobility::Movable);
		}
	}

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::ApplyMesh(BaseMesh, Data->ReactorBaseMesh);
		NexusVisuals::ApplyMesh(GlassMesh, Data->ReactorGlassMesh);
		NexusVisuals::ApplyMesh(CoreMesh, Data->ReactorCoreMesh);
		NexusVisuals::ApplyMesh(RingLower, Data->ReactorRingMesh);
		NexusVisuals::ApplyMesh(RingUpper, Data->ReactorRingMesh);
	}
}

void ANexusHubReactor::BeginPlay()
{
	Super::BeginPlay();

	CoreMaterial = NexusVisuals::MakeEnergyMaterial(CoreMesh);
	if (GlassMesh->GetStaticMesh() && GlassMesh->GetMaterial(0))
	{
		GlassMaterial = GlassMesh->CreateDynamicMaterialInstance(0, GlassMesh->GetMaterial(0));
	}
	for (UStaticMeshComponent* Mesh : { BaseMesh.Get(), RingLower.Get(), RingUpper.Get() })
	{
		const int32 Slot = Mesh == BaseMesh ? BaseEnergySlot : RingEnergySlot;
		if (Mesh && Mesh->GetNumMaterials() > Slot)
		{
			if (UMaterialInstanceDynamic* Trim = NexusVisuals::MakeEnergyMaterial(Mesh, Slot))
			{
				TrimMaterials.Add(Trim);
			}
		}
	}

	TargetLevel = DisplayLevelOverride >= 0.0f ? DisplayLevelOverride : DormantLevel;
	Level = TargetLevel;
	ApplyLevel(Level);

	if (DisplayLevelOverride >= 0.0f)
	{
		return;   // display stage: not wired to the power network
	}
	if (UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this))
	{
		Objectives->OnNodeProgress.AddDynamic(this, &ANexusHubReactor::HandleProgress);
		HandleProgress(Objectives->GetActivatedCount(), Objectives->GetTotalCount());
	}
	else
	{
		UE_LOG(LogNexus, Warning, TEXT("HubReactor %s: no objective subsystem, staying dormant"), *GetName());
	}
}

void ANexusHubReactor::HandleProgress(int32 Activated, int32 Total)
{
	const float NewTarget = LevelForProgress(Activated, Total, DormantLevel);
	if (NewTarget > TargetLevel + KINDA_SMALL_NUMBER)
	{
		SurgeTime = 0.7f;   // brief flicker as the new feed comes in
		UE_LOG(LogNexus, Log, TEXT("HubReactor %s: power %d/%d -> level %.2f"), *GetName(), Activated, Total, NewTarget);
	}
	TargetLevel = NewTarget;
}

void ANexusHubReactor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Level = FMath::FInterpConstantTo(Level, TargetLevel, DeltaSeconds, 1.0f / FMath::Max(RampTime, 0.1f));
	float Shown = Level;
	if (SurgeTime > 0.0f)
	{
		SurgeTime -= DeltaSeconds;
		Shown = Level * (FMath::FRand() < 0.6f ? 1.35f : 0.55f);
	}
	ApplyLevel(Shown);

	const float Speed = FMath::Lerp(3.0f, RingSpeed, Level);
	RingLower->AddLocalRotation(FRotator(0.0f, Speed * DeltaSeconds, 0.0f));
	RingUpper->AddLocalRotation(FRotator(0.0f, -Speed * 1.3f * DeltaSeconds, 0.0f));
}

void ANexusHubReactor::ApplyLevel(float InLevel)
{
	const float L = FMath::Clamp(InLevel, 0.0f, 1.4f);
	// Full power stays azure: higher core values saturate to white through bloom and tonemapping
	NexusVisuals::SetEnergy(CoreMaterial, EnergyColor, FMath::Lerp(0.6f, 6.5f, L));
	NexusVisuals::SetEnergy(GlassMaterial, EnergyColor, FMath::Lerp(0.25f, 1.0f, L));
	for (UMaterialInstanceDynamic* Trim : TrimMaterials)
	{
		NexusVisuals::SetEnergy(Trim, EnergyColor, FMath::Lerp(0.3f, 8.0f, L));
	}
	CoreLight->SetLightColor(EnergyColor * 0.6f + FLinearColor(0.2f, 0.3f, 0.4f));
	CoreLight->SetIntensity(FMath::Lerp(2.0f, 70.0f, L));
	// Dormant, the light is faint (about 9 cd) next to the baked hub lights but still costs a deferred light pass
	CoreLight->SetVisibility(L > DormantLevel + 0.02f);
}
