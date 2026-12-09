// NEXUS: Beyond the Future

#include "NexusScorchMark.h"
#include "NexusGameData.h"
#include "NexusVisuals.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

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
		if (ScorchMesh->GetMaterial(0))
		{
			ScorchMaterial = ScorchMesh->CreateDynamicMaterialInstance(0);
		}
	}
}

void ANexusScorchMark::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ElapsedTime += DeltaSeconds;
	const float Alpha = FMath::Clamp(1.0f - ElapsedTime / FMath::Max(FadeDuration, 0.1f), 0.0f, 1.0f);

	if (ScorchMaterial)
	{
		ScorchMaterial->SetScalarParameterValue(TEXT("Opacity"), Alpha);
	}

	if (Alpha <= 0.0f)
	{
		Destroy();
	}
}
