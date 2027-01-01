// Copyright Epic Games, Inc. All Rights Reserved.
// Adapted for NEXUS from the UE 5.8 Third Person template's ACombatCharacter.

#include "NexusCharacter.h"
#include "NexusInteractionComponent.h"
#include "NexusInputSubsystem.h"
#include "NexusGameInstance.h"
#include "NexusGameData.h"
#include "NexusPlayerController.h"
#include "NexusVisuals.h"
#include "CombatLifeBar.h"
#include "Nexus.h"
#include "Components/CapsuleComponent.h"
#include "Components/WidgetComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "Engine/DamageEvents.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

ANexusCharacter::ANexusCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	OnAttackMontageEnded.BindUObject(this, &ANexusCharacter::AttackMontageEnded);

	GetCapsuleComponent()->InitCapsuleSize(35.0f, 90.0f);

	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.0f, 640.0f, 0.0f);
	Move->MaxWalkSpeed = JogSpeed;
	Move->JumpZVelocity = 620.0f;
	Move->AirControl = 0.35f;
	Move->BrakingDecelerationWalking = 2000.0f;
	Move->bCanWalkOffLedgesWhenCrouching = true;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = DefaultCameraDistance;
	CameraBoom->SocketOffset = FVector(0.0f, 45.0f, 65.0f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 12.0f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->SetFieldOfView(80.0f);

	LifeBar = CreateDefaultSubobject<UWidgetComponent>(TEXT("LifeBar"));
	LifeBar->SetupAttachment(RootComponent);

	Interaction = CreateDefaultSubobject<UNexusInteractionComponent>(TEXT("Interaction"));

	auto MakeGauntletLight = [this](const TCHAR* Name, FName Socket)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(Name);
		Light->SetupAttachment(GetMesh(), Socket);
		Light->SetCastShadows(false);
		Light->SetAttenuationRadius(180.0f);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(0.0f);
		Light->SetLightColor(FLinearColor(0.15f, 0.42f, 1.0f));
		return Light;
	};
	GauntletLightLeft = MakeGauntletLight(TEXT("GauntletLightLeft"), TEXT("hand_l"));
	GauntletLightRight = MakeGauntletLight(TEXT("GauntletLightRight"), TEXT("hand_r"));

	Tags.Add(FName("Player"));
}

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

void ANexusCharacter::BeginPlay()
{
	Super::BeginPlay();

	BaseMaxHP = MaxHP;
	ApplyDifficultyToHealth(/*bAtSpawn*/ true);
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		DifficultyHandle = GI->OnDifficultyChanged.AddUObject(this, &ANexusCharacter::HandleDifficultyChanged);
	}
	GetCharacterMovement()->MaxWalkSpeed = JogSpeed;
	CameraBoom->TargetArmLength = DefaultCameraDistance;

	// The HUD shows player health; keep the template's overhead widget hidden
	LifeBarWidget = Cast<UCombatLifeBar>(LifeBar->GetUserWidgetObject());
	LifeBar->SetHiddenInGame(true);

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		if (Data->HeroMesh)
		{
			GetMesh()->SetSkeletalMeshAsset(Data->HeroMesh);
		}
		NexusVisuals::ApplyBodyMaterials(GetMesh(), Data->HeroBodyMaterials);
		NexusVisuals::AttachPieces(GetMesh(), Data->HeroArmor, ArmorPieces);
	}
	FindSuitLights();

	SetGauntletGlow(2.0f);
	BroadcastHealth();
}

void ANexusCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RespawnTimer);
		World->GetTimerManager().ClearTimer(InvulnerabilityTimer);
		World->GetTimerManager().ClearTimer(DodgeRootMotionTimer);
	}
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->OnDifficultyChanged.Remove(DifficultyHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void ANexusCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateSuitLights(DeltaSeconds);

	if (bIsDead)
	{
		return;
	}

	// Out-of-combat regeneration
	const float Now = GetWorld()->GetTimeSeconds();
	const FNexusDifficultyTuning& Difficulty = NexusDifficulty::CurrentTuning(this);
	if (CurrentHP < MaxHP && Now - LastDamageTime > RegenDelay * Difficulty.RegenDelayScale)
	{
		CurrentHP = FMath::Min(MaxHP, CurrentHP + RegenRate * Difficulty.RegenRateScale * DeltaSeconds);
		BroadcastHealth();
	}

	// Gauntlet glow decays back to idle after strikes
	const float IdleGlow = 2.0f;
	if (GauntletGlow > IdleGlow)
	{
		SetGauntletGlow(FMath::FInterpTo(GauntletGlow, IdleGlow, DeltaSeconds, 6.0f));
	}

	// Sprint only while moving forward-ish on the ground
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const bool bCanSprint = bWantsSprint && !bIsAttacking && Move->IsMovingOnGround() && GetVelocity().Size2D() > 50.0f;
	Move->MaxWalkSpeed = bCanSprint ? SprintSpeed : JogSpeed;
}

void ANexusCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();
	if (ANexusPlayerController* PC = Cast<ANexusPlayerController>(GetController()))
	{
		PC->InitRespawnTransform(GetActorTransform());
	}
}

void ANexusCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	const UNexusInputSubsystem* Actions = UNexusInputSubsystem::Get(this);
	if (!Input || !Actions)
	{
		UE_LOG(LogNexus, Error, TEXT("NexusCharacter: Enhanced Input or input subsystem unavailable"));
		return;
	}

	Input->BindAction(Actions->MoveAction, ETriggerEvent::Triggered, this, &ANexusCharacter::Move);
	Input->BindAction(Actions->LookAction, ETriggerEvent::Triggered, this, &ANexusCharacter::Look);
	Input->BindAction(Actions->JumpAction, ETriggerEvent::Started, this, &ANexusCharacter::JumpPressed);
	Input->BindAction(Actions->JumpAction, ETriggerEvent::Completed, this, &ANexusCharacter::JumpReleased);
	Input->BindAction(Actions->SprintAction, ETriggerEvent::Started, this, &ANexusCharacter::SprintPressed);
	Input->BindAction(Actions->SprintAction, ETriggerEvent::Completed, this, &ANexusCharacter::SprintReleased);
	Input->BindAction(Actions->DodgeAction, ETriggerEvent::Started, this, &ANexusCharacter::DoDodge);
	Input->BindAction(Actions->InteractAction, ETriggerEvent::Started, this, &ANexusCharacter::DoInteract);
	Input->BindAction(Actions->AttackAction, ETriggerEvent::Started, this, &ANexusCharacter::DoComboAttackStart);
	Input->BindAction(Actions->HeavyAttackAction, ETriggerEvent::Started, this, &ANexusCharacter::DoChargedAttackStart);
	Input->BindAction(Actions->HeavyAttackAction, ETriggerEvent::Completed, this, &ANexusCharacter::DoChargedAttackEnd);
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

void ANexusCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D V = Value.Get<FVector2D>();
	DoMove(V.X, V.Y);
}

void ANexusCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D V = Value.Get<FVector2D>();
	DoLook(V.X, V.Y);
}

void ANexusCharacter::JumpPressed()
{
	bLandingJumpQueued = false;
	if (bInputLocked || bIsDead)
	{
		return;
	}
	if (GetCharacterMovement()->IsFalling() && !CanJumpWhileFalling())
	{
		JumpBufferedAt = GetWorld()->GetTimeSeconds();   // too early: OnMovementModeChanged jumps if the hero lands in time
		return;
	}
	Jump();
}

void ANexusCharacter::JumpReleased()
{
	if (bLandingJumpQueued)
	{
		bLandingJumpQueued = false;
		return;
	}
	StopJumping();
}

bool ANexusCharacter::IsWithinJumpWindow(double Now, double EventTime, float Window)
{
	return Window > 0.0f && Now >= EventTime && Now - EventTime <= Window;
}

bool ANexusCharacter::CanJumpWhileFalling() const
{
	return JumpCurrentCount == 0 && GetWorld() && IsWithinJumpWindow(GetWorld()->GetTimeSeconds(), WalkedOffEdgeAt, LedgeJumpGrace);
}

void ANexusCharacter::OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);   // resets the jump state on landing

	const UCharacterMovementComponent* Move = GetCharacterMovement();
	const UWorld* World = GetWorld();
	if (!Move || !World)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	const bool bWasOnGround = PrevMovementMode == MOVE_Walking || PrevMovementMode == MOVE_NavWalking;
	if (bWasOnGround && Move->IsFalling())
	{
		// Jumps and knockbacks leave the ground upwards, a dodge launches level: none of them earns the grace
		const bool bWalkedOff = Move->Velocity.Z <= 1.0 && !IsWithinJumpWindow(Now, LastDodgeTime, DodgeInvulnerabilityTime);
		WalkedOffEdgeAt = bWalkedOff ? Now : -100.0;
	}
	else if (PrevMovementMode == MOVE_Falling && Move->IsMovingOnGround())
	{
		const bool bBuffered = IsWithinJumpWindow(Now, JumpBufferedAt, JumpBufferTime);
		JumpBufferedAt = -100.0;
		if (bBuffered && !bInputLocked && !bIsDead)
		{
			bLandingJumpQueued = true;
			Jump();
		}
	}
}

void ANexusCharacter::SprintPressed() { SetSprinting(true); }
void ANexusCharacter::SprintReleased() { SetSprinting(false); }

void ANexusCharacter::SetSprinting(bool bSprint)
{
	bWantsSprint = bSprint;
}

void ANexusCharacter::SetInputLocked(bool bLocked)
{
	bInputLocked = bLocked;
	if (bLocked)
	{
		bWantsSprint = false;
		bIsChargingAttack = false;
	}
}

void ANexusCharacter::DoMove(float Right, float Forward)
{
	if (!GetController() || bInputLocked || bIsDead)
	{
		return;
	}
	const FRotator YawRotation(0.0f, GetController()->GetControlRotation().Yaw, 0.0f);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X), Forward);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y), Right);
}

void ANexusCharacter::DoLook(float Yaw, float Pitch)
{
	if (!GetController() || bInputLocked)
	{
		return;
	}
	const UNexusGameInstance* GI = UNexusGameInstance::Get(this);
	const FVector2D Look = UNexusGameInstance::ComputeLookInput(GI ? &GI->GetPlayerSettings() : nullptr, FVector2D(Yaw, Pitch));
	AddControllerYawInput(Look.X);
	AddControllerPitchInput(Look.Y);
}

void ANexusCharacter::DoInteract()
{
	if (!bInputLocked && !bIsDead && Interaction)
	{
		Interaction->TryInteract();
	}
}

void ANexusCharacter::DoDodge()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const float Now = GetWorld()->GetTimeSeconds();
	if (bInputLocked || bIsDead || !Move->IsMovingOnGround() || Now - LastDodgeTime < DodgeCooldown)
	{
		return;
	}
	LastDodgeTime = Now;

	// Dodge toward the movement input, or backwards when standing still
	FVector Direction = GetLastMovementInputVector().GetSafeNormal2D();
	const bool bBackstep = Direction.IsNearlyZero();
	if (bBackstep)
	{
		Direction = -GetActorForwardVector().GetSafeNormal2D();
	}
	else
	{
		SetActorRotation(Direction.Rotation());
	}

	// A dodge cancels attacks
	if (bIsAttacking)
	{
		if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
		{
			Anim->Montage_Stop(0.1f);
		}
		bIsAttacking = false;
	}

	LaunchCharacter(Direction * DodgeSpeed, true, false);

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		// The dash animation is a forward dash, so a standing backstep plays no animation
		if (!bBackstep && Data->DodgeAnimation)
		{
			// Its root motion drives the dash: scale it to the dodge's speed for the length of the animation
			SetAnimRootMotionTranslationScale(DodgeRootMotionScale);
			PlaySlotAnimation(Data->DodgeAnimation, 1.25f);
			GetWorld()->GetTimerManager().SetTimer(DodgeRootMotionTimer, this, &ANexusCharacter::RestoreRootMotionScale,
				Data->DodgeAnimation->GetPlayLength() / 1.25f + 0.05f, false);
		}
		NexusVisuals::PlayAt(this, Data->Dodge, GetActorLocation(), 0.8f);
	}

	bInvulnerable = true;
	GetWorld()->GetTimerManager().SetTimer(InvulnerabilityTimer, this, &ANexusCharacter::EndInvulnerability, DodgeInvulnerabilityTime, false);
}

void ANexusCharacter::RestoreRootMotionScale()
{
	GetWorld()->GetTimerManager().ClearTimer(DodgeRootMotionTimer);
	SetAnimRootMotionTranslationScale(1.0f);
}

void ANexusCharacter::EndInvulnerability()
{
	bInvulnerable = false;
}

void ANexusCharacter::PlaySlotAnimation(UAnimSequenceBase* Animation, float PlayRate)
{
	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || !Animation)
	{
		return;
	}
	// Play on the same slot the template attack montages use
	FName Slot = TEXT("DefaultSlot");
	if (ComboAttackMontage && ComboAttackMontage->SlotAnimTracks.Num() > 0)
	{
		Slot = ComboAttackMontage->SlotAnimTracks[0].SlotName;
	}
	Anim->PlaySlotAnimationAsDynamicMontage(Animation, Slot, 0.05f, 0.2f, PlayRate);
}

void ANexusCharacter::SetGauntletGlow(float Intensity)
{
	GauntletGlow = Intensity;
	GauntletLightLeft->SetIntensity(Intensity);
	GauntletLightRight->SetIntensity(Intensity);
}

// ---------------------------------------------------------------------------
// Melee (template logic)
// ---------------------------------------------------------------------------

void ANexusCharacter::DoComboAttackStart()
{
	if (bInputLocked || bIsDead)
	{
		return;
	}
	if (bIsAttacking)
	{
		CachedAttackInputTime = GetWorld()->GetTimeSeconds();
		return;
	}
	ComboAttack();
}

void ANexusCharacter::DoComboAttackEnd()
{
}

void ANexusCharacter::DoChargedAttackStart()
{
	if (bInputLocked || bIsDead)
	{
		return;
	}
	bIsChargingAttack = true;
	if (bIsAttacking)
	{
		if (!bHasLoopedChargedAttack)
		{
			bHasReleasedChargedAttack = false;
		}
		CachedAttackInputTime = GetWorld()->GetTimeSeconds();
		return;
	}
	ChargedAttack();
}

void ANexusCharacter::DoChargedAttackEnd()
{
	bIsChargingAttack = false;
	if (bHasLoopedChargedAttack && !bHasReleasedChargedAttack)
	{
		bHasReleasedChargedAttack = true;
		LoopOrResolveChargedAttack();
	}
}

void ANexusCharacter::ComboAttack()
{
	RestoreRootMotionScale();   // an attack right after a dash keeps its own root motion
	bIsAttacking = true;
	ComboCount = 0;
	NotifyEnemiesOfIncomingAttack();
	SetGauntletGlow(30.0f);

	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance(); Anim && ComboAttackMontage)
	{
		if (Anim->Montage_Play(ComboAttackMontage, 1.0f, EMontagePlayReturnType::MontageLength, 0.0f, true) > 0.0f)
		{
			Anim->Montage_SetEndDelegate(OnAttackMontageEnded, ComboAttackMontage);
			if (const UNexusGameData* Data = UNexusGameData::Get())
			{
				NexusVisuals::PlayAt(this, Data->PunchSwing, GetActorLocation(), 0.6f, FMath::FRandRange(0.95f, 1.1f));
			}
			return;
		}
	}
	bIsAttacking = false;
}

void ANexusCharacter::ChargedAttack()
{
	RestoreRootMotionScale();   // an attack right after a dash keeps its own root motion
	bIsAttacking = true;
	bHasLoopedChargedAttack = false;
	bHasReleasedChargedAttack = false;
	NotifyEnemiesOfIncomingAttack();
	SetGauntletGlow(45.0f);

	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance(); Anim && ChargedAttackMontage)
	{
		if (Anim->Montage_Play(ChargedAttackMontage, 1.0f, EMontagePlayReturnType::MontageLength, 0.0f, true) > 0.0f)
		{
			Anim->Montage_SetEndDelegate(OnAttackMontageEnded, ChargedAttackMontage);
			return;
		}
	}
	bIsAttacking = false;
}

void ANexusCharacter::AttackMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	bIsAttacking = false;
	if (bIsDead || bInputLocked)
	{
		return;
	}
	if (GetWorld()->GetTimeSeconds() - CachedAttackInputTime <= AttackInputCacheTimeTolerance)
	{
		if (bIsChargingAttack)
		{
			ChargedAttack();
		}
		else
		{
			ComboAttack();
		}
	}
}

void ANexusCharacter::DoAttackTrace(FName DamageSourceBone)
{
	TArray<FHitResult> Hits;
	const FVector Start = GetMesh()->GetSocketLocation(DamageSourceBone);
	const FVector End = Start + GetActorForwardVector() * MeleeTraceDistance;

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(NexusPlayerMelee), false, this);

	SetGauntletGlow(60.0f);

	if (!GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, ObjectParams, FCollisionShape::MakeSphere(MeleeTraceRadius), QueryParams))
	{
		return;
	}

	TSet<AActor*> Damaged;
	for (const FHitResult& Hit : Hits)
	{
		AActor* Actor = Hit.GetActor();
		if (!Actor || Damaged.Contains(Actor))
		{
			continue;
		}
		if (ICombatDamageable* Damageable = Cast<ICombatDamageable>(Actor))
		{
			Damaged.Add(Actor);
			const FVector Impulse = (Hit.ImpactNormal * -MeleeKnockbackImpulse) + (FVector::UpVector * MeleeLaunchImpulse);
			const float Damage = MeleeDamage * NexusDifficulty::CurrentTuning(this).PlayerDamageScale;   // ADR-032
			Damageable->ApplyDamage(Damage, this, Hit.ImpactPoint, Impulse);
			DealtDamage(Damage, Hit.ImpactPoint);
		}
	}
}

void ANexusCharacter::CheckCombo()
{
	if (!bIsAttacking || bIsChargingAttack)
	{
		return;
	}
	if (GetWorld()->GetTimeSeconds() - CachedAttackInputTime <= ComboInputCacheTimeTolerance)
	{
		CachedAttackInputTime = 0.0f;
		++ComboCount;
		if (ComboCount < ComboSectionNames.Num())
		{
			NotifyEnemiesOfIncomingAttack();
			SetGauntletGlow(30.0f);
			if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
			{
				Anim->Montage_JumpToSection(ComboSectionNames[ComboCount], ComboAttackMontage);
			}
			if (const UNexusGameData* Data = UNexusGameData::Get())
			{
				NexusVisuals::PlayAt(this, Data->PunchSwing, GetActorLocation(), 0.6f, 1.0f + 0.08f * ComboCount);
			}
		}
	}
}

void ANexusCharacter::CheckChargedAttack()
{
	bHasLoopedChargedAttack = true;
	bHasReleasedChargedAttack = !bIsChargingAttack;
	LoopOrResolveChargedAttack();
}

void ANexusCharacter::LoopOrResolveChargedAttack()
{
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		Anim->Montage_JumpToSection(bHasReleasedChargedAttack ? ChargeAttackSection : ChargeLoopSection, ChargedAttackMontage);
	}
}

void ANexusCharacter::NotifyEnemiesOfIncomingAttack()
{
	TArray<FHitResult> Hits;
	const FVector Start = GetActorLocation();
	const FVector End = Start + GetActorForwardVector() * DangerTraceDistance;
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(NexusDangerTrace), false, this);

	if (GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, ObjectParams, FCollisionShape::MakeSphere(DangerTraceRadius), QueryParams))
	{
		for (const FHitResult& Hit : Hits)
		{
			if (ICombatDamageable* Damageable = Cast<ICombatDamageable>(Hit.GetActor()))
			{
				Damageable->NotifyDanger(GetActorLocation(), this);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// Damage
// ---------------------------------------------------------------------------

void ANexusCharacter::ApplyDamage(float Damage, AActor* DamageCauser, const FVector& DamageLocation, const FVector& DamageImpulse)
{
	FDamageEvent DamageEvent;
	const float Actual = TakeDamage(Damage, DamageEvent, nullptr, DamageCauser);
	if (Actual <= 0.0f)
	{
		return;
	}

	GetCharacterMovement()->AddImpulse(DamageImpulse, true);
	if (GetMesh()->IsSimulatingPhysics())
	{
		GetMesh()->AddImpulseAtLocation(DamageImpulse * GetMesh()->GetMass(), DamageLocation);
	}

	SuitFlickerRemaining = 0.3f;
	SuitFlickerClock = 0.0f;
	SuitSurgeRemaining = 0.0f;
	Rumble(bIsDead ? 1.0f : 0.6f, bIsDead ? 0.45f : 0.2f);

	if (const UNexusGameData* Data = UNexusGameData::Get())
	{
		NexusVisuals::Play2D(this, Data->PlayerHit, 0.8f);
		if (!bIsDead && Data->HitReactAnimations.Num() > 0)
		{
			const int32 Index = FMath::RandRange(0, Data->HitReactAnimations.Num() - 1);
			if (!bIsAttacking)
			{
				PlaySlotAnimation(Data->HitReactAnimations[Index], 1.2f);
			}
		}
	}

	ReceivedDamage(Actual, DamageLocation, DamageImpulse.GetSafeNormal());
}

float ANexusCharacter::TakeDamage(float Damage, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bIsDead || bGodMode || bInvulnerable || bInputLocked || Damage <= 0.0f)
	{
		return 0.0f;
	}

	CurrentHP = FMath::Max(0.0f, CurrentHP - Damage);
	LastDamageTime = GetWorld()->GetTimeSeconds();
	UE_LOG(LogNexus, Log, TEXT("Player took %.1f damage from %s (%.1f/%.1f)"), Damage, *GetNameSafe(DamageCauser), CurrentHP, MaxHP);
	BroadcastHealth();

	if (CurrentHP <= 0.0f)
	{
		HandleDeath();
	}
	else
	{
		bInvulnerable = true;
		GetWorld()->GetTimerManager().SetTimer(InvulnerabilityTimer, this, &ANexusCharacter::EndInvulnerability, HitInvulnerabilityTime, false);
	}
	return Damage;
}

void ANexusCharacter::HandleDeath()
{
	if (bIsDead)
	{
		return;
	}
	bIsDead = true;
	UE_LOG(LogNexus, Log, TEXT("Player died; respawning in %.1fs"), RespawnTime);

	GetCharacterMovement()->DisableMovement();
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);
	GetCameraBoom()->TargetArmLength = DeathCameraDistance;
	SetGauntletGlow(0.0f);

	OnPlayerDied.Broadcast();
	GetWorld()->GetTimerManager().SetTimer(RespawnTimer, this, &ANexusCharacter::RespawnCharacter, RespawnTime, false);
}

void ANexusCharacter::ApplyHealing(float Healing, AActor* Healer)
{
	if (!bIsDead)
	{
		const float Before = CurrentHP;
		CurrentHP = FMath::Min(MaxHP, CurrentHP + Healing);
		if (CurrentHP > Before)
		{
			// The suit takes the charge: this replaces a hit flicker that is still running
			SuitSurgeRemaining = HealSurgeDuration;
			SuitFlickerRemaining = 0.0f;
		}
		BroadcastHealth();
	}
}

void ANexusCharacter::NotifyDanger(const FVector& DangerLocation, AActor* DangerSource)
{
}

void ANexusCharacter::RespawnCharacter()
{
	// The player controller spawns a fresh character at the last checkpoint when this one is destroyed
	Destroy();
}

void ANexusCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (!bIsDead)
	{
		GetMesh()->SetPhysicsBlendWeight(0.0f);
	}
}

void ANexusCharacter::BroadcastHealth()
{
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
}

void ANexusCharacter::ApplyDifficultyToHealth(bool bAtSpawn)
{
	const float NewMax = FMath::Max(1.0f, FMath::RoundToFloat(BaseMaxHP * NexusDifficulty::CurrentTuning(this).PlayerMaxHPScale));
	if (bAtSpawn || MaxHP <= 0.0f)
	{
		CurrentHP = NewMax;
	}
	else if (!bIsDead)
	{
		CurrentHP = FMath::Clamp(CurrentHP / MaxHP * NewMax, 0.1f, NewMax);   // keep the same share of integrity
	}
	MaxHP = NewMax;
}

void ANexusCharacter::HandleDifficultyChanged(ENexusDifficulty Level)
{
	ApplyDifficultyToHealth(/*bAtSpawn*/ false);
	BroadcastHealth();
	UE_LOG(LogNexus, Log, TEXT("Hero integrity for %s: %.1f / %.0f"), *NexusDifficulty::Name(Level).ToString(), CurrentHP, MaxHP);
}

// ---------------------------------------------------------------------------
// Suit lights and rumble (cosmetic)
// ---------------------------------------------------------------------------

void ANexusCharacter::FindSuitLights()
{
	SuitLights.Reset();
	SuitLightBase.Reset();
	const UNexusGameData* Data = UNexusGameData::Get();
	const UMaterial* EnergyBase = Data && Data->EnergyMaterial ? Data->EnergyMaterial->GetBaseMaterial() : nullptr;
	USkeletalMeshComponent* Body = GetMesh();
	if (!EnergyBase || !Body)
	{
		return;
	}
	for (int32 Slot = 0; Slot < Body->GetNumMaterials(); ++Slot)
	{
		UMaterialInterface* Material = Body->GetMaterial(Slot);
		if (!Material || Material->GetBaseMaterial() != EnergyBase)
		{
			continue;
		}
		float Base = 6.0f;
		Material->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Intensity")), Base);
		if (UMaterialInstanceDynamic* Instance = Body->CreateDynamicMaterialInstance(Slot, Material))
		{
			SuitLights.Add(Instance);
			SuitLightBase.Add(Base);
		}
	}
	UE_LOG(LogNexus, Log, TEXT("Hero suit lights: %d energy slots"), SuitLights.Num());
}

float ANexusCharacter::ComputeSuitSurge(float Remaining, float Duration, float PeakScale)
{
	if (Remaining <= 0.0f || Duration <= 0.0f)
	{
		return 1.0f;
	}
	return 1.0f + (PeakScale - 1.0f) * FMath::Square(FMath::Min(1.0f, Remaining / Duration));
}

void ANexusCharacter::SetSuitLights(float Scale)
{
	SuitLightScale = Scale;
	for (int32 i = 0; i < SuitLights.Num(); ++i)
	{
		if (SuitLights[i])
		{
			SuitLights[i]->SetScalarParameterValue(TEXT("Intensity"), SuitLightBase[i] * Scale);
		}
	}
}

void ANexusCharacter::UpdateSuitLights(float DeltaSeconds)
{
	if (SuitLights.IsEmpty())
	{
		return;
	}
	if (bIsDead)
	{
		// Fade to a faint glow over 0.8 s, with the hit flicker still running on top at first
		if (SuitDeathFade > 0.08f || SuitFlickerRemaining > 0.0f)
		{
			SuitDeathFade = FMath::Max(0.08f, SuitDeathFade - DeltaSeconds / 0.8f);
			SuitFlickerRemaining = FMath::Max(0.0f, SuitFlickerRemaining - DeltaSeconds);
			SuitFlickerClock += DeltaSeconds;
			const bool bFlickerOff = SuitFlickerRemaining > 0.0f && FMath::Fmod(SuitFlickerClock, 0.1f) < 0.045f;
			SetSuitLights(SuitDeathFade * (bFlickerOff ? 0.2f : 1.0f));
		}
		return;
	}
	if (SuitFlickerRemaining > 0.0f)
	{
		SuitFlickerRemaining -= DeltaSeconds;
		SuitFlickerClock += DeltaSeconds;
		// Irregular stutter: off for part of each 0.1 s, brighter in between, back to normal at the end
		const float Phase = FMath::Fmod(SuitFlickerClock, 0.1f) / 0.1f;
		const float Scale = SuitFlickerRemaining <= 0.0f ? 1.0f : (Phase < 0.45f ? 0.12f : 1.35f);
		SetSuitLights(Scale);
	}
	else if (SuitSurgeRemaining > 0.0f)
	{
		SetSuitLights(ComputeSuitSurge(SuitSurgeRemaining, HealSurgeDuration, HealSurgeScale));
		SuitSurgeRemaining -= DeltaSeconds;
		if (SuitSurgeRemaining <= 0.0f)
		{
			SetSuitLights(1.0f);
		}
	}
	else if (SuitLightScale != 1.0f)
	{
		SetSuitLights(1.0f);   // a heal with the surge switched off cut a flicker short
	}
}

void ANexusCharacter::Rumble(float Intensity, float Duration) const
{
	UNexusGameInstance::PlayRumble(Cast<APlayerController>(GetController()), Intensity, Duration, true, true, true, true);
}
