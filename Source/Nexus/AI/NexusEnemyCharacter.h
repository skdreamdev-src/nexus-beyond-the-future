// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CombatDamageable.h"
#include "NexusTypes.h"
#include "NexusAIStateLogic.h"
#include "NexusEnemyCharacter.generated.h"

class UWidgetComponent;
class UCombatLifeBar;
class ANexusPatrolRoute;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnNexusEnemyDied);

/**
 *  Base for NEXUS security units (drone, combat robot): health, damage reaction, death,
 *  AI tuning values and state-driven visuals. Possessed by ANexusSecurityAIController.
 */
UCLASS(Abstract)
class ANexusEnemyCharacter : public ACharacter, public ICombatDamageable
{
	GENERATED_BODY()

public:

	ANexusEnemyCharacter();

	// ---- AI-facing API ------------------------------------------------------

	/** Begins an attack on the target. Implementations set bIsAttacking until the attack resolves. */
	virtual void StartAttack(AActor* Target) {}

	/** Interrupts any attack in progress (e.g. when killed) */
	virtual void CancelAttack() { bIsAttacking = false; }

	bool IsAttacking() const { return bIsAttacking; }
	bool IsAttackReady() const;
	bool IsDead() const { return bIsDead; }

	/** Called by the controller on every state change: lights, sounds, life bar */
	virtual void OnAIStateChanged(ENexusAIState NewState);

	FNexusAITuning GetAITuning() const;
	ANexusPatrolRoute* GetPatrolRoute() const { return PatrolRoute; }

	float GetPatrolSpeed() const { return PatrolSpeed; }
	/** These follow the difficulty (ADR-032) */
	float GetChaseSpeed() const;
	float GetSightRadius() const;
	float GetLoseSightRadius() const;
	float GetAttackCooldown() const;
	float GetSightHalfAngle() const { return SightHalfAngle; }
	FName GetUnitName() const { return UnitName; }

	UPROPERTY(BlueprintAssignable, Category="Events")
	FOnNexusEnemyDied OnEnemyDied;

	// ---- ICombatDamageable --------------------------------------------------

	virtual void ApplyDamage(float Damage, AActor* DamageCauser, const FVector& DamageLocation, const FVector& DamageImpulse) override;
	virtual void HandleDeath() override;
	virtual void ApplyHealing(float Healing, AActor* Healer) override;
	virtual void NotifyDanger(const FVector& DangerLocation, AActor* DangerSource) override;

	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	/** Patrol route placed in the level (optional: without one the unit guards its spawn point) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="AI")
	TObjectPtr<ANexusPatrolRoute> PatrolRoute;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Blueprint hook for damage effects (kept from the template's CombatEnemy) */
	UFUNCTION(BlueprintImplementableEvent, Category="Combat")
	void ReceivedDamage(float Damage, const FVector& ImpactPoint, const FVector& DamageDirection);

	/** Subclasses color their lights from this (patrol red, alert amber, attack bright red, ...) */
	virtual void ApplyStateColor(const FLinearColor& Color, float Intensity) {}

	void ShowLifeBar();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UWidgetComponent> LifeBar;

	UPROPERTY(EditAnywhere, Category="Identity")
	FName UnitName = TEXT("Security Unit");

	UPROPERTY(EditAnywhere, Category="Damage", meta=(ClampMin=1))
	float MaxHP = 3.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Damage")
	float CurrentHP = 0.0f;

	UPROPERTY(EditAnywhere, Category="Damage", meta=(Units="s"))
	float DeathRemovalTime = 6.0f;

	UPROPERTY(EditAnywhere, Category="AI|Senses", meta=(Units="cm"))
	float SightRadius = 1800.0f;

	UPROPERTY(EditAnywhere, Category="AI|Senses", meta=(Units="cm"))
	float LoseSightRadius = 2300.0f;

	UPROPERTY(EditAnywhere, Category="AI|Senses", meta=(Units="deg"))
	float SightHalfAngle = 55.0f;

	UPROPERTY(EditAnywhere, Category="AI|Movement", meta=(Units="cm/s"))
	float PatrolSpeed = 220.0f;

	UPROPERTY(EditAnywhere, Category="AI|Movement", meta=(Units="cm/s"))
	float ChaseSpeed = 400.0f;

	UPROPERTY(EditAnywhere, Category="AI|Combat", meta=(Units="cm"))
	float AttackRange = 180.0f;

	UPROPERTY(EditAnywhere, Category="AI|Combat", meta=(Units="s"))
	float AttackCooldown = 1.5f;

	UPROPERTY(EditAnywhere, Category="AI|Timing", meta=(Units="s"))
	float AlertDuration = 0.9f;

	UPROPERTY(EditAnywhere, Category="AI|Timing", meta=(Units="s"))
	float SearchDuration = 6.0f;

	UPROPERTY(EditAnywhere, Category="AI|Timing", meta=(Units="s"))
	float LoseTargetGrace = 1.5f;

	UPROPERTY(EditAnywhere, Category="AI|Movement", meta=(Units="cm"))
	float LeashRadius = 3500.0f;

	/** Sound when this unit first spots the player */
	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundBase> AlertSound;

	bool bIsDead = false;
	bool bIsAttacking = false;
	float NextAttackTime = 0.0f;
	ENexusAIState VisualState = ENexusAIState::Idle;

	UPROPERTY(Transient)
	TObjectPtr<UCombatLifeBar> LifeBarWidget;

private:

	void HideLifeBar();
	void RemoveFromLevel();

	FTimerHandle LifeBarTimer;
	FTimerHandle DeathTimer;
};
