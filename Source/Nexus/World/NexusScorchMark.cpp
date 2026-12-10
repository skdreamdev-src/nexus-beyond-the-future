// NEXUS: Beyond the Future

#include "NexusScorchMark.h"
#include "NexusGameData.h"
#include "NexusVisuals.h"
#include "Components/StaticMeshComponent.h"

ANexusScorchMark::ANexusScorchMark()
{
	PrimaryActorTick.TickInterval = 0.016f;
	PrimaryActorTick.bStartWithTickEnabled = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	ScorchMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ScorchMesh"));
	ScorchMesh->SetupAttachment(RootComponent);
	ScorchMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ScorchMesh->SetGenerateOverlapEvents(false);
	ScorchMesh->SetCastShadow(false);
	ScorchMesh->SetReceivesDecals(false);
}

void ANexusScorchMark::BeginPlay()
{
	Super::BeginPlay();
	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::ApplyMesh(ScorchMesh, Data->ScorchMesh);
	}
}

void ANexusScorchMark::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ElapsedTime += DeltaSeconds;

	// The mark's material is opaque (no translucency on this GPU budget), so it fades by shrinking: full size for the first
	// half of FadeDuration, then down to nothing. (The first version set an "Opacity" parameter the material does not
	// have, so the mark stayed full size and vanished at once; review, ADR-033.)
	const float Duration = FMath::Max(FadeDuration, 0.1f);
	const float Shrink = FMath::Clamp((ElapsedTime - 0.5f * Duration) / (0.5f * Duration), 0.0f, 1.0f);
	const float Scale = 1.0f - Shrink * Shrink;
	ScorchMesh->SetRelativeScale3D(FVector(Scale, Scale, 1.0f));
	if (ElapsedTime >= Duration)
	{
		Destroy();
	}
}
