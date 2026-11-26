// NEXUS: Beyond the Future

#include "NexusHealthPickup.h"
#include "NexusCharacter.h"
#include "NexusGameData.h"
#include "NexusVisuals.h"
#include "Nexus.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "TimerManager.h"

namespace
{
	constexpr float CaseHeight = 40.0f;   // case pivot height above the floor
	constexpr float BobAmplitude = 6.0f;
	constexpr float SpinDegPerSec = 70.0f;
}

ANexusHealthPickup::ANexusHealthPickup()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.0f;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	Trigger->SetupAttachment(Root);
	Trigger->SetRelativeLocation(FVector(0.0f, 0.0f, 90.0f));
	Trigger->InitSphereRadius(90.0f);
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Trigger->SetGenerateOverlapEvents(true);
	Trigger->SetCanEverAffectNavigation(false);

	CaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CaseMesh"));
	CaseMesh->SetupAttachment(Root);
	CaseMesh->SetMobility(EComponentMobility::Movable);
	CaseMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	CaseMesh->SetRelativeLocation(FVector(0.0f, 0.0f, CaseHeight));

	RingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RingMesh"));
	RingMesh->SetupAttachment(Root);
	RingMesh->SetMobility(EComponentMobility::Movable);
	RingMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	RingMesh->SetCastShadow(false);
	RingMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 1.0f));

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	Glow->SetMobility(EComponentMobility::Movable);
	Glow->SetCastShadows(false);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(6.0f);
	Glow->SetAttenuationRadius(260.0f);
	Glow->SetLightColor(FLinearColor(0.55f, 0.75f, 1.0f));
	Glow->SetRelativeLocation(FVector(0.0f, 0.0f, 60.0f));
}

void ANexusHealthPickup::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::ApplyMesh(CaseMesh, Data->HealthPackMesh);
		NexusVisuals::ApplyMesh(RingMesh, Data->PickupRingMesh);
	}
}

void ANexusHealthPickup::BeginPlay()
{
	Super::BeginPlay();
	Phase = FMath::FRandRange(0.0f, 2.0f * PI);
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &ANexusHealthPickup::HandleOverlap);
}

void ANexusHealthPickup::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Phase += DeltaSeconds * 2.2f;
	CaseMesh->SetRelativeLocation(FVector(0.0f, 0.0f, CaseHeight + BobAmplitude * FMath::Sin(Phase)));
	CaseMesh->AddLocalRotation(FRotator(0.0f, SpinDegPerSec * DeltaSeconds, 0.0f));
}

void ANexusHealthPickup::HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	ANexusCharacter* Character = Cast<ANexusCharacter>(OtherActor);
	if (!Character || !Character->IsPlayerControlled() || bConsumed)
	{
		return;
	}
	if (!TryConsume(Character) && !RetryTimer.IsValid())
	{
		// Full health: keep checking while the player stands in the trigger
		GetWorldTimerManager().SetTimer(RetryTimer, this, &ANexusHealthPickup::RetryOverlapping, 0.4f, true);
	}
}

void ANexusHealthPickup::RetryOverlapping()
{
	TArray<AActor*> Overlapping;
	Trigger->GetOverlappingActors(Overlapping, ANexusCharacter::StaticClass());
	bool bPlayerInside = false;
	for (AActor* Actor : Overlapping)
	{
		ANexusCharacter* Character = Cast<ANexusCharacter>(Actor);
		if (Character && Character->IsPlayerControlled())
		{
			bPlayerInside = true;
			if (TryConsume(Character))
			{
				break;
			}
		}
	}
	if (bConsumed || !bPlayerInside)
	{
		GetWorldTimerManager().ClearTimer(RetryTimer);
	}
}

bool ANexusHealthPickup::TryConsume(ANexusCharacter* Character)
{
	if (bConsumed || !Character || Character->IsDead() || Character->GetCurrentHP() >= Character->GetMaxHP())
	{
		return false;
	}
	bConsumed = true;
	Character->ApplyHealing(HealAmount, this);
	UE_LOG(LogNexus, Log, TEXT("HealthPickup %s: healed %.0f (HP now %.0f / %.0f)"), *GetName(), HealAmount, Character->GetCurrentHP(), Character->GetMaxHP());

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::PlayAt(this, Data->PickupSound, GetActorLocation(), 0.8f);
	}
	CaseMesh->SetVisibility(false);
	RingMesh->SetVisibility(false);
	Glow->SetVisibility(false);
	Trigger->SetGenerateOverlapEvents(false);
	SetActorTickEnabled(false);
	return true;
}
