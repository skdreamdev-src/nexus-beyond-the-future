// NEXUS: Beyond the Future

#include "NexusSecurityDrone.h"
#include "NexusGameData.h"
#include "NexusVisuals.h"
#include "CombatDamageable.h"
#include "Nexus.h"
#include "World/NexusScorchMark.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraFunctionLibrary.h"

ANexusSecurityDrone::ANexusSecurityDrone()
{
	GetCapsuleComponent()->InitCapsuleSize(42.0f, 90.0f);
	GetMesh()->SetVisibility(false);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	HoverRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HoverRoot"));
	HoverRoot->SetupAttachment(GetCapsuleComponent());
	HoverRoot->SetRelativeLocation(FVector(0.0f, 0.0f, HoverHeight));

	auto MakePart = [this](const TCHAR* Name, USceneComponent* Parent, const FVector& Location)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetRelativeLocation(Location);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		return Part;
	};

	BodyMesh   = MakePart(TEXT("BodyMesh"), HoverRoot, FVector::ZeroVector);
	// Layout from spec EN-01: lens in the front sensor housing, ring rotors on arms at +/-110 (span 220)
	EyeMesh    = MakePart(TEXT("EyeMesh"), HoverRoot, FVector(31.0f, 0.0f, -2.0f));
	RotorLeft  = MakePart(TEXT("RotorLeft"), HoverRoot, FVector(0.0f, -110.0f, 4.0f));
	RotorRight = MakePart(TEXT("RotorRight"), HoverRoot, FVector(0.0f, 110.0f, 4.0f));
	BeamMesh   = MakePart(TEXT("BeamMesh"), RootComponent, FVector::ZeroVector);
	BeamMesh->SetUsingAbsoluteLocation(true);
	BeamMesh->SetUsingAbsoluteRotation(true);
	BeamMesh->SetUsingAbsoluteScale(true);
	BeamMesh->SetHiddenInGame(true);
	BeamMesh->SetCastShadow(false);

	EyeLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("EyeLight"));
	EyeLight->SetupAttachment(EyeMesh);
	EyeLight->SetRelativeLocation(FVector(20.0f, 0.0f, 0.0f));
	EyeLight->SetCastShadows(false);
	EyeLight->SetAttenuationRadius(380.0f);
	EyeLight->SetIntensityUnits(ELightUnits::Candelas);

	ScanLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("ScanLight"));
	ScanLight->SetupAttachment(EyeMesh);
	ScanLight->SetRelativeRotation(FRotator(-28.0f, 0.0f, 0.0f));
	ScanLight->SetCastShadows(false);
	ScanLight->SetAttenuationRadius(1500.0f);
	ScanLight->SetInnerConeAngle(10.0f);
	ScanLight->SetOuterConeAngle(22.0f);
	ScanLight->SetIntensityUnits(ELightUnits::Candelas);

	// Muzzle flash: off until the laser fires, then a short red-orange pop that lights the surroundings
	MuzzleLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleLight"));
	MuzzleLight->SetupAttachment(EyeMesh);
	MuzzleLight->SetRelativeLocation(FVector(30.0f, 0.0f, 0.0f));
	MuzzleLight->SetCastShadows(false);
	MuzzleLight->SetIntensityUnits(ELightUnits::Candelas);
	MuzzleLight->SetIntensity(0.0f);
	MuzzleLight->SetLightColor(FLinearColor(1.0f, 0.32f, 0.08f));
	MuzzleLight->SetVisibility(false);

	UnitName = TEXT("Security Drone");
	MaxHP = 3.0f;
	AttackRange = 1300.0f;
	AttackCooldown = 2.2f;
	PatrolSpeed = 260.0f;
	ChaseSpeed = 430.0f;
	SightRadius = 2000.0f;
	LoseSightRadius = 2500.0f;
	SightHalfAngle = 50.0f;
	LeashRadius = 4500.0f;
	AlertDuration = 1.0f;
	LifeBar->SetRelativeLocation(FVector(0.0f, 0.0f, 160.0f));
}

void ANexusSecurityDrone::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	HoverRoot->SetRelativeLocation(FVector(0.0f, 0.0f, HoverHeight));
	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::ApplyMesh(BodyMesh, Data->DroneBodyMesh);
		NexusVisuals::ApplyMesh(EyeMesh, Data->DroneEyeMesh);
		NexusVisuals::ApplyMesh(RotorLeft, Data->DroneRotorMesh);
		NexusVisuals::ApplyMesh(RotorRight, Data->DroneRotorMesh);
		NexusVisuals::ApplyMesh(BeamMesh, Data->BeamMesh);
	}
}

void ANexusSecurityDrone::BeginPlay()
{
	Super::BeginPlay();

	EyeMaterial = NexusVisuals::MakeEnergyMaterial(EyeMesh);
	BeamMaterial = NexusVisuals::MakeEnergyMaterial(BeamMesh);
	BobPhase = FMath::FRandRange(0.0f, 6.28f);

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		HoverAudio = NexusVisuals::PlayLoopAttached(Data->DroneHover, HoverRoot, 0.35f);
		if (!AlertSound)
		{
			AlertSound = Data->DroneAlert;
		}
	}
	OnAIStateChanged(ENexusAIState::Patrol);
}

void ANexusSecurityDrone::GetActorEyesViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	OutLocation = EyeMesh ? EyeMesh->GetComponentLocation() : GetActorLocation();
	OutRotation = GetController() ? GetController()->GetControlRotation() : GetActorRotation();
	OutRotation.Pitch = 0.0f; // sight cone is horizontal; the body hovers above head height
}

void ANexusSecurityDrone::ApplyStateColor(const FLinearColor& Color, float Intensity)
{
	NexusVisuals::SetEnergy(EyeMaterial, Color, Intensity * 0.3f);
	EyeLight->SetLightColor(Color);
	EyeLight->SetIntensity(Intensity * 0.6f);
	ScanLight->SetLightColor(Color);
	ScanLight->SetIntensity(Intensity * 2.0f);
	ScanLight->SetVisibility(Intensity > 0.0f);
}

void ANexusSecurityDrone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bIsDead)
	{
		// Drop to the ground over half a second, then rest
		if (DeathFallElapsed >= 0.0f && DeathFallElapsed < 0.6f)
		{
			DeathFallElapsed += DeltaSeconds;
			const float Alpha = FMath::Clamp(DeathFallElapsed / 0.6f, 0.0f, 1.0f);
			HoverRoot->SetRelativeLocation(FVector(0.0f, 0.0f, FMath::Lerp(HoverHeight, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 25.0f, Alpha * Alpha)));
			HoverRoot->SetRelativeRotation(FRotator(-25.0f * Alpha, 0.0f, 35.0f * Alpha));
		}
		// The rotors wind down to a stop over the drop instead of freezing at once
		if (RotorDeathSpeed > 0.0f)
		{
			RotorDeathSpeed = FMath::Max(0.0f, RotorDeathSpeed - RotorDeathDecel * DeltaSeconds);
			RotorSpinAngle = FMath::Fmod(RotorSpinAngle + RotorDeathSpeed * DeltaSeconds, 360.0f);
			const FQuat TiltQuat = RotorTilt.Quaternion();
			RotorLeft->SetRelativeRotation(TiltQuat * FQuat(FVector::UpVector, FMath::DegreesToRadians(RotorSpinAngle)));
			RotorRight->SetRelativeRotation(TiltQuat * FQuat(FVector::UpVector, FMath::DegreesToRadians(-RotorSpinAngle)));
		}
		return;
	}

	// Hover bob and lean into movement
	BobPhase += DeltaSeconds * 2.2f;
	const FVector Velocity = GetVelocity();
	const FVector LocalVel = GetActorTransform().InverseTransformVectorNoScale(Velocity);
	const float SpeedPerDegree = FMath::Max(BodyLeanSpeedPerDegree, 1.0f);
	const float Pitch = FMath::Clamp(-LocalVel.X / SpeedPerDegree, -BodyLeanMaxPitch, BodyLeanMaxPitch);
	const float Roll = FMath::Clamp(LocalVel.Y / SpeedPerDegree, -BodyLeanMaxRoll, BodyLeanMaxRoll);
	RecoilOffset = FMath::FInterpTo(RecoilOffset, 0.0f, DeltaSeconds, RecoilRecoverSpeed);
	HoverRoot->SetRelativeLocation(FVector(-RecoilOffset, 0.0f, HoverHeight + FMath::Sin(BobPhase) * BobAmplitude));
	const FRotator BodyLean = FMath::RInterpTo(HoverRoot->GetRelativeRotation(), FRotator(Pitch, 0.0f, Roll), DeltaSeconds, BodyLeanInterpSpeed);
	HoverRoot->SetRelativeRotation(BodyLean);
	PeakBodyPitch = FMath::Max(PeakBodyPitch, FMath::Abs(BodyLean.Pitch));
	PeakBodyRoll = FMath::Max(PeakBodyRoll, FMath::Abs(BodyLean.Roll));

	// Rotors spin about their own axis and tilt into acceleration (cosmetic, on top of the body lean):
	// they swing forward when the drone sets off and back when it brakes, then settle level again.
	const float RotorSpeed = 900.0f + Velocity.Size() * 2.0f;
	LastRotorSpeed = RotorSpeed;
	RotorSpinAngle = FMath::Fmod(RotorSpinAngle + RotorSpeed * DeltaSeconds, 360.0f);
	if (DeltaSeconds > KINDA_SMALL_NUMBER)
	{
		const FVector LocalAccel = (LocalVel - LastLocalVelocity) / DeltaSeconds;
		const float AccelPerDegree = FMath::Max(RotorTiltAccelPerDegree, 1.0f);
		const FRotator TargetTilt(FMath::Clamp(-LocalAccel.X / AccelPerDegree, -RotorTiltMaxPitch, RotorTiltMaxPitch), 0.0f,
		                          FMath::Clamp(LocalAccel.Y / AccelPerDegree, -RotorTiltMaxRoll, RotorTiltMaxRoll));
		RotorTilt = FMath::RInterpTo(RotorTilt, TargetTilt, DeltaSeconds, RotorTiltInterpSpeed);
		PeakRotorPitch = FMath::Max(PeakRotorPitch, FMath::Abs(RotorTilt.Pitch));
		PeakRotorRoll = FMath::Max(PeakRotorRoll, FMath::Abs(RotorTilt.Roll));
	}
	LastLocalVelocity = LocalVel;
	const FQuat TiltQuat = RotorTilt.Quaternion();
	RotorLeft->SetRelativeRotation(TiltQuat * FQuat(FVector::UpVector, FMath::DegreesToRadians(RotorSpinAngle)));
	RotorRight->SetRelativeRotation(TiltQuat * FQuat(FVector::UpVector, FMath::DegreesToRadians(-RotorSpinAngle)));

	// Laser charge / lock / fire
	if (bCharging)
	{
		AActor* Target = LaserTarget.Get();
		ChargeElapsed += DeltaSeconds;
		const FVector Start = EyeMesh->GetComponentLocation();
		const bool bLocked = ChargeElapsed >= (ChargeTime - LockTime);

		if (Target && !bLocked)
		{
			LockedAimPoint = Target->GetActorLocation() + FVector(0, 0, 30.0f);
			const FVector Dir = (LockedAimPoint - Start).GetSafeNormal2D();
			if (!Dir.IsNearlyZero())
			{
				SetActorRotation(FMath::RInterpTo(GetActorRotation(), Dir.Rotation(), DeltaSeconds, 8.0f));
			}
		}

		const float ChargeAlpha = FMath::Clamp(ChargeElapsed / ChargeTime, 0.0f, 1.0f);
		const FVector AimEnd = Start + (LockedAimPoint - Start).GetSafeNormal() * FMath::Min(FVector::Dist(Start, LockedAimPoint) + 200.0f, AttackRange + 400.0f);
		UpdateBeam(Start, AimEnd, bLocked ? 2.5f : 1.0f, bLocked ? 18.0f : 3.0f + ChargeAlpha * 4.0f);
		NexusVisuals::SetEnergy(EyeMaterial, FLinearColor(1.0f, 0.1f, 0.02f), 10.0f + 40.0f * ChargeAlpha);

		if (ChargeElapsed >= ChargeTime)
		{
			FireLaser();
		}
	}
	else if (BeamFadeRemaining > 0.0f)
	{
		BeamFadeRemaining -= DeltaSeconds;
		NexusVisuals::SetEnergy(BeamMaterial, FLinearColor(1.0f, 0.2f, 0.1f), 60.0f * FMath::Max(BeamFadeRemaining / 0.18f, 0.0f));
		if (BeamFadeRemaining <= 0.0f)
		{
			BeamMesh->SetHiddenInGame(true);
		}
	}

	// Muzzle flash fade: a fast quadratic falloff, so it reads as a pop rather than a lamp switching off
	if (MuzzleFlashRemaining > 0.0f)
	{
		MuzzleFlashRemaining = FMath::Max(MuzzleFlashRemaining - DeltaSeconds, 0.0f);
		const float FlashAlpha = MuzzleFlashRemaining / FMath::Max(MuzzleFlashDuration, 0.02f);
		MuzzleLight->SetIntensity(MuzzleFlashIntensity * FlashAlpha * FlashAlpha);
		if (MuzzleFlashRemaining <= 0.0f)
		{
			MuzzleLight->SetVisibility(false);
		}
	}
}

void ANexusSecurityDrone::StartAttack(AActor* Target)
{
	if (!IsAttackReady() || !Target)
	{
		return;
	}
	bIsAttacking = true;
	bCharging = true;
	ChargeElapsed = 0.0f;
	LaserTarget = Target;
	LockedAimPoint = Target->GetActorLocation();
	BeamMesh->SetHiddenInGame(false);

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		if (Data->LaserCharge)
		{
			ChargeAudio = NexusVisuals::PlayLoopAttached(Data->LaserCharge, EyeMesh, 0.8f);
		}
	}
	UE_LOG(LogNexusAI, Verbose, TEXT("%s charging laser"), *GetName());
}

void ANexusSecurityDrone::FireLaser()
{
	bCharging = false;
	const FVector Start = EyeMesh->GetComponentLocation();
	const FVector Dir = (LockedAimPoint - Start).GetSafeNormal();
	const FVector End = Start + Dir * (AttackRange + 400.0f);

	if (ChargeAudio)
	{
		NexusVisuals::StopSound(ChargeAudio);
		ChargeAudio = nullptr;
	}

	FHitResult Hit;
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NexusDroneLaser), false, this);

	FVector BeamEnd = End;
	++ShotsFired;
	bLastShotHitPlayer = false;
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, Objects, Params))
	{
		BeamEnd = Hit.ImpactPoint;
		AActor* HitActor = Hit.GetActor();
		if (HitActor && HitActor->ActorHasTag(TEXT("Player")))
		{
			bLastShotHitPlayer = true;
			if (ICombatDamageable* Damageable = Cast<ICombatDamageable>(HitActor))
			{
				Damageable->ApplyDamage(LaserDamage, this, Hit.ImpactPoint, Dir * 220.0f + FVector(0, 0, 120.0f));
				UE_LOG(LogNexusAI, Log, TEXT("%s laser hit %s"), *GetName(), *HitActor->GetName());
			}
		}
		else
		{
			// Missed shot: a scorch mark that fades away, on static level geometry only (a mark on a moving unit or a
			// physics prop would hang in the air once it moved). Half a centimetre off the surface, so the flat disc does
			// not flicker against it; MakeFromZX also copes with a shot straight into the surface (review, ADR-033)
			const UPrimitiveComponent* HitComponent = Hit.GetComponent();
			const UNexusGameData* Data = UNexusGameData::Get();
			if (Data && Data->ScorchMesh && HitComponent && HitComponent->Mobility == EComponentMobility::Static)
			{
				const FRotator ScorchRotation = FRotationMatrix::MakeFromZX(Hit.ImpactNormal, Dir).Rotator();
				FActorSpawnParameters SpawnParams;
				SpawnParams.Owner = this;
				SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				GetWorld()->SpawnActor<ANexusScorchMark>(ANexusScorchMark::StaticClass(), Hit.ImpactPoint + Hit.ImpactNormal * 0.5f, ScorchRotation, SpawnParams);
			}
		}
		if (const UNexusGameData* Data = UNexusGameData::Get(); Data && Data->ImpactEffect)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Data->ImpactEffect, Hit.ImpactPoint);
		}
	}

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::PlayAt(this, Data->LaserFire, Start);
	}

	UpdateBeam(Start, BeamEnd, 5.0f, 60.0f);
	BeamFadeRemaining = 0.18f;

	// Muzzle flash (cosmetic): Tick fades it out over MuzzleFlashDuration
	if (MuzzleFlashIntensity > 0.0f)
	{
		MuzzleLight->SetAttenuationRadius(MuzzleFlashRadius);
		MuzzleLight->SetIntensity(MuzzleFlashIntensity);
		MuzzleLight->SetVisibility(true);
		MuzzleFlashRemaining = MuzzleFlashDuration;
		++MuzzleFlashes;
	}

	// Recoil (cosmetic, after the shot is traced): the body tips nose-up and kicks back, then Tick settles it
	// through the body lean interp, so the shot reads even when the beam is off screen
	HoverRoot->SetRelativeRotation(HoverRoot->GetRelativeRotation() + FRotator(RecoilPitch, 0.0f, 0.0f));
	RecoilOffset = RecoilDistance;
	bIsAttacking = false;
	NextAttackTime = GetWorld()->GetTimeSeconds() + GetAttackCooldown();
}

void ANexusSecurityDrone::UpdateBeam(const FVector& Start, const FVector& End, float Thickness, float Intensity)
{
	const FVector Delta = End - Start;
	const float Length = Delta.Size();
	if (Length < 1.0f)
	{
		return;
	}
	// Beam mesh is a 100 cm tall cylinder along +Z with its pivot at the base, ~100 cm wide
	const FRotator Rotation = FRotationMatrix::MakeFromZ(Delta / Length).Rotator();
	BeamMesh->SetWorldLocationAndRotation(Start, Rotation);
	BeamMesh->SetWorldScale3D(FVector(Thickness / 100.0f, Thickness / 100.0f, Length / 100.0f));
	NexusVisuals::SetEnergy(BeamMaterial, FLinearColor(1.0f, 0.12f, 0.06f), Intensity);
}

void ANexusSecurityDrone::CancelAttack()
{
	bCharging = false;
	BeamFadeRemaining = 0.0f;
	if (BeamMesh)
	{
		BeamMesh->SetHiddenInGame(true);
	}
	if (ChargeAudio)
	{
		NexusVisuals::StopSound(ChargeAudio);
		ChargeAudio = nullptr;
	}
	Super::CancelAttack();
}

void ANexusSecurityDrone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// A measured number for tuning the cosmetic rotor tilt (backlog: rotor tilt check)
	UE_LOG(LogNexusAI, Log, TEXT("%s peak rotor tilt: %.1f deg pitch (max %.1f), %.1f deg roll (max %.1f)"),
	       *GetName(), PeakRotorPitch, RotorTiltMaxPitch, PeakRotorRoll, RotorTiltMaxRoll);
	UE_LOG(LogNexusAI, Log, TEXT("%s peak body lean: %.1f deg pitch (max %.1f), %.1f deg roll (max %.1f)"),
	       *GetName(), PeakBodyPitch, BodyLeanMaxPitch, PeakBodyRoll, BodyLeanMaxRoll);
	UE_LOG(LogNexusAI, Log, TEXT("%s muzzle flashes: %d for %d shots (%.0f cd, %.2f s, %.0f cm)"),
	       *GetName(), MuzzleFlashes, ShotsFired, MuzzleFlashIntensity, MuzzleFlashDuration, MuzzleFlashRadius);
	Super::EndPlay(EndPlayReason);
}

void ANexusSecurityDrone::HandleDeath()
{
	Super::HandleDeath();
	DeathFallElapsed = 0.0f;
	RotorDeathSpeed = LastRotorSpeed;
	RotorDeathDecel = LastRotorSpeed / 0.7f;   // to rest just after the 0.6 s drop lands
	if (HoverAudio)
	{
		HoverAudio->FadeOut(0.4f, 0.0f);
	}
	ScanLight->SetVisibility(false);
	EyeLight->SetVisibility(false);
	MuzzleFlashRemaining = 0.0f;
	MuzzleLight->SetVisibility(false);
	if (const UNexusGameData* Data = UNexusGameData::Get(); Data && Data->ImpactEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Data->ImpactEffect, HoverRoot->GetComponentLocation());
	}
}
