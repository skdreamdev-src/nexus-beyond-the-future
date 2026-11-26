// Copyright Epic Games, Inc. All Rights Reserved.
// Adapted for NEXUS from the UE 5.8 Third Person template's ACombatEnemy.

#include "NexusCombatRobot.h"
#include "NexusGameData.h"
#include "NexusVisuals.h"
#include "CombatDamageable.h"
#include "Nexus.h"
#include "Components/PointLightComponent.h"
#include "Components/WidgetComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimInstance.h"
#include "TimerManager.h"

ANexusCombatRobot::ANexusCombatRobot()
{
	OnAttackMontageEnded.BindUObject(this, &ANexusCombatRobot::AttackMontageEnded);

	GetCapsuleComponent()->SetCapsuleSize(38.0f, 92.0f);

	EyeLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("EyeLight"));
	EyeLight->SetupAttachment(GetMesh(), TEXT("head"));
	EyeLight->SetRelativeLocation(FVector(10.0f, 18.0f, 0.0f));
	EyeLight->SetMobility(EComponentMobility::Movable);
	EyeLight->SetCastShadows(false);
	EyeLight->SetAttenuationRadius(260.0f);
	EyeLight->SetIntensityUnits(ELightUnits::Candelas);
	EyeLight->SetIntensity(8.0f);
	EyeLight->SetLightColor(FLinearColor(1.0f, 0.05f, 0.02f));

	UnitName = TEXT("Combat Robot");
	MaxHP = 4.0f;
	AttackRange = 170.0f;
	AttackCooldown = 1.4f;
	PatrolSpeed = 200.0f;
	ChaseSpeed = 390.0f;
	SightRadius = 1600.0f;
	LoseSightRadius = 2100.0f;
	LeashRadius = 3200.0f;
	LifeBar->SetRelativeLocation(FVector(0.0f, 0.0f, 120.0f));
}

void ANexusCombatRobot::BeginPlay()
{
	Super::BeginPlay();

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		if (Data->RobotMesh)
		{
			GetMesh()->SetSkeletalMeshAsset(Data->RobotMesh);
		}
		NexusVisuals::ApplyBodyMaterials(GetMesh(), Data->RobotBodyMaterials);
		NexusVisuals::AttachPieces(GetMesh(), Data->RobotArmor, ArmorPieces);
		if (!AlertSound)
		{
			AlertSound = Data->RobotAlert;
		}
	}
	OnAIStateChanged(ENexusAIState::Patrol);
}

void ANexusCombatRobot::ApplyStateColor(const FLinearColor& Color, float Intensity)
{
	if (EyeLight)
	{
		EyeLight->SetLightColor(Color);
		EyeLight->SetIntensity(Intensity);
	}
}

void ANexusCombatRobot::StartAttack(AActor* Target)
{
	if (!IsAttackReady() || !Target)
	{
		return;
	}
	bIsAttacking = true;
	AttackTarget = Target;

	// Telegraph: eye flares bright amber and a warning tone plays, then the swing starts
	ApplyStateColor(FLinearColor(1.0f, 0.7f, 0.1f), 120.0f);
	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::PlayAt(this, Data->RobotAlert, GetActorLocation(), 0.5f, 1.6f);
	}
	GetWorld()->GetTimerManager().SetTimer(TelegraphTimer, this, &ANexusCombatRobot::BeginSwing, TelegraphTime, false);
}

void ANexusCombatRobot::BeginSwing()
{
	if (bIsDead)
	{
		return;
	}
	ApplyStateColor(FLinearColor(1.0f, 0.04f, 0.02f), 40.0f);

	if (AActor* Target = AttackTarget.Get())
	{
		const FVector ToTarget = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (!ToTarget.IsNearlyZero())
		{
			SetActorRotation(ToTarget.Rotation());
		}
	}

	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	bUseChargedAttack = ChargedAttackMontage && FMath::FRand() < 0.3f;
	UAnimMontage* Montage = bUseChargedAttack ? ChargedAttackMontage.Get() : ComboAttackMontage.Get();

	if (!Anim || !Montage)
	{
		// No animation available: resolve the hit directly so the encounter still works
		DoAttackTrace(TEXT("hand_r"));
		AttackMontageEnded(nullptr, false);
		return;
	}

	if (bUseChargedAttack)
	{
		TargetChargeLoops = FMath::RandRange(MinChargeLoops, MaxChargeLoops);
		CurrentChargeLoop = 0;
	}
	else
	{
		TargetComboCount = FMath::RandRange(1, FMath::Max(1, ComboSectionNames.Num() - 1));
		CurrentComboAttack = 0;
	}

	if (Anim->Montage_Play(Montage, 1.0f, EMontagePlayReturnType::MontageLength, 0.0f, true) > 0.0f)
	{
		Anim->Montage_SetEndDelegate(OnAttackMontageEnded, Montage);
	}
	else
	{
		AttackMontageEnded(Montage, true);
	}
}

void ANexusCombatRobot::AttackMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	bIsAttacking = false;
	NextAttackTime = GetWorld()->GetTimeSeconds() + AttackCooldown;
}

void ANexusCombatRobot::CancelAttack()
{
	GetWorld()->GetTimerManager().ClearTimer(TelegraphTimer);
	if (UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		Anim->Montage_Stop(0.15f);
	}
	Super::CancelAttack();
}

void ANexusCombatRobot::DoAttackTrace(FName DamageSourceBone)
{
	TArray<FHitResult> Hits;
	const FVector Start = GetMesh()->GetSocketLocation(DamageSourceBone);
	const FVector End = Start + GetActorForwardVector() * MeleeTraceDistance;

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(NexusRobotMelee), false, this);

	if (GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, ObjectParams, FCollisionShape::MakeSphere(MeleeTraceRadius), QueryParams))
	{
		TSet<AActor*> Damaged;
		for (const FHitResult& Hit : Hits)
		{
			AActor* Actor = Hit.GetActor();
			if (!Actor || Damaged.Contains(Actor) || !Actor->ActorHasTag(TEXT("Player")))
			{
				continue;
			}
			if (ICombatDamageable* Damageable = Cast<ICombatDamageable>(Actor))
			{
				Damaged.Add(Actor);
				const FVector Impulse = (Hit.ImpactNormal * -MeleeKnockbackImpulse) + (FVector::UpVector * MeleeLaunchImpulse);
				Damageable->ApplyDamage(MeleeDamage, this, Hit.ImpactPoint, Impulse);
			}
		}
	}
}

void ANexusCombatRobot::CheckCombo()
{
	++CurrentComboAttack;
	if (CurrentComboAttack < TargetComboCount && ComboSectionNames.IsValidIndex(CurrentComboAttack))
	{
		if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
		{
			Anim->Montage_JumpToSection(ComboSectionNames[CurrentComboAttack], ComboAttackMontage);
		}
	}
}

void ANexusCombatRobot::CheckChargedAttack()
{
	++CurrentChargeLoop;
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		Anim->Montage_JumpToSection(CurrentChargeLoop >= TargetChargeLoops ? ChargeAttackSection : ChargeLoopSection, ChargedAttackMontage);
	}
}

void ANexusCombatRobot::HandleDeath()
{
	Super::HandleDeath();
	// Ragdoll collapse
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);
	for (UStaticMeshComponent* Piece : ArmorPieces)
	{
		if (Piece)
		{
			Piece->SetVisibility(true);
		}
	}
}

void ANexusCombatRobot::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
}
