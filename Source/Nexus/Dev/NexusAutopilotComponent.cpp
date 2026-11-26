// NEXUS: Beyond the Future

#include "NexusAutopilotComponent.h"
#include "NexusCharacter.h"
#include "NexusInteractable.h"
#include "NexusInteractionComponent.h"
#include "NexusPowerNode.h"
#include "NexusInfoTerminal.h"
#include "NexusGateway.h"
#include "NexusObjectiveSubsystem.h"
#include "NexusEnemyCharacter.h"
#include "Nexus.h"
#include "EngineUtils.h"
#include "NexusWarmupComponent.h"
#include "NexusGameInstance.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "GameFramework/PlayerController.h"
#include "Blueprint/AIBlueprintHelperLibrary.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Navigation/PathFollowingComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"
#include "HAL/PlatformMisc.h"

UNexusAutopilotComponent::UNexusAutopilotComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
}

void UNexusAutopilotComponent::BeginPlay()
{
	Super::BeginPlay();

	const TCHAR* Cmd = FCommandLine::Get();
	bEnabled = FParse::Param(Cmd, TEXT("NexusAutopilot"));
	if (!bEnabled)
	{
		return;
	}
	bQuitWhenDone = FParse::Param(Cmd, TEXT("NexusAutopilotQuit"));
	FParse::Value(Cmd, TEXT("NexusAutopilotShots="), ShotInterval);
	ProcessSecondsAtBeginPlay = FPlatformTime::Seconds() - GStartTime;
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->Trace(FString::Printf(TEXT("autopilot enabled on %s"), *GetNameSafe(GetWorld())));
	}

	UE_LOG(LogNexus, Log, TEXT("NEXUS_AUTOPILOT: enabled (quit=%d, shots every %.1fs)"), bQuitWhenDone ? 1 : 0, ShotInterval);
	SetComponentTickEnabled(true);
}

void UNexusAutopilotComponent::BeginRun(int32 InStopAfterNodes)
{
	bEnabled = true;
	bQuitWhenDone = false;
	StopAfterNodes = InStopAfterNodes;
	Step = EStep::Starting;
	StepTime = TotalTime = 0.0f;
	Frames = 0;
	FirstTickTime = 0.0;
	PlanIndex = -1;
	Plan.Reset();
	bFighting = false;
	ProcessSecondsAtBeginPlay = FPlatformTime::Seconds() - GStartTime;
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->Trace(FString::Printf(TEXT("autopilot started by the UI flow on %s (stop after %d stations)"), *GetNameSafe(GetWorld()), StopAfterNodes));
	}
	UE_LOG(LogNexus, Log, TEXT("NEXUS_AUTOPILOT: started from code (stop after %d stations)"), StopAfterNodes);
	SetComponentTickEnabled(true);
}

ANexusCharacter* UNexusAutopilotComponent::GetHero() const
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	return PC ? Cast<ANexusCharacter>(PC->GetPawn()) : nullptr;
}

void UNexusAutopilotComponent::BuildPlan()
{
	UWorld* World = GetWorld();
	ANexusCharacter* Hero = GetHero();
	if (!World || !Hero)
	{
		return;
	}

	// Briefing terminal first
	for (TActorIterator<ANexusInfoTerminal> It(World); It; ++It)
	{
		if (It->bIsBriefing)
		{
			Plan.Add(*It);
			break;
		}
	}

	// Power nodes, greedy nearest-next from the start position
	TArray<AActor*> Nodes;
	for (TActorIterator<ANexusPowerNode> It(World); It; ++It)
	{
		Nodes.Add(*It);
	}
	FVector From = Hero->GetActorLocation();
	while (Nodes.Num() > 0)
	{
		int32 Best = 0;
		for (int32 i = 1; i < Nodes.Num(); ++i)
		{
			if (FVector::DistSquared(Nodes[i]->GetActorLocation(), From) < FVector::DistSquared(Nodes[Best]->GetActorLocation(), From))
			{
				Best = i;
			}
		}
		Plan.Add(Nodes[Best]);
		From = Nodes[Best]->GetActorLocation();
		Nodes.RemoveAt(Best);
	}

	for (TActorIterator<ANexusGateway> It(World); It; ++It)
	{
		Gateway = *It;
		break;
	}

	UE_LOG(LogNexus, Log, TEXT("NEXUS_AUTOPILOT: plan has %d interaction targets, gateway %s"), Plan.Num(), Gateway ? TEXT("found") : TEXT("MISSING"));
}

void UNexusAutopilotComponent::StartNextTarget()
{
	++PlanIndex;
	StepTime = 0.0f;
	RepathTimer = 0.0f;
	APlayerController* PC = Cast<APlayerController>(GetOwner());

	if (Plan.IsValidIndex(PlanIndex))
	{
		Step = EStep::MovingToTarget;
		if (INexusInteractable* Target = Cast<INexusInteractable>(Plan[PlanIndex]))
		{
			UAIBlueprintHelperLibrary::SimpleMoveToLocation(PC, Target->GetApproachLocation());
			// Diagnostics: is the target reachable on the NavMesh?
			if (const APawn* Pawn = PC ? PC->GetPawn() : nullptr)
			{
				if (UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(this, Pawn->GetActorLocation(), Target->GetApproachLocation()))
				{
					const FVector End = Path->PathPoints.Num() > 0 ? Path->PathPoints.Last() : FVector::ZeroVector;
					UE_LOG(LogNexus, Log, TEXT("NEXUS_AUTOPILOT: path to %s: valid=%d partial=%d points=%d end=%s"), *GetNameSafe(Plan[PlanIndex]),
						Path->IsValid() ? 1 : 0, Path->IsPartial() ? 1 : 0, Path->PathPoints.Num(), *End.ToCompactString());
				}
			}
		}
		UE_LOG(LogNexus, Log, TEXT("NEXUS_AUTOPILOT: [%.1fs] heading to %s"), TotalTime, *GetNameSafe(Plan[PlanIndex]));
	}
	else if (Gateway)
	{
		Step = EStep::MovingToGateway;
		UAIBlueprintHelperLibrary::SimpleMoveToLocation(PC, CastChecked<ANexusGateway>(Gateway)->GetEntryLocation());
		UE_LOG(LogNexus, Log, TEXT("NEXUS_AUTOPILOT: [%.1fs] heading to the gateway"), TotalTime);
	}
	else
	{
		Finish(false, TEXT("no gateway in level"));
	}
}

void UNexusAutopilotComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bEnabled || Step == EStep::Done)
	{
		return;
	}

	TotalTime += DeltaTime;
	++Frames;
	if (FirstTickTime <= 0.0)
	{
		FirstTickTime = FPlatformTime::Seconds();
	}
	StepTime += DeltaTime;

	if (ShotInterval > 0.0f)
	{
		ShotTimer += DeltaTime;
		if (ShotTimer >= ShotInterval)
		{
			ShotTimer = 0.0f;
			TakeScreenshot(TEXT("tour"));
		}
	}

	if (TotalTime > 900.0f)
	{
		Finish(false, TEXT("overall timeout (15 min)"));
		return;
	}

	APlayerController* PC = Cast<APlayerController>(GetOwner());
	ANexusCharacter* Hero = GetHero();

	// UI flow runs stop part-way, so the pause menu and restart are tested on a mission with progress in it
	if (StopAfterNodes > 0)
	{
		const UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this);
		if (Objectives && Objectives->GetActivatedCount() >= StopAfterNodes)
		{
			Step = EStep::Done;
			if (PC)
			{
				PC->StopMovement();
			}
			UE_LOG(LogNexus, Log, TEXT("NEXUS_AUTOPILOT: [%.1fs] holding after %d stations (UI flow)"), TotalTime, Objectives->GetActivatedCount());
			if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
			{
				GI->Trace(FString::Printf(TEXT("autopilot holding after %d stations"), Objectives->GetActivatedCount()));
			}
			return;
		}
	}

	// Fight back like a player: security units in melee reach are engaged with the real combo attack
	if (Hero && !Hero->IsDead() && (Step == EStep::MovingToTarget || Step == EStep::MovingToGateway || Step == EStep::Interacting))
	{
		ANexusEnemyCharacter* Threat = nullptr;
		float BestDist = 260.0f;
		for (TActorIterator<ANexusEnemyCharacter> It(GetWorld()); It; ++It)
		{
			if (It->IsDead())
			{
				continue;
			}
			const FVector Delta = It->GetActorLocation() - Hero->GetActorLocation();
			const float Dist = Delta.Size2D();
			if (Dist < BestDist && FMath::Abs(Delta.Z) < 200.0f)
			{
				BestDist = Dist;
				Threat = *It;
			}
		}
		if (Threat)
		{
			if (!bFighting)
			{
				UE_LOG(LogNexus, Log, TEXT("NEXUS_AUTOPILOT: [%.1fs] engaging %s"), TotalTime, *Threat->GetName());
			}
			bFighting = true;
			PC->StopMovement();
			const FRotator Face = (Threat->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D().Rotation();
			Hero->SetActorRotation(Face);
			PC->SetControlRotation(Face);
			Hero->DoComboAttackStart();
			return;
		}
		if (bFighting)
		{
			bFighting = false;
			RepathTimer = 10.0f; // resume the route immediately
			if (Step == EStep::Interacting)
			{
				StepTime = 0.0f;
			}
		}
	}

	switch (Step)
	{
	case EStep::Starting:
		if (Hero && StepTime > 2.0f)
		{
			Hero->SetGodMode(true);
			BuildPlan();
			// Frame-time evidence for the whole run (summary is written by stopfpschart in Finish)
			if (PC)
			{
				PC->ConsoleCommand(TEXT("startfpschart"), false);
			}
			StartNextTarget();
		}
		break;

	case EStep::MovingToTarget:
	{
		AActor* TargetActor = Plan[PlanIndex];
		INexusInteractable* Target = Cast<INexusInteractable>(TargetActor);
		if (!Hero || !Target)
		{
			if (StepTime > 10.0f) { Finish(false, TEXT("hero or target missing")); }
			break; // hero may be respawning
		}
		Hero->SetGodMode(true);

		const float Dist = FVector::Dist2D(Hero->GetActorLocation(), Target->GetApproachLocation());
		if (Dist < 110.0f)
		{
			PC->StopMovement();
			Step = EStep::Interacting;
			StepTime = 0.0f;
			InteractAttemptTimer = 0.0f;
			break;
		}
		RepathTimer += DeltaTime;
		if (RepathTimer > 3.0f)
		{
			RepathTimer = 0.0f;
			UAIBlueprintHelperLibrary::SimpleMoveToLocation(PC, Target->GetApproachLocation());
			if (StepTime > 20.0f)
			{
				// Stuck diagnostics
				const UCharacterMovementComponent* Move = Hero->GetCharacterMovement();
				const UAnimInstance* Anim = Hero->GetMesh() ? Hero->GetMesh()->GetAnimInstance() : nullptr;
				const UPathFollowingComponent* Follow = PC->FindComponentByClass<UPathFollowingComponent>();
				UE_LOG(LogNexus, Warning, TEXT("NEXUS_AUTOPILOT: slow progress to %s: hero %s vel %s mode %d montage %d rootmotion %d follow %d"),
					*TargetActor->GetName(), *Hero->GetActorLocation().ToCompactString(), *Hero->GetVelocity().ToCompactString(),
					Move ? static_cast<int32>(Move->MovementMode.GetValue()) : -1, Anim && Anim->IsAnyMontagePlaying() ? 1 : 0,
					Hero->IsPlayingRootMotion() ? 1 : 0, Follow ? static_cast<int32>(Follow->GetStatus()) : -1);
			}
		}
		if (StepTime > 150.0f)
		{
			Finish(false, FString::Printf(TEXT("could not reach %s (%.0f cm away; hero at %s, approach %s)"), *TargetActor->GetName(), Dist,
				*Hero->GetActorLocation().ToCompactString(), *Target->GetApproachLocation().ToCompactString()));
		}
		break;
	}

	case EStep::Interacting:
	{
		AActor* TargetActor = Plan[PlanIndex];
		INexusInteractable* Target = Cast<INexusInteractable>(TargetActor);
		if (!Hero || !Target)
		{
			break;
		}
		// Face the focus point like a player would
		const FVector ToFocus = (Target->GetInteractionFocusPoint() - Hero->GetActorLocation()).GetSafeNormal2D();
		Hero->SetActorRotation(ToFocus.Rotation());
		PC->SetControlRotation(ToFocus.Rotation());

		InteractAttemptTimer += DeltaTime;
		if (InteractAttemptTimer > 0.4f)
		{
			InteractAttemptTimer = 0.0f;
			UNexusInteractionComponent* Interaction = Hero->GetInteraction();
			Interaction->RefreshFocus();
			if (Interaction->GetFocusedActor() == TargetActor && Interaction->TryInteract())
			{
				UE_LOG(LogNexus, Log, TEXT("NEXUS_AUTOPILOT: [%.1fs] interacted with %s"), TotalTime, *TargetActor->GetName());
				TakeScreenshot(TEXT("interact"));
				StartNextTarget();
				break;
			}
		}
		if (StepTime > 8.0f)
		{
			Finish(false, FString::Printf(TEXT("could not interact with %s (focus: %s, hero at %s, approach %s, focus point %s)"),
				*TargetActor->GetName(), *GetNameSafe(Hero->GetInteraction()->GetFocusedActor()),
				*Hero->GetActorLocation().ToCompactString(), *Target->GetApproachLocation().ToCompactString(),
				*Target->GetInteractionFocusPoint().ToCompactString()));
		}
		break;
	}

	case EStep::MovingToGateway:
	{
		ANexusGateway* Gate = Cast<ANexusGateway>(Gateway);
		if (!Hero || !Gate)
		{
			break;
		}
		Hero->SetGodMode(true);
		if (Gate->GetState() == ENexusGatewayState::Ending)
		{
			Step = EStep::WaitingForEnding;
			StepTime = 0.0f;
			TakeScreenshot(TEXT("ending"));
			break;
		}
		RepathTimer += DeltaTime;
		if (RepathTimer > 3.0f)
		{
			RepathTimer = 0.0f;
			if (Gate->GetState() == ENexusGatewayState::Open)
			{
				UAIBlueprintHelperLibrary::SimpleMoveToLocation(PC, Gate->GetEntryLocation());
			}
		}
		if (StepTime > 180.0f)
		{
			const UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this);
			Finish(false, FString::Printf(TEXT("did not enter gateway (state %d, nodes %d/%d)"), static_cast<int32>(Gate->GetState()),
				Objectives ? Objectives->GetActivatedCount() : -1, Objectives ? Objectives->GetTotalCount() : -1));
		}
		break;
	}

	case EStep::WaitingForEnding:
		if (StepTime > 30.0f)
		{
			Finish(false, TEXT("ending started but end screen never appeared"));
		}
		break;

	default:
		break;
	}
}

void UNexusAutopilotComponent::NotifyEndScreenShown(const FNexusMissionStats& Stats)
{
	if (!bEnabled || Step == EStep::Done)
	{
		return;
	}
	// The end screen fades in over 1.2 s; capture it once it is legible (the quit timer in Finish waits for this)
	FTimerHandle ShotHandle;
	GetWorld()->GetTimerManager().SetTimer(ShotHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		TakeScreenshot(TEXT("endscreen"));
	}), 1.5f, false);
	const bool bAllNodes = Stats.NodesTotal > 0 && Stats.NodesActivated == Stats.NodesTotal;
	Finish(bAllNodes, FString::Printf(TEXT("end screen shown; nodes %d/%d, logs %d/%d, mission time %.1fs"),
		Stats.NodesActivated, Stats.NodesTotal, Stats.LogsFound, Stats.LogsTotal, Stats.ElapsedSeconds));
}

void UNexusAutopilotComponent::Finish(bool bPass, const FString& Reason)
{
	Step = EStep::Done;
	if (APlayerController* PC = Cast<APlayerController>(GetOwner()))
	{
		PC->ConsoleCommand(TEXT("stopfpschart"), false);
	}
	UE_LOG(LogNexus, Display, TEXT("NEXUS_AUTOPILOT RESULT: %s after %.1fs - %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), TotalTime, *Reason);

	// The same verdict as a file, because Shipping builds write no log
	const UNexusWarmupComponent* Warmup = GetOwner() ? GetOwner()->FindComponentByClass<UNexusWarmupComponent>() : nullptr;
	const double RealSeconds = FirstTickTime > 0.0 ? FPlatformTime::Seconds() - FirstTickTime : 0.0;
	const FString Report = FString::Printf(TEXT(
		"result=%s\nreason=%s\nbuild=%s\nprocess_seconds_at_level_begin_play=%.1f\nwarmup_seconds=%.1f\nwarmup_peak_pipeline_requests=%u\n"
		"warmup_timed_out=%d\nprocess_seconds_at_first_autopilot_tick=%.1f\nmission_game_seconds=%.1f\nrun_real_seconds=%.1f\nframes=%d\naverage_fps=%.2f\n"),
		bPass ? TEXT("PASS") : TEXT("FAIL"), *Reason, LexToString(FApp::GetBuildConfiguration()), ProcessSecondsAtBeginPlay,
		Warmup ? Warmup->GetWarmupSeconds() : 0.0f, Warmup ? Warmup->GetPeakRequests() : 0u, Warmup && Warmup->TimedOut() ? 1 : 0,
		FirstTickTime > 0.0 ? FirstTickTime - GStartTime : 0.0, TotalTime, RealSeconds, Frames, RealSeconds > 0.0 ? Frames / RealSeconds : 0.0);
	const FString ReportPath = FPaths::ProjectSavedDir() / TEXT("Autopilot/AutopilotResult.txt");
	FFileHelper::SaveStringToFile(Report, *ReportPath);
	UE_LOG(LogNexus, Display, TEXT("NEXUS_AUTOPILOT report written to %s"), *ReportPath);
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->Trace(FString::Printf(TEXT("autopilot %s: %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), *Reason));
	}
	if (bQuitWhenDone)
	{
		FTimerHandle Handle;
		GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, bPass]()
		{
			FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
		}), 3.0f, false);
	}
}

void UNexusAutopilotComponent::TakeScreenshot(const TCHAR* Tag)
{
	if (ShotInterval <= 0.0f)
	{
		return;
	}
	const FString Name = FString::Printf(TEXT("Autopilot_%03d_%s.png"), ShotIndex++, Tag);
	FScreenshotRequest::RequestScreenshot(Name, true, false);
}
