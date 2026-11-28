// NEXUS: Beyond the Future

#include "NexusSkyAnchor.h"
#include "Nexus.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

ANexusSkyAnchor::ANexusSkyAnchor()
{
	PrimaryActorTick.bCanEverTick = true;
	// After the camera manager has placed this frame's camera, so the sky moves with the frame that renders it
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

void ANexusSkyAnchor::BeginPlay()
{
	Super::BeginPlay();
	Offsets.Reset();
	for (AActor* Follower : Followers)
	{
		Offsets.Add(Follower ? Follower->GetActorLocation() - GetActorLocation() : FVector::ZeroVector);
	}
	if (Planet)
	{
		PlanetAxis = Planet->GetActorUpVector();
		if (UStaticMeshComponent* Mesh = Planet->FindComponentByClass<UStaticMeshComponent>())
		{
			const FVector Sun = SunDirection.GetSafeNormal();
			for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				if (UMaterialInstanceDynamic* MID = Mesh->CreateAndSetMaterialInstanceDynamic(Slot))
				{
					MID->SetVectorParameterValue(TEXT("LightDir"), FLinearColor(Sun.X, Sun.Y, Sun.Z, 0.0f));
				}
			}
		}
	}
	UE_LOG(LogNexus, Log, TEXT("Sky anchor: %d followers kept at infinity"), Followers.Num());
}

void ANexusSkyAnchor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	const FVector Camera = PC->PlayerCameraManager->GetCameraLocation();
	for (int32 i = 0; i < Followers.Num(); ++i)
	{
		if (AActor* Follower = Followers[i])
		{
			Follower->SetActorLocation(Camera + Offsets[i], false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
	if (Planet && PlanetSpinDegreesPerSecond != 0.0f)
	{
		const FQuat Spin(PlanetAxis, FMath::DegreesToRadians(PlanetSpinDegreesPerSecond * DeltaSeconds));
		Planet->SetActorRotation(Spin * Planet->GetActorQuat());
	}
}
