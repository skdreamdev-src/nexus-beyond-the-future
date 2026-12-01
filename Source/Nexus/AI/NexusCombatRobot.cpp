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
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"

ANexusCombatRobot::ANexusCombatRobot()
{
	OnAttackMontageEnded.BindUObject(this, &ANexusCombatRobot::AttackMontageEnded);

	GetCapsuleComponent()->SetCapsuleSize(40.0f, 100.0f);

	EyeLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("EyeLight"));
	EyeLight->SetupAttachment(GetMesh(), TEXT("head"));
	EyeLight->SetRelativeLocation(FVector(10.0f, 30.0f, 0.0f));
	EyeLight->SetMobility(EComponentMobility::Movable);
	EyeLight->SetCastShadows(false);
	EyeLight->SetSpecularScale(0.0f);   // no hotspot on the glossy faceplate; the light only tints the surroundings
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
	LifeBar->SetRelativeLocation(FVector(0.0f, 0.0f, 132.0f));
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
		// Scale before attaching armor so the pieces are placed on the final pose (feet on the capsule bottom)
		GetMesh()->SetRelativeScale3D(FVector(MeshScale));
		GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
		NexusVisuals::AttachPieces(GetMesh(), Data->RobotArmor, ArmorPieces);

		const UMaterial* EnergyBase = Data->EnergyMaterial ? Data->EnergyMaterial->GetMaterial() : nullptr;
		UStaticMeshComponent* EyePiece = nullptr;
		for (UStaticMeshComponent* Piece : ArmorPieces)
		{
			UMaterialInterface* PieceMaterial = Piece ? Piece->GetMaterial(0) : nullptr;
			if (PieceMaterial && EnergyBase && PieceMaterial->GetMaterial() == EnergyBase)
			{
				GlowMaterials.Add(Piece->CreateDynamicMaterialInstance(0, PieceMaterial));
				if (!EyePiece || Piece->GetComponentLocation().Z > EyePiece->GetComponentLocation().Z)
				{
					EyePiece = Piece;   // the highest energy piece is the eye slit
				}
			}
		}
		// The Blender-built robot (ADR-028) is one skinned mesh: its eye, chest core and joint lights are material slots
		// using the energy material, so they get the state colour the same way the separate pieces did
		USkeletalMeshComponent* Body = GetMesh();
		for (int32 Slot = 0; Slot < Body->GetNumMaterials(); ++Slot)
		{
			UMaterialInterface* SlotMaterial = Body->GetMaterial(Slot);
			if (SlotMaterial && EnergyBase && SlotMaterial->GetMaterial() == EnergyBase)
			{
				GlowMaterials.Add(Body->CreateDynamicMaterialInstance(Slot, SlotMaterial));
			}
		}
		// Place the eye light just in front of the slit (bone-space axes differ from the actor's forward)
		if (EyePiece && EyeLight)
		{
			// 60 cm out (was 35): at 35 cm the light washed the white head block pink (character pass 2, ADR-026)
			EyeLight->SetWorldLocation(EyePiece->GetComponentLocation() + GetActorForwardVector() * 60.0f);
		}
		else if (EyeLight && Body->GetBoneIndex(TEXT("head")) != INDEX_NONE)
		{
			// Skinned robot: the eye slit sits about 8.4 cm above the head bone (mannequin scale), 60 cm out as before.
			// The light stays attached to the head bone, so it follows the head from here on.
			const FVector Eye = Body->GetSocketLocation(TEXT("head")) + GetActorUpVector() * (8.4f * MeshScale);
			EyeLight->SetWorldLocation(Eye + GetActorForwardVector() * 60.0f);
		}
		if (!AlertSound)
		{
			AlertSound = Data->RobotAlert;
		}
	}
	OnAIStateChanged(ENexusAIState::Patrol);
}

void ANexusCombatRobot::ApplyStateColor(const FLinearColor& Color, float Intensity)
{
	// Eye slit and chest core: tier 2 at patrol (about 4), brightest during the attack telegraph, off when destroyed
	const float Glow = Intensity > 0.0f ? 3.0f + Intensity * 0.15f : 0.0f;
	for (UMaterialInstanceDynamic* GlowMaterial : GlowMaterials)
	{
		NexusVisuals::SetEnergy(GlowMaterial, Color, Glow);
	}
	if (EyeLight)
	{
		EyeLight->SetLightColor(Color);
		// The white head shell sits right next to the light; the skinned robot's own eye, core and joint slots glow, so
		// the light only has to tint the surroundings (0.25 washed the Blender robot's head and chest pink, ADR-028)
		EyeLight->SetIntensity(Intensity * 0.1f);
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
	NextAttackTime = GetWorld()->GetTimeSeconds() + GetAttackCooldown();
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
