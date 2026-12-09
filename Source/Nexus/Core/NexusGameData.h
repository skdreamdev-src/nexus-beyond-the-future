// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NexusTypes.h"
#include "NexusGameData.generated.h"

class UStaticMesh;
class UMaterialInterface;
class USoundBase;
class USoundAttenuation;
class UAnimSequenceBase;
class UNiagaraSystem;
class UUserWidget;

/**
 *  Single data asset holding every shared asset reference NEXUS code needs
 *  (meshes, materials, sounds, animations). Code never hard-codes asset paths:
 *  it reads this asset, which is located through UNexusDeveloperSettings.
 *  Populated by Scripts/Editor/build_content.py.
 */
UCLASS(BlueprintType)
class UNexusGameData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	/** Returns the project's game data asset (loaded on first use). May return nullptr if not configured. */
	static const UNexusGameData* Get();

	// ---- Shared materials -------------------------------------------------

	/** Emissive energy material. Parameters: "Color" (vector), "Intensity" (scalar) */
	UPROPERTY(EditAnywhere, Category="Materials")
	TObjectPtr<UMaterialInterface> EnergyMaterial;

	/** Dark painted metal */
	UPROPERTY(EditAnywhere, Category="Materials")
	TObjectPtr<UMaterialInterface> DarkMetalMaterial;

	/** Brushed silver/steel */
	UPROPERTY(EditAnywhere, Category="Materials")
	TObjectPtr<UMaterialInterface> SteelMaterial;

	/** Animated portal surface (opaque unlit). Parameters: "Color", "Intensity", "Phase" (integrated swirl phase) */
	UPROPERTY(EditAnywhere, Category="Materials")
	TObjectPtr<UMaterialInterface> PortalMaterial;

	// ---- UI -----------------------------------------------------------------

	/**
	 *  Real in-engine capture of the main menu view without UI (SourceArt/Captures/MenuBackdrop.png). The main menu
	 *  shows it while the pipeline warm-up holds the live scene back (about 11-13 s in packaged builds on the target
	 *  GPU), then cross-fades to the live scene. Optional: without it the menu waits on black as before.
	 */
	UPROPERTY(EditAnywhere, Category="UI")
	TObjectPtr<class UTexture2D> MenuBackdrop;

	// ---- Hero -------------------------------------------------------------

	/** Body mesh for the hero (UE5 mannequin skeleton) */
	UPROPERTY(EditAnywhere, Category="Hero")
	TObjectPtr<class USkeletalMesh> HeroMesh;

	UPROPERTY(EditAnywhere, Category="Hero")
	TObjectPtr<UAnimSequenceBase> DodgeAnimation;

	UPROPERTY(EditAnywhere, Category="Hero")
	TArray<TObjectPtr<UAnimSequenceBase>> HitReactAnimations;

	/** Material overrides for the hero body, by material slot index */
	UPROPERTY(EditAnywhere, Category="Hero")
	TArray<TObjectPtr<UMaterialInterface>> HeroBodyMaterials;

	UPROPERTY(EditAnywhere, Category="Hero")
	TArray<FNexusAttachedPiece> HeroArmor;

	// ---- Enemies ------------------------------------------------------------

	UPROPERTY(EditAnywhere, Category="Enemies")
	TObjectPtr<class USkeletalMesh> RobotMesh;

	UPROPERTY(EditAnywhere, Category="Enemies")
	TArray<TObjectPtr<UMaterialInterface>> RobotBodyMaterials;

	UPROPERTY(EditAnywhere, Category="Enemies")
	TArray<FNexusAttachedPiece> RobotArmor;

	UPROPERTY(EditAnywhere, Category="Enemies")
	TObjectPtr<UStaticMesh> DroneBodyMesh;

	UPROPERTY(EditAnywhere, Category="Enemies")
	TObjectPtr<UStaticMesh> DroneRotorMesh;

	UPROPERTY(EditAnywhere, Category="Enemies")
	TObjectPtr<UStaticMesh> DroneEyeMesh;

	/** Unit cylinder used for laser beams (100 cm tall along Z, pivot at base) */
	UPROPERTY(EditAnywhere, Category="Enemies")
	TObjectPtr<UStaticMesh> BeamMesh;

	UPROPERTY(EditAnywhere, Category="Enemies")
	TSubclassOf<UUserWidget> LifeBarWidgetClass;

	UPROPERTY(EditAnywhere, Category="Enemies")
	TObjectPtr<UNiagaraSystem> ImpactEffect;

	/** Small flat mesh for laser shot scorch marks that fade over time (decal-free) */
	UPROPERTY(EditAnywhere, Category="Enemies")
	TObjectPtr<UStaticMesh> ScorchMesh;

	// ---- World ------------------------------------------------------------

	UPROPERTY(EditAnywhere, Category="World|Power Node")
	TObjectPtr<UStaticMesh> NodeBaseMesh;

	UPROPERTY(EditAnywhere, Category="World|Power Node")
	TObjectPtr<UStaticMesh> NodeCoreMesh;

	UPROPERTY(EditAnywhere, Category="World|Power Node")
	TObjectPtr<UStaticMesh> NodeRingMesh;

	UPROPERTY(EditAnywhere, Category="World|Power Node")
	TObjectPtr<UStaticMesh> NodeScreenMesh;

	UPROPERTY(EditAnywhere, Category="World|Power Node")
	TObjectPtr<UStaticMesh> NodeConsoleMesh;

	/** Additive fresnel glass shell around the energy column (material param "Color", "Intensity") */
	UPROPERTY(EditAnywhere, Category="World|Power Node")
	TObjectPtr<UStaticMesh> NodeGlassMesh;

	/** Hub reactor (ENV-06): stepped dais, rib frame and crown. Slot 2 = energy trims (runtime-driven) */
	UPROPERTY(EditAnywhere, Category="World|Hub Reactor")
	TObjectPtr<UStaticMesh> ReactorBaseMesh;

	/** Hub reactor glass column (MAT-GLASS, runtime-driven); its collision fills the gaps between the ribs */
	UPROPERTY(EditAnywhere, Category="World|Hub Reactor")
	TObjectPtr<UStaticMesh> ReactorGlassMesh;

	UPROPERTY(EditAnywhere, Category="World|Hub Reactor")
	TObjectPtr<UStaticMesh> ReactorCoreMesh;

	/** Halo ring used twice (6 m and 9 m). Slot 2 = energy inner edge (runtime-driven) */
	UPROPERTY(EditAnywhere, Category="World|Hub Reactor")
	TObjectPtr<UStaticMesh> ReactorRingMesh;

	UPROPERTY(EditAnywhere, Category="World|Gateway")
	TObjectPtr<UStaticMesh> GatewayStairsMesh;

	UPROPERTY(EditAnywhere, Category="World|Pickups")
	TObjectPtr<UStaticMesh> HealthPackMesh;

	UPROPERTY(EditAnywhere, Category="World|Pickups")
	TObjectPtr<UStaticMesh> PickupRingMesh;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> PickupSound;

	UPROPERTY(EditAnywhere, Category="World|Gateway")
	TObjectPtr<UStaticMesh> GatewayBaseMesh;

	UPROPERTY(EditAnywhere, Category="World|Gateway")
	TObjectPtr<UStaticMesh> GatewayFrameMesh;

	UPROPERTY(EditAnywhere, Category="World|Gateway")
	TObjectPtr<UStaticMesh> GatewayInnerRingMesh;

	UPROPERTY(EditAnywhere, Category="World|Gateway")
	TObjectPtr<UStaticMesh> GatewayPortalMesh;

	UPROPERTY(EditAnywhere, Category="World|Gateway")
	TObjectPtr<UStaticMesh> GatewayBeaconMesh;

	UPROPERTY(EditAnywhere, Category="World|Terminal")
	TObjectPtr<UStaticMesh> TerminalMesh;

	UPROPERTY(EditAnywhere, Category="World|Terminal")
	TObjectPtr<UStaticMesh> TerminalScreenMesh;

	UPROPERTY(EditAnywhere, Category="World|Lights")
	TObjectPtr<UStaticMesh> LightFixtureMesh;

	// ---- Audio --------------------------------------------------------------

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundAttenuation> WorldAttenuation;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> AmbientLoop;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> MenuMusic;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> UIClick;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> UIHover;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> NodeActivate;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> NodeHum;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> TerminalBeep;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> Checkpoint;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> GatewayUnlock;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> PortalLoop;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> EndingSting;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> DroneAlert;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> DroneHover;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> LaserCharge;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> LaserFire;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> RobotAlert;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> EnemyHit;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> EnemyDestroyed;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> PlayerHit;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> Dodge;

	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> PunchSwing;
};
