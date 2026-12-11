// NEXUS: Beyond the Future

#include "NexusGateway.h"
#include "NexusObjectiveSubsystem.h"
#include "NexusGameData.h"
#include "NexusVisuals.h"
#include "NexusGameMode.h"
#include "NexusPlayerController.h"
#include "NexusGameInstance.h"
#include "Nexus.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/AudioComponent.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "NexusGateway"

ANexusGateway::ANexusGateway()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	auto MakeMesh = [this](const TCHAR* Name, bool bCollide)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(Root);
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetCollisionProfileName(bCollide ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
		return Mesh;
	};

	BaseMesh = MakeMesh(TEXT("BaseMesh"), true);
	FrameMesh = MakeMesh(TEXT("FrameMesh"), true);
	InnerRingMesh = MakeMesh(TEXT("InnerRingMesh"), false);
	PortalMesh = MakeMesh(TEXT("PortalMesh"), false);
	BeaconMesh = MakeMesh(TEXT("BeaconMesh"), false);
	StairsMesh = MakeMesh(TEXT("StairsMesh"), false);   // visual only: the ramp below carries the player
	BeaconMesh->SetCastShadow(false);
	PortalMesh->SetCastShadow(false);

	// Hidden ramp under the front stairs: the top face runs from the stairs foot (x 740, z 0) to the
	// platform lip (x 410, z ThresholdHeight); extended 40 cm below the floor at the foot.
	{
		const FVector Foot(740.0f, 0.0f, 0.0f);
		const FVector Lip(410.0f, 0.0f, ThresholdHeight);
		const float SlopeLength = FVector::Dist(Foot, Lip);
		const FVector Down = (Foot - Lip) / SlopeLength;            // unit vector down the slope (+X, -Z)
		const FVector Normal(-Down.Z, 0.0f, Down.X);                // upward face normal
		constexpr float Extension = 40.0f, HalfThickness = 10.0f;
		const FVector TopCenter = (Foot + Lip) * 0.5f + Down * (Extension * 0.5f);

		StairsRamp = CreateDefaultSubobject<UBoxComponent>(TEXT("StairsRamp"));
		StairsRamp->SetupAttachment(Root);
		StairsRamp->SetBoxExtent(FVector(SlopeLength * 0.5f + Extension * 0.5f, 500.0f, HalfThickness));
		StairsRamp->SetRelativeLocation(TopCenter - Normal * HalfThickness);
		StairsRamp->SetRelativeRotation(FRotator(FMath::RadiansToDegrees(FMath::Atan2(Down.Z, Down.X)), 0.0f, 0.0f));
		StairsRamp->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		StairsRamp->SetCanEverAffectNavigation(true);
		StairsRamp->SetHiddenInGame(true);
	}

	PortalLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("PortalLight"));
	PortalLight->SetupAttachment(Root);
	PortalLight->SetMobility(EComponentMobility::Movable);
	PortalLight->SetCastShadows(false);
	PortalLight->SetAttenuationRadius(3200.0f);
	PortalLight->SetIntensityUnits(ELightUnits::Candelas);

	Barrier = CreateDefaultSubobject<UBoxComponent>(TEXT("Barrier"));
	Barrier->SetupAttachment(Root);
	Barrier->SetBoxExtent(FVector(40.0f, 700.0f, 600.0f));
	Barrier->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	// The baked NavMesh must include the portal floor so agents can path in once the barrier drops
	Barrier->SetCanEverAffectNavigation(false);

	EntryTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("EntryTrigger"));
	EntryTrigger->SetupAttachment(Root);
	EntryTrigger->SetBoxExtent(FVector(90.0f, 430.0f, 250.0f));
	EntryTrigger->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	EntryTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	EntryTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	EntryTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	EntryTrigger->SetGenerateOverlapEvents(true);
	EntryTrigger->SetCanEverAffectNavigation(false);

	ApproachVolume = CreateDefaultSubobject<USphereComponent>(TEXT("ApproachVolume"));
	ApproachVolume->SetupAttachment(Root);
	ApproachVolume->InitSphereRadius(1700.0f);
	ApproachVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ApproachVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	ApproachVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	ApproachVolume->SetGenerateOverlapEvents(true);
	ApproachVolume->SetCanEverAffectNavigation(false);

	CinematicCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("CinematicCamera"));
	CinematicCamera->SetupAttachment(Root);
	CinematicCamera->SetFieldOfView(70.0f);
	CinematicCamera->bAutoActivate = false;
}

void ANexusGateway::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	const FVector Center(0.0f, 0.0f, RingCenterHeight);
	FrameMesh->SetRelativeLocation(Center);
	InnerRingMesh->SetRelativeLocation(Center);
	PortalMesh->SetRelativeLocation(Center);
	PortalLight->SetRelativeLocation(Center + FVector(250.0f, 0.0f, 0.0f));
	Barrier->SetRelativeLocation(FVector(0.0f, 0.0f, ThresholdHeight + 600.0f));
	EntryTrigger->SetRelativeLocation(FVector(-40.0f, 0.0f, ThresholdHeight + 250.0f));
	BeaconMesh->SetRelativeLocation(FVector(0.0f, 0.0f, RingCenterHeight * 2.0f - 60.0f));
	CinematicCamera->SetRelativeLocation(CinematicStart);
	CinematicCamera->SetRelativeRotation((Center - CinematicStart).Rotation());

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		// Meshes carry their own slot materials (style guide); energy slots get runtime instances in BeginPlay
		NexusVisuals::ApplyMesh(BaseMesh, Data->GatewayBaseMesh);
		NexusVisuals::ApplyMesh(FrameMesh, Data->GatewayFrameMesh);
		NexusVisuals::ApplyMesh(InnerRingMesh, Data->GatewayInnerRingMesh);
		NexusVisuals::ApplyMesh(PortalMesh, Data->GatewayPortalMesh);
		NexusVisuals::ApplyMesh(BeaconMesh, Data->GatewayBeaconMesh);
		NexusVisuals::ApplyMesh(StairsMesh, Data->GatewayStairsMesh);
	}
}

void ANexusGateway::BeginPlay()
{
	Super::BeginPlay();

	EntryTrigger->OnComponentBeginOverlap.AddDynamic(this, &ANexusGateway::HandleEntryOverlap);
	ApproachVolume->OnComponentBeginOverlap.AddDynamic(this, &ANexusGateway::HandleApproachOverlap);

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		if (Data->PortalMaterial && PortalMesh->GetStaticMesh())
		{
			PortalMaterial = PortalMesh->CreateDynamicMaterialInstance(0, Data->PortalMaterial);
		}
		PortalAudio = NexusVisuals::PlayLoopAttached(Data->PortalLoop, PortalMesh, 0.15f);
	}
	BeaconMaterial = NexusVisuals::MakeEnergyMaterial(BeaconMesh);
	InnerRingMaterial = NexusVisuals::MakeEnergyMaterial(InnerRingMesh);

	ApplyPower(0.0f, 1.0f);

	if (bDecorativeOpen)
	{
		State = ENexusGatewayState::Open;
		InnerRingSpeed = 40.0f;
		Barrier->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		EntryTrigger->SetGenerateOverlapEvents(false);
		ApproachVolume->SetGenerateOverlapEvents(false);
		ApplyPower(1.0f, 1.0f);
		return;
	}

	if (UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this))
	{
		Objectives->OnAllNodesActivated.AddDynamic(this, &ANexusGateway::HandleAllNodesActivated);
		if (Objectives->AreAllNodesActive())
		{
			Unlock();
		}
	}
}

void ANexusGateway::HandleAllNodesActivated()
{
	Unlock();
}

void ANexusGateway::Unlock()
{
	if (State != ENexusGatewayState::Locked)
	{
		return;
	}
	State = ENexusGatewayState::Unlocking;
	StateElapsed = 0.0f;
	UE_LOG(LogNexus, Log, TEXT("Gateway: unlocking"));

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::PlayAt(this, Data->GatewayUnlock, GetActorLocation() + FVector(0, 0, RingCenterHeight), 1.0f);
		// The unlock is the payoff of the mission: also play it 2D so it is heard from anywhere in the district
		NexusVisuals::Play2D(this, Data->GatewayUnlock, 0.5f);
	}
	// A long, soft rumble with the unlock sound (gamepad only; nothing happens without a force-feedback device or with
	// Vibration off in Settings)
	UNexusGameInstance::PlayRumble(UGameplayStatics::GetPlayerController(this, 0), 0.35f, 0.9f, true, false, true, false);
}

FVector ANexusGateway::GetPortalCenter() const
{
	return PortalMesh ? PortalMesh->Bounds.Origin : GetActorLocation();
}

FVector ANexusGateway::GetEntryLocation() const
{
	return GetActorTransform().TransformPosition(FVector(-40.0f, 0.0f, ThresholdHeight + 100.0f));
}

void ANexusGateway::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	StateElapsed += DeltaSeconds;

	InnerRingMesh->AddLocalRotation(FRotator(0.0f, 0.0f, InnerRingSpeed * DeltaSeconds));

	switch (State)
	{
	case ENexusGatewayState::Locked:
		ApplyPower(0.0f, 0.85f + 0.15f * FMath::Sin(StateElapsed * 1.5f));
		break;
	case ENexusGatewayState::Unlocking:
		TickUnlock(DeltaSeconds);
		break;
	case ENexusGatewayState::Open:
		ApplyPower(1.0f, 0.92f + 0.08f * FMath::Sin(StateElapsed * 2.2f));
		break;
	case ENexusGatewayState::Ending:
		TickEnding(DeltaSeconds);
		break;
	}

	// The swirl's phase integrates its speed. A phase of Time x Speed (portal v2) jumped while the speed ramped up
	// during the unlock, by an amount that grew with the time already spent in the level.
	PortalPhase += PortalSpeed * DeltaSeconds;
	if (PortalMaterial)
	{
		PortalMaterial->SetScalarParameterValue(TEXT("Phase"), PortalPhase);
	}
}

void ANexusGateway::TickUnlock(float DeltaSeconds)
{
	const float Alpha = FMath::Clamp(StateElapsed / FMath::Max(UnlockDuration, 0.1f), 0.0f, 1.0f);
	InnerRingSpeed = FMath::Lerp(6.0f, 90.0f, Alpha);
	const float Flicker = Alpha < 0.7f ? 0.5f + 0.5f * FMath::Abs(FMath::Sin(StateElapsed * 23.0f)) : 1.0f;
	ApplyPower(Alpha, Flicker);

	if (Alpha >= 1.0f)
	{
		State = ENexusGatewayState::Open;
		StateElapsed = 0.0f;
		Barrier->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		InnerRingSpeed = 40.0f;
		UE_LOG(LogNexus, Log, TEXT("Gateway: OPEN"));

		// A player already standing in the trigger should not have to step out and back in
		TArray<AActor*> Overlapping;
		EntryTrigger->GetOverlappingActors(Overlapping, ACharacter::StaticClass());
		for (AActor* Actor : Overlapping)
		{
			if (ACharacter* Character = Cast<ACharacter>(Actor); Character && Character->IsPlayerControlled())
			{
				BeginEnding(Character);
				break;
			}
		}
	}
}

void ANexusGateway::ApplyPower(float Alpha, float Boost)
{
	const FLinearColor Color = FLinearColor::LerpUsingHSV(LockedColor, OpenColor, Alpha);
	PortalSpeed = FMath::Lerp(0.05f, 0.6f, Alpha);   // swirl speed; Tick integrates it into the portal's Phase
	if (PortalMaterial)
	{
		PortalMaterial->SetVectorParameterValue(TEXT("Color"), Color);
		PortalMaterial->SetScalarParameterValue(TEXT("Intensity"), FMath::Lerp(0.2f, 3.2f, Alpha) * Boost);
	}
	NexusVisuals::SetEnergy(BeaconMaterial, Color, FMath::Lerp(1.5f, 25.0f, Alpha) * Boost);
	NexusVisuals::SetEnergy(InnerRingMaterial, Color, FMath::Lerp(1.0f, 12.0f, Alpha) * Boost);
	PortalLight->SetLightColor(Color);
	PortalLight->SetIntensity(FMath::Lerp(20.0f, 450.0f, Alpha) * Boost);   // the white threshold platform reflects strongly
	if (PortalAudio)
	{
		PortalAudio->SetVolumeMultiplier(FMath::Lerp(0.15f, 0.9f, Alpha));
	}
}

void ANexusGateway::HandleApproachOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn || !Pawn->IsPlayerControlled() || State != ENexusGatewayState::Locked)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastLockedMessageTime < 10.0f)
	{
		return;
	}
	LastLockedMessageTime = Now;

	if (ANexusPlayerController* PC = Cast<ANexusPlayerController>(Pawn->GetController()))
	{
		const UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this);
		const int32 Active = Objectives ? Objectives->GetActivatedCount() : 0;
		const int32 Total = Objectives ? Objectives->GetTotalCount() : 3;
		PC->ShowBanner(LOCTEXT("Sealed", "GATEWAY SEALED"),
			FText::Format(LOCTEXT("SealedSub", "Insufficient power: {0} / {1} stations online"), Active, Total), 4.0f);
	}
}

void ANexusGateway::HandleEntryOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (State != ENexusGatewayState::Open)
	{
		return;
	}
	ACharacter* Character = Cast<ACharacter>(OtherActor);
	if (Character && Character->IsPlayerControlled())
	{
		BeginEnding(Character);
	}
}

void ANexusGateway::BeginEnding(ACharacter* PlayerCharacter)
{
	if (State == ENexusGatewayState::Ending || !PlayerCharacter)
	{
		return; // ending triggers exactly once
	}
	State = ENexusGatewayState::Ending;
	StateElapsed = 0.0f;
	EndingCharacter = PlayerCharacter;
	UE_LOG(LogNexus, Log, TEXT("Gateway: player entered portal; ending sequence started"));

	if (ANexusGameMode* GM = GetWorld()->GetAuthGameMode<ANexusGameMode>())
	{
		GM->CompleteMission();
	}

	if (ANexusPlayerController* PC = Cast<ANexusPlayerController>(PlayerCharacter->GetController()))
	{
		PC->BeginCinematic();
		CinematicCamera->SetRelativeLocation(CinematicStart);
		CinematicCamera->Activate();
		PC->SetViewTargetWithBlend(this, 1.2f, VTBlend_EaseInOut, 2.0f);
	}
}

void ANexusGateway::TickEnding(float DeltaSeconds)
{
	const float Alpha = FMath::Clamp(StateElapsed / FMath::Max(EndingDuration, 1.0f), 0.0f, 1.0f);
	const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 2.0f);
	const FVector Center(0.0f, 0.0f, RingCenterHeight);

	const FVector CamLocation = FMath::Lerp(CinematicStart, CinematicEnd, Eased);
	CinematicCamera->SetRelativeLocation(CamLocation);
	CinematicCamera->SetRelativeRotation((Center - CamLocation).Rotation());

	InnerRingSpeed = FMath::Lerp(40.0f, 220.0f, Alpha);
	ApplyPower(1.0f, 1.0f + Alpha * 1.2f);

	ACharacter* Character = EndingCharacter.Get();
	if (Character && !bPlayerVanished)
	{
		const FVector Target = GetActorTransform().TransformPosition(FVector(-150.0f, 0.0f, ThresholdHeight));
		const FVector Dir = (Target - Character->GetActorLocation()).GetSafeNormal2D();
		Character->AddMovementInput(Dir, 0.6f, /*bForce*/ true);

		if (StateElapsed > 3.2f)
		{
			bPlayerVanished = true;
			Character->SetActorHiddenInGame(true);
			Character->SetActorEnableCollision(false);
			PortalLight->SetIntensity(2500.0f);
			if (const UNexusGameData* Data = UNexusGameData::Get())
			{
				NexusVisuals::Play2D(this, Data->EndingSting, 0.9f);
			}
		}
	}

	ANexusPlayerController* PC = Cast<ANexusPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
	if (!bFadeStarted && StateElapsed >= EndingDuration - 1.8f)
	{
		bFadeStarted = true;
		if (PC && PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(0.0f, 1.0f, 1.6f, FLinearColor(0.85f, 0.95f, 1.0f), false, true);
		}
	}

	if (!bEndScreenShown && StateElapsed >= EndingDuration)
	{
		bEndScreenShown = true;
		if (PC)
		{
			const ANexusGameMode* GM = GetWorld()->GetAuthGameMode<ANexusGameMode>();
			PC->ShowEndScreen(GM ? GM->GetStats() : FNexusMissionStats());
		}
	}
}

#undef LOCTEXT_NAMESPACE
