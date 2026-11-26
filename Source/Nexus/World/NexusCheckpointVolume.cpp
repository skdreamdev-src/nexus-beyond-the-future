// NEXUS: Beyond the Future

#include "NexusCheckpointVolume.h"
#include "NexusPlayerController.h"
#include "NexusGameData.h"
#include "NexusVisuals.h"
#include "Nexus.h"
#include "Components/BoxComponent.h"
#include "Components/ArrowComponent.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"

#define LOCTEXT_NAMESPACE "NexusCheckpoint"

ANexusCheckpointVolume::ANexusCheckpointVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetBoxExtent(FVector(300.0f, 400.0f, 250.0f));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Box->SetGenerateOverlapEvents(true);
	Box->SetCanEverAffectNavigation(false);

	SpawnDirection = CreateDefaultSubobject<UArrowComponent>(TEXT("SpawnDirection"));
	SpawnDirection->SetupAttachment(Box);
}

void ANexusCheckpointVolume::BeginPlay()
{
	Super::BeginPlay();
	Box->OnComponentBeginOverlap.AddDynamic(this, &ANexusCheckpointVolume::HandleOverlap);
}

void ANexusCheckpointVolume::HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	ACharacter* Character = Cast<ACharacter>(OtherActor);
	if (!Character || !Character->IsPlayerControlled())
	{
		return;
	}
	ANexusPlayerController* PC = Cast<ANexusPlayerController>(Character->GetController());
	if (!PC)
	{
		return;
	}

	// Respawn at the volume center on the floor, facing the arrow
	FVector SpawnLocation = GetActorLocation();
	FHitResult Floor;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NexusCheckpointFloor), false, this);
	Params.AddIgnoredActor(Character);
	if (GetWorld()->LineTraceSingleByChannel(Floor, SpawnLocation + FVector(0, 0, 200), SpawnLocation - FVector(0, 0, 2000), ECC_Visibility, Params))
	{
		const float HalfHeight = Character->GetCapsuleComponent() ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
		SpawnLocation = Floor.ImpactPoint + FVector(0, 0, HalfHeight + 5.0f);
	}
	PC->SetRespawnTransform(FTransform(FRotator(0.0f, GetActorRotation().Yaw, 0.0f), SpawnLocation));

	if (!bReached)
	{
		bReached = true;
		UE_LOG(LogNexus, Log, TEXT("Checkpoint reached: %s"), *GetName());
		if (bAnnounce)
		{
			PC->ShowBanner(LOCTEXT("Checkpoint", "CHECKPOINT"), FText::GetEmpty(), 1.8f);
			if (const UNexusGameData* Data = UNexusGameData::Get())
			{
				NexusVisuals::Play2D(this, Data->Checkpoint, 0.6f);
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
