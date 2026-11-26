// Copyright Epic Games, Inc. All Rights Reserved.
// Adapted for NEXUS from the UE 5.8 Third Person template's ACombatEnemy.

#pragma once

#include "CoreMinimal.h"
#include "NexusEnemyCharacter.h"
#include "CombatAttacker.h"
#include "Animation/AnimMontage.h"
#include "NexusCombatRobot.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 *  Humanoid security robot with melee attacks (UE5 mannequin skeleton, robot shell and materials).
 *  Attacks are telegraphed: the eye flares and a warning tone plays before every swing.
 */
UCLASS(Abstract)
class ANexusCombatRobot : public ANexusEnemyCharacter, public ICombatAttacker
{
	GENERATED_BODY()

public:

	ANexusCombatRobot();

	// ANexusEnemyCharacter
	virtual void StartAttack(AActor* Target) override;
	virtual void CancelAttack() override;
	virtual void HandleDeath() override;

	// ICombatAttacker (driven by montage notifies)
	virtual void DoAttackTrace(FName DamageSourceBone) override;
	virtual void CheckCombo() override;
	virtual void CheckChargedAttack() override;

protected:

	virtual void BeginPlay() override;
	virtual void ApplyStateColor(const FLinearColor& Color, float Intensity) override;
	virtual void Landed(const FHitResult& Hit) override;

	void BeginSwing();
	void AttackMontageEnded(UAnimMontage* Montage, bool bInterrupted);

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UPointLightComponent> EyeLight;

	/** Wind-up before the swing so the player can react */
	UPROPERTY(EditAnywhere, Category="Melee Attack", meta=(Units="s"))
	float TelegraphTime = 0.45f;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Trace", meta=(ClampMin=0, Units="cm"))
	float MeleeTraceDistance = 75.0f;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Trace", meta=(ClampMin=0, Units="cm"))
	float MeleeTraceRadius = 50.0f;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Damage", meta=(ClampMin=0))
	float MeleeDamage = 1.0f;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Damage", meta=(ClampMin=0, Units="cm/s"))
	float MeleeKnockbackImpulse = 150.0f;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Damage", meta=(ClampMin=0, Units="cm/s"))
	float MeleeLaunchImpulse = 250.0f;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Combo")
	TObjectPtr<UAnimMontage> ComboAttackMontage;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Combo")
	TArray<FName> ComboSectionNames;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Charged")
	TObjectPtr<UAnimMontage> ChargedAttackMontage;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Charged")
	FName ChargeLoopSection;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Charged")
	FName ChargeAttackSection;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Charged", meta=(ClampMin=1, ClampMax=20))
	int32 MinChargeLoops = 1;

	UPROPERTY(EditAnywhere, Category="Melee Attack|Charged", meta=(ClampMin=1, ClampMax=20))
	int32 MaxChargeLoops = 2;

	/** Name of the pelvis bone (kept for template Blueprint compatibility) */
	UPROPERTY(EditAnywhere, Category="Damage")
	FName PelvisBoneName;

private:

	FOnMontageEnded OnAttackMontageEnded;
	FTimerHandle TelegraphTimer;
	TWeakObjectPtr<AActor> AttackTarget;
	int32 TargetComboCount = 0;
	int32 CurrentComboAttack = 0;
	int32 TargetChargeLoops = 0;
	int32 CurrentChargeLoop = 0;
	bool bUseChargedAttack = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> ArmorPieces;

	/** Runtime instances of the energy pieces (eye slit, chest core); they follow the AI state color */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> GlowMaterials;

	/** Spec EN-02: 1.08-1.12 x the mannequin (about 2 m); the capsule matches it */
	UPROPERTY(EditAnywhere, Category="Robot", meta=(ClampMin=0.8, ClampMax=1.3))
	float MeshScale = 1.1f;
};
