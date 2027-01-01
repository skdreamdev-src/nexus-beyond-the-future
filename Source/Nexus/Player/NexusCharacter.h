// Copyright Epic Games, Inc. All Rights Reserved.
// Adapted for NEXUS from the UE 5.8 Third Person template's ACombatCharacter.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CombatAttacker.h"
#include "CombatDamageable.h"
#include "NexusTypes.h"
#include "Animation/AnimInstance.h"
#include "NexusCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UWidgetComponent;
class UCombatLifeBar;
class UNexusInteractionComponent;
class UPointLightComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
struct FInputActionValue;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNexusHealthChanged, float, Current, float, Max);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnNexusPlayerDied);

/**
 *  The NEXUS explorer: third-person movement, sprint, dodge (with brief invulnerability),
 *  energy-gauntlet melee combo + charged strike, hit reactions, death and checkpoint respawn,
 *  out-of-combat regeneration and interaction.
 *  Input actions come from UNexusInputSubsystem; meshes/montages are set on the Blueprint (BP_NexusHero).
 */
UCLASS(Abstract)
class ANexusCharacter : public ACharacter, public ICombatAttacker, public ICombatDamageable
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UCameraComponent> FollowCamera;

	/** Kept from the template (enemy-style overhead bar); hidden for the player, the HUD shows health */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UWidgetComponent> LifeBar;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UNexusInteractionComponent> Interaction;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UPointLightComponent> GauntletLightLeft;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UPointLightComponent> GauntletLightRight;

public:

	ANexusCharacter();

	// ---- Queries used by HUD, tests and autopilot ----------------------------

	UFUNCTION(BlueprintPure, Category="Health") float GetCurrentHP() const { return CurrentHP; }
	UFUNCTION(BlueprintPure, Category="Health") float GetMaxHP() const { return MaxHP; }
	UFUNCTION(BlueprintPure, Category="Health") bool IsDead() const { return bIsDead; }
	float GetJogSpeed() const { return JogSpeed; }
	float GetSprintSpeed() const { return SprintSpeed; }

	UNexusInteractionComponent* GetInteraction() const { return Interaction; }

	/** Ignores all damage (autopilot runs, debug) */
	void SetGodMode(bool bEnabled) { bGodMode = bEnabled; }

	/** Locks player-driven movement/combat (cinematics) */
	void SetInputLocked(bool bLocked);

	UPROPERTY(BlueprintAssignable, Category="Health")
	FOnNexusHealthChanged OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category="Health")
	FOnNexusPlayerDied OnPlayerDied;

	// ---- Input routing (also callable from UI/autopilot) ---------------------

	UFUNCTION(BlueprintCallable, Category="Input") virtual void DoMove(float Right, float Forward);
	UFUNCTION(BlueprintCallable, Category="Input") virtual void DoLook(float Yaw, float Pitch);
	UFUNCTION(BlueprintCallable, Category="Input") virtual void DoComboAttackStart();
	UFUNCTION(BlueprintCallable, Category="Input") virtual void DoComboAttackEnd();
	UFUNCTION(BlueprintCallable, Category="Input") virtual void DoChargedAttackStart();
	UFUNCTION(BlueprintCallable, Category="Input") virtual void DoChargedAttackEnd();
	UFUNCTION(BlueprintCallable, Category="Input") void DoDodge();
	UFUNCTION(BlueprintCallable, Category="Input") void JumpPressed();
	UFUNCTION(BlueprintCallable, Category="Input") void JumpReleased();
	UFUNCTION(BlueprintCallable, Category="Input") void DoInteract();
	UFUNCTION(BlueprintCallable, Category="Input") void SetSprinting(bool bSprint);

	// ---- ICombatAttacker ---------------------------------------------------------

	virtual void DoAttackTrace(FName DamageSourceBone) override;
	virtual void CheckCombo() override;
	virtual void CheckChargedAttack() override;
	void LoopOrResolveChargedAttack();

	// ---- ICombatDamageable -------------------------------------------------------

	virtual void ApplyDamage(float Damage, AActor* DamageCauser, const FVector& DamageLocation, const FVector& DamageImpulse) override;
	virtual void HandleDeath() override;
	virtual void ApplyHealing(float Healing, AActor* Healer) override;
	virtual void NotifyDanger(const FVector& DangerLocation, AActor* DangerSource) override;

	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode = 0) override;
	/** Ledge grace: a first jump is still allowed just after walking off an edge */
	virtual bool CanJumpWhileFalling() const override;

	/** True if Now is no more than Window seconds after EventTime (a window of 0 or less is never open) */
	static bool IsWithinJumpWindow(double Now, double EventTime, float Window);

	/** Suit light brightness (1 = normal) with Remaining seconds of a heal surge left: PeakScale at the start, eased back to 1 */
	static float ComputeSuitSurge(float Remaining, float Duration, float PeakScale);
	/** Brightness the suit lights were last set to (1 = normal) */
	float GetSuitLightScale() const { return SuitLightScale; }
	int32 GetNumSuitLights() const { return SuitLights.Num(); }

	FORCEINLINE USpringArmComponent* GetCameraBoom() const { return CameraBoom; }
	FORCEINLINE UCameraComponent* GetFollowCamera() const { return FollowCamera; }

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void NotifyControllerChanged() override;

	// Template Blueprint hooks (implemented in BP_NexusHero: camera shake, hit VFX, camera side)
	UFUNCTION(BlueprintImplementableEvent, Category="Combat") void BP_ToggleCamera();
	UFUNCTION(BlueprintImplementableEvent, Category="Combat") void DealtDamage(float Damage, const FVector& ImpactPoint);
	UFUNCTION(BlueprintImplementableEvent, Category="Combat") void ReceivedDamage(float Damage, const FVector& ImpactPoint, const FVector& DamageDirection);

	// ---- Health ---------------------------------------------------------------------

	UPROPERTY(EditAnywhere, Category="Damage", meta=(ClampMin=1, ClampMax=100))
	float MaxHP = 10.0f;

	UPROPERTY(VisibleAnywhere, Category="Damage")
	float CurrentHP = 0.0f;

	UPROPERTY(EditAnywhere, Category="Damage")
	FLinearColor LifeBarColor = FLinearColor(0.0f, 0.8f, 1.0f);

	UPROPERTY(EditAnywhere, Category="Damage")
	FName PelvisBoneName;

	UPROPERTY(EditAnywhere, Category="Damage")
	TObjectPtr<UCombatLifeBar> LifeBarWidget;

	/** Seconds of invulnerability after being hit (prevents stun-locks) */
	UPROPERTY(EditAnywhere, Category="Damage", meta=(Units="s"))
	float HitInvulnerabilityTime = 0.6f;

	UPROPERTY(EditAnywhere, Category="Damage|Regeneration", meta=(Units="s"))
	float RegenDelay = 6.0f;

	/** HP per second once out of combat */
	UPROPERTY(EditAnywhere, Category="Damage|Regeneration")
	float RegenRate = 0.75f;

	/** MaxHP as set on the class: the difficulty scales it (ADR-032) */
	float BaseMaxHP = 10.0f;
	/** Integrity follows the difficulty: set at spawn, and rescaled in proportion when the difficulty changes */
	void ApplyDifficultyToHealth(bool bAtSpawn);
	void HandleDifficultyChanged(ENexusDifficulty Level);
	FDelegateHandle DifficultyHandle;

	// ---- Movement -------------------------------------------------------------------

	UPROPERTY(EditAnywhere, Category="Movement", meta=(Units="cm/s"))
	float JogSpeed = 450.0f;

	UPROPERTY(EditAnywhere, Category="Movement", meta=(Units="cm/s"))
	float SprintSpeed = 680.0f;

	/** Jump still works this long after walking off an edge. 0 = off */
	UPROPERTY(EditAnywhere, Category="Movement|Jump", meta=(ClampMin=0, ClampMax=0.5, Units="s"))
	float LedgeJumpGrace = 0.12f;

	/** A jump pressed this long before landing happens on landing. 0 = off */
	UPROPERTY(EditAnywhere, Category="Movement|Jump", meta=(ClampMin=0, ClampMax=0.5, Units="s"))
	float JumpBufferTime = 0.12f;

	UPROPERTY(EditAnywhere, Category="Dodge", meta=(Units="cm/s"))
	float DodgeSpeed = 1250.0f;

	UPROPERTY(EditAnywhere, Category="Dodge", meta=(Units="s"))
	float DodgeCooldown = 0.7f;

	UPROPERTY(EditAnywhere, Category="Dodge", meta=(Units="s"))
	float DodgeInvulnerabilityTime = 0.4f;

	/** The forward dash plays the template's MM_Dash, whose root motion (8.75 m) overrides the launch. This scales it so the
	 *  dash peaks near DodgeSpeed: about 4.4 m (ADR-031, measured by the gameplay QA's T04 steps) */
	UPROPERTY(EditAnywhere, Category="Dodge", meta=(ClampMin="0.1", ClampMax="1.0"))
	float DodgeRootMotionScale = 0.5f;

	// ---- Suit lights (cosmetic) -----------------------------------------------------

	/** Suit light brightness when a heal lands, as a multiple of normal. 1 = off */
	UPROPERTY(EditAnywhere, Category="Suit Lights", meta=(ClampMin=1, ClampMax=4))
	float HealSurgeScale = 1.8f;

	/** Time the heal surge takes to ease back to normal */
	UPROPERTY(EditAnywhere, Category="Suit Lights", meta=(ClampMin=0, ClampMax=3, Units="s"))
	float HealSurgeDuration = 0.7f;

	// ---- Melee (template values) ---------------------------------------------------------

	UPROPERTY(EditAnywhere, Category="Melee Attack", meta=(ClampMin=0, ClampMax=5, Units="s"))
	float AttackInputCacheTimeTolerance = 1.0f;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Trace", meta=(ClampMin=0, ClampMax=500, Units="cm"))
	float MeleeTraceDistance = 75.0f;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Trace", meta=(ClampMin=0, ClampMax=200, Units="cm"))
	float MeleeTraceRadius = 75.0f;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Trace", meta=(ClampMin=0, ClampMax=500, Units="cm"))
	float DangerTraceDistance = 300.0f;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Trace", meta=(ClampMin=0, ClampMax=200, Units="cm"))
	float DangerTraceRadius = 100.0f;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Damage", meta=(ClampMin=0, ClampMax=100))
	float MeleeDamage = 1.0f;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Damage", meta=(ClampMin=0, ClampMax=1000, Units="cm/s"))
	float MeleeKnockbackImpulse = 250.0f;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Damage", meta=(ClampMin=0, ClampMax=1000, Units="cm/s"))
	float MeleeLaunchImpulse = 300.0f;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Combo")
	TObjectPtr<UAnimMontage> ComboAttackMontage;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Combo")
	TArray<FName> ComboSectionNames;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Combo", meta=(ClampMin=0, ClampMax=5, Units="s"))
	float ComboInputCacheTimeTolerance = 0.45f;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Charged")
	TObjectPtr<UAnimMontage> ChargedAttackMontage;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Charged")
	FName ChargeLoopSection;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Charged")
	FName ChargeAttackSection;

	// ---- Camera / respawn ----------------------------------------------------------

	UPROPERTY(EditAnywhere, Category="Camera", meta=(ClampMin=0, ClampMax=1000, Units="cm"))
	float DeathCameraDistance = 500.0f;

	UPROPERTY(EditAnywhere, Category="Camera", meta=(ClampMin=0, ClampMax=1000, Units="cm"))
	float DefaultCameraDistance = 380.0f;

	UPROPERTY(EditAnywhere, Category="Respawn", meta=(ClampMin=0, ClampMax=10, Units="s"))
	float RespawnTime = 3.0f;

private:

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void SprintPressed();
	void SprintReleased();

	void ComboAttack();
	void ChargedAttack();
	void AttackMontageEnded(UAnimMontage* Montage, bool bInterrupted);
	void NotifyEnemiesOfIncomingAttack();
	void RespawnCharacter();
	void EndInvulnerability();
	void PlaySlotAnimation(UAnimSequenceBase* Animation, float PlayRate);
	void BroadcastHealth();
	void SetGauntletGlow(float Intensity);

	bool bIsAttacking = false;
	bool bIsChargingAttack = false;
	bool bHasLoopedChargedAttack = false;
	bool bHasReleasedChargedAttack = false;
	int32 ComboCount = 0;
	float CachedAttackInputTime = 0.0f;

	bool bIsDead = false;
	bool bGodMode = false;
	bool bInvulnerable = false;
	bool bInputLocked = false;
	bool bWantsSprint = false;
	float LastDodgeTime = -100.0f;
	/** When the hero last walked off an edge (not a jump, launch or dodge) */
	double WalkedOffEdgeAt = -100.0;
	/** When jump was last pressed in the air, too late for the ledge grace */
	double JumpBufferedAt = -100.0;
	/** A buffered jump starts on the next movement update: letting go of the key must not cancel it */
	bool bLandingJumpQueued = false;
	float LastDamageTime = -100.0f;
	float GauntletGlow = 0.0f;

	FOnMontageEnded OnAttackMontageEnded;
	FTimerHandle RespawnTimer;
	FTimerHandle InvulnerabilityTimer;
	FTimerHandle DodgeRootMotionTimer;
	void RestoreRootMotionScale();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> ArmorPieces;

	// Suit lights (cosmetic): the hero mesh's energy slots (visor V and suit strips) flicker for a moment when the hero is
	// hit, surge when a heal lands and fade out on death. A respawn spawns a fresh character, so nothing needs restoring.
	void FindSuitLights();
	void SetSuitLights(float Scale);
	void UpdateSuitLights(float DeltaSeconds);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> SuitLights;
	TArray<float> SuitLightBase;
	float SuitFlickerRemaining = 0.0f;
	float SuitFlickerClock = 0.0f;
	float SuitDeathFade = 1.0f;
	float SuitSurgeRemaining = 0.0f;
	float SuitLightScale = 1.0f;

	/** Gamepad rumble on the owning player's controller (no effect without a force-feedback device) */
	void Rumble(float Intensity, float Duration) const;
};
