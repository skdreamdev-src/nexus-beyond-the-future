// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "NexusEnemyCharacter.h"
#include "NexusSecurityDrone.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class USpotLightComponent;
class UAudioComponent;
class UMaterialInstanceDynamic;

/**
 *  Ring-rotor security drone (ADR-007): its capsule walks the ground NavMesh while the body hovers
 *  above with a bob, so pathfinding and recovery stay reliable.
 *
 *  Attack: a telegraphed laser. The sensor brightens and an aim line tracks the player for
 *  ChargeTime - LockTime, then locks for LockTime (beam turns bright) and fires along the locked line.
 *  Moving sideways, dodging or breaking line of sight during the lock avoids the shot.
 */
UCLASS()
class ANexusSecurityDrone : public ANexusEnemyCharacter
{
	GENERATED_BODY()

public:

	ANexusSecurityDrone();

	virtual void StartAttack(AActor* Target) override;
	virtual void CancelAttack() override;
	virtual void HandleDeath() override;
	virtual void GetActorEyesViewPoint(FVector& OutLocation, FRotator& OutRotation) const override;

	/** Shots fired so far and whether the last one struck the player (read by the gameplay QA, ADR-023) */
	int32 GetShotsFired() const { return ShotsFired; }
	bool LastShotHitPlayer() const { return bLastShotHitPlayer; }

	UPROPERTY(EditAnywhere, Category="Laser", meta=(Units="s"))
	float ChargeTime = 1.1f;

	UPROPERTY(EditAnywhere, Category="Laser", meta=(Units="s"))
	float LockTime = 0.4f;

	UPROPERTY(EditAnywhere, Category="Laser")
	float LaserDamage = 1.0f;

	/** Recoil (cosmetic): the body tips nose-up by this many degrees when it fires, then settles through the body lean */
	UPROPERTY(EditAnywhere, Category="Laser", meta=(ClampMin="0.0", ClampMax="20.0"))
	float RecoilPitch = 6.0f;

	/** Recoil (cosmetic): the body kicks back by this distance when it fires */
	UPROPERTY(EditAnywhere, Category="Laser", meta=(Units="cm", ClampMin="0.0", ClampMax="40.0"))
	float RecoilDistance = 10.0f;

	/** How fast the body returns from the recoil kick; higher = snappier */
	UPROPERTY(EditAnywhere, Category="Laser", meta=(ClampMin="0.1"))
	float RecoilRecoverSpeed = 6.0f;

	/** Muzzle flash (cosmetic): a red-orange light pop at the lens when it fires, so the shot lights nearby floor and walls */
	UPROPERTY(EditAnywhere, Category="Laser", meta=(Units="cd", ClampMin="0.0"))
	float MuzzleFlashIntensity = 300.0f;

	/** How long the muzzle flash takes to fade out */
	UPROPERTY(EditAnywhere, Category="Laser", meta=(Units="s", ClampMin="0.02", ClampMax="0.5"))
	float MuzzleFlashDuration = 0.1f;

	UPROPERTY(EditAnywhere, Category="Laser", meta=(Units="cm", ClampMin="50.0"))
	float MuzzleFlashRadius = 700.0f;

	UPROPERTY(EditAnywhere, Category="Hover", meta=(Units="cm"))
	float HoverHeight = 75.0f;

	UPROPERTY(EditAnywhere, Category="Hover", meta=(Units="cm"))
	float BobAmplitude = 12.0f;

	/** Body lean (cosmetic): speed in cm/s that leans the body by one degree into its movement; higher = subtler */
	UPROPERTY(EditAnywhere, Category="Hover", meta=(ClampMin="1.0"))
	float BodyLeanSpeedPerDegree = 30.0f;

	/** Largest body lean forward/back (pitch) and sideways (roll), in degrees */
	UPROPERTY(EditAnywhere, Category="Hover", meta=(ClampMin="0.0", ClampMax="45.0"))
	float BodyLeanMaxPitch = 14.0f;

	UPROPERTY(EditAnywhere, Category="Hover", meta=(ClampMin="0.0", ClampMax="45.0"))
	float BodyLeanMaxRoll = 10.0f;

	/** How fast the body follows the lean; higher = snappier, lower = smoother */
	UPROPERTY(EditAnywhere, Category="Hover", meta=(ClampMin="0.1"))
	float BodyLeanInterpSpeed = 4.0f;

	/** Rotor tilt (cosmetic): acceleration in cm/s² that tilts the rotors by one degree; higher = subtler */
	UPROPERTY(EditAnywhere, Category="Hover", meta=(ClampMin="1.0"))
	float RotorTiltAccelPerDegree = 40.0f;

	/** Largest rotor tilt forward/back (pitch) and sideways (roll), in degrees */
	UPROPERTY(EditAnywhere, Category="Hover", meta=(ClampMin="0.0", ClampMax="45.0"))
	float RotorTiltMaxPitch = 16.0f;

	UPROPERTY(EditAnywhere, Category="Hover", meta=(ClampMin="0.0", ClampMax="45.0"))
	float RotorTiltMaxRoll = 12.0f;

	/** How fast the rotors follow the acceleration tilt; higher = snappier, lower = smoother */
	UPROPERTY(EditAnywhere, Category="Hover", meta=(ClampMin="0.1"))
	float RotorTiltInterpSpeed = 5.0f;

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void ApplyStateColor(const FLinearColor& Color, float Intensity) override;

	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<USceneComponent> HoverRoot;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> BodyMesh;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> EyeMesh;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> RotorLeft;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> RotorRight;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> BeamMesh;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UPointLightComponent> EyeLight;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<USpotLightComponent> ScanLight;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UPointLightComponent> MuzzleLight;

private:

	void UpdateBeam(const FVector& Start, const FVector& End, float Thickness, float Intensity);
	void FireLaser();

	float BobPhase = 0.0f;
	float DeathFallElapsed = -1.0f;

	// Cosmetic rotor tilt: the rotors swing into acceleration on top of the body lean
	float RotorSpinAngle = 0.0f;
	FVector LastLocalVelocity = FVector::ZeroVector;
	FRotator RotorTilt = FRotator::ZeroRotator;
	// Largest tilt shown this play session (logged at EndPlay, to tune the factors above with a measured number)
	float PeakRotorPitch = 0.0f;
	float PeakRotorRoll = 0.0f;
	float PeakBodyPitch = 0.0f;
	float PeakBodyRoll = 0.0f;
	// Death: the rotors spin down from their last speed (deg/s) instead of stopping at once
	float LastRotorSpeed = 900.0f;
	float RotorDeathSpeed = 0.0f;
	float RotorDeathDecel = 0.0f;

	// Laser state
	bool bCharging = false;
	float ChargeElapsed = 0.0f;
	float BeamFadeRemaining = 0.0f;
	float RecoilOffset = 0.0f;  // cm behind the hover point, decays to 0 after each shot
	float MuzzleFlashRemaining = 0.0f;  // s left of the muzzle flash fade
	int32 MuzzleFlashes = 0;            // flashes shown this play session (logged at EndPlay)
	FVector LockedAimPoint = FVector::ZeroVector;
	int32 ShotsFired = 0;
	bool bLastShotHitPlayer = false;
	TWeakObjectPtr<AActor> LaserTarget;

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> EyeMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BeamMaterial;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> HoverAudio;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> ChargeAudio;
};
