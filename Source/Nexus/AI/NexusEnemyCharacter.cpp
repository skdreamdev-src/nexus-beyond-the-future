// NEXUS: Beyond the Future

#include "NexusEnemyCharacter.h"
#include "NexusGameInstance.h"
#include "NexusSecurityAIController.h"
#include "NexusGameMode.h"
#include "NexusGameData.h"
#include "NexusVisuals.h"
#include "CombatLifeBar.h"
#include "Nexus.h"
#include "Components/WidgetComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/DamageEvents.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"

ANexusEnemyCharacter::ANexusEnemyCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	AIControllerClass = ANexusSecurityAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->bUseControllerDesiredRotation = false;
	Move->RotationRate = FRotator(0.0f, 360.0f, 0.0f);
	Move->MaxWalkSpeed = PatrolSpeed;

	LifeBar = CreateDefaultSubobject<UWidgetComponent>(TEXT("LifeBar"));
	LifeBar->SetupAttachment(RootComponent);
	LifeBar->SetWidgetSpace(EWidgetSpace::Screen);
	LifeBar->SetDrawSize(FVector2D(110.0f, 14.0f));
	LifeBar->SetRelativeLocation(FVector(0.0f, 0.0f, 120.0f));
	LifeBar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ANexusEnemyCharacter::BeginPlay()
{
	CurrentHP = MaxHP;
	Super::BeginPlay();

	if (!LifeBar->GetWidgetClass())
	{
		if (const UNexusGameData* Data = UNexusGameData::Get())
		{
			LifeBar->SetWidgetClass(Data->LifeBarWidgetClass);
		}
	}
	LifeBar->InitWidget();
	LifeBarWidget = Cast<UCombatLifeBar>(LifeBar->GetUserWidgetObject());
	if (LifeBarWidget)
	{
		LifeBarWidget->SetLifePercentage(1.0f);
		LifeBarWidget->SetBarColor(FLinearColor(1.0f, 0.15f, 0.08f));
	}
	LifeBar->SetHiddenInGame(true);
	GetCharacterMovement()->MaxWalkSpeed = PatrolSpeed;
}

void ANexusEnemyCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LifeBarTimer);
		World->GetTimerManager().ClearTimer(DeathTimer);
	}
	Super::EndPlay(EndPlayReason);
}

bool ANexusEnemyCharacter::IsAttackReady() const
{
	return !bIsDead && !bIsAttacking && GetWorld() && GetWorld()->GetTimeSeconds() >= NextAttackTime;
}

float ANexusEnemyCharacter::GetChaseSpeed() const
{
	return ChaseSpeed * NexusDifficulty::CurrentTuning(this).EnemyChaseScale;
}

float ANexusEnemyCharacter::GetSightRadius() const
{
	return SightRadius * NexusDifficulty::CurrentTuning(this).EnemySightScale;
}

float ANexusEnemyCharacter::GetLoseSightRadius() const
{
	return LoseSightRadius * NexusDifficulty::CurrentTuning(this).EnemySightScale;
}

float ANexusEnemyCharacter::GetAttackCooldown() const
{
	return AttackCooldown * NexusDifficulty::CurrentTuning(this).EnemyCooldownScale;
}

FNexusAITuning ANexusEnemyCharacter::GetAITuning() const
{
	FNexusAITuning T;
	T.AlertDuration = AlertDuration * NexusDifficulty::CurrentTuning(this).EnemyAlertScale;
	T.ReacquireAlertDuration = FMath::Min(0.35f, AlertDuration);
	T.LoseTargetGrace = LoseTargetGrace;
	T.SearchDuration = SearchDuration;
	T.AttackRange = AttackRange;
	T.LeashRadius = LeashRadius;
	return T;
}

void ANexusEnemyCharacter::OnAIStateChanged(ENexusAIState NewState)
{
	const ENexusAIState Previous = VisualState;
	VisualState = NewState;

	switch (NewState)
	{
	case ENexusAIState::Alert:
		ApplyStateColor(FLinearColor(1.0f, 0.55f, 0.0f), 30.0f);
		if (Previous == ENexusAIState::Patrol || Previous == ENexusAIState::Idle || Previous == ENexusAIState::Return)
		{
			NexusVisuals::PlayAt(this, AlertSound, GetActorLocation());
		}
		break;
	case ENexusAIState::Pursue:
	case ENexusAIState::Attack:
		ApplyStateColor(FLinearColor(1.0f, 0.04f, 0.02f), 40.0f);
		break;
	case ENexusAIState::Search:
		ApplyStateColor(FLinearColor(1.0f, 0.45f, 0.02f), 18.0f);
		break;
	case ENexusAIState::Dead:
		ApplyStateColor(FLinearColor::Black, 0.0f);
		break;
	default:
		ApplyStateColor(FLinearColor(0.9f, 0.05f, 0.03f), 8.0f);
		break;
	}
}

void ANexusEnemyCharacter::ApplyDamage(float Damage, AActor* DamageCauser, const FVector& DamageLocation, const FVector& DamageImpulse)
{
	if (bIsDead)
	{
		return;
	}

	FDamageEvent DamageEvent;
	const float Actual = TakeDamage(Damage, DamageEvent, nullptr, DamageCauser);
	if (Actual <= 0.0f)
	{
		return;
	}

	if (!bIsDead)
	{
		GetCharacterMovement()->AddImpulse(DamageImpulse * 0.6f, true);
	}

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::PlayAt(this, Data->EnemyHit, DamageLocation);
		if (Data->ImpactEffect)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Data->ImpactEffect, DamageLocation);
		}
	}

	ReceivedDamage(Actual, DamageLocation, DamageImpulse.GetSafeNormal());

	// Getting hit always makes the unit aware of the attacker
	if (ANexusSecurityAIController* AI = Cast<ANexusSecurityAIController>(GetController()))
	{
		AI->NotifyDamagedBy(DamageCauser);
	}
}

float ANexusEnemyCharacter::TakeDamage(float Damage, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bIsDead || Damage <= 0.0f)
	{
		return 0.0f;
	}

	CurrentHP = FMath::Max(0.0f, CurrentHP - Damage);
	UE_LOG(LogNexusAI, Log, TEXT("%s took %.1f damage (%.1f/%.1f)"), *GetName(), Damage, CurrentHP, MaxHP);

	if (LifeBarWidget)
	{
		LifeBarWidget->SetLifePercentage(CurrentHP / MaxHP);
	}
	ShowLifeBar();

	if (CurrentHP <= 0.0f)
	{
		HandleDeath();
	}
	return Damage;
}

void ANexusEnemyCharacter::HandleDeath()
{
	if (bIsDead)
	{
		return;
	}
	bIsDead = true;
	CancelAttack();
	UE_LOG(LogNexusAI, Log, TEXT("%s destroyed"), *GetName());

	HideLifeBar();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();
	OnAIStateChanged(ENexusAIState::Dead);

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::PlayAt(this, Data->EnemyDestroyed, GetActorLocation());
	}

	if (ANexusSecurityAIController* AI = Cast<ANexusSecurityAIController>(GetController()))
	{
		AI->NotifyPawnDied();
	}
	if (ANexusGameMode* GM = GetWorld()->GetAuthGameMode<ANexusGameMode>())
	{
		GM->NotifyEnemyDisabled(this);
	}

	OnEnemyDied.Broadcast();
	GetWorld()->GetTimerManager().SetTimer(DeathTimer, this, &ANexusEnemyCharacter::RemoveFromLevel, DeathRemovalTime);
}

void ANexusEnemyCharacter::ApplyHealing(float Healing, AActor* Healer)
{
	if (!bIsDead)
	{
		CurrentHP = FMath::Min(MaxHP, CurrentHP + Healing);
	}
}

void ANexusEnemyCharacter::NotifyDanger(const FVector& DangerLocation, AActor* DangerSource)
{
	// An incoming player attack also reveals the attacker
	if (!bIsDead && DangerSource && DangerSource->ActorHasTag(TEXT("Player")))
	{
		if (ANexusSecurityAIController* AI = Cast<ANexusSecurityAIController>(GetController()))
		{
			AI->NotifyDamagedBy(DangerSource);
		}
	}
}

void ANexusEnemyCharacter::ShowLifeBar()
{
	if (bIsDead)
	{
		return;
	}
	LifeBar->SetHiddenInGame(false);
	GetWorld()->GetTimerManager().SetTimer(LifeBarTimer, this, &ANexusEnemyCharacter::HideLifeBar, 5.0f, false);
}

void ANexusEnemyCharacter::HideLifeBar()
{
	LifeBar->SetHiddenInGame(true);
}

void ANexusEnemyCharacter::RemoveFromLevel()
{
	Destroy();
}
