// NEXUS: Beyond the Future

#include "NexusAutopilotComponent.h"
#include "NexusPhotoDirector.h"
#include "NexusSecurityDrone.h"
#include "NexusSecurityAIController.h"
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
#include "NexusPlayerController.h"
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
	bCinematic = FParse::Param(Cmd, TEXT("NexusAutopilotCinematic"));
	bCampaign = FParse::Param(Cmd, TEXT("NexusAutopilotCampaign"));
	FParse::Value(Cmd, TEXT("NexusAutopilotQuitDelay="), QuitDelay);
	FString PhotoSize;
	if (FParse::Value(Cmd, TEXT("NexusPhotos="), PhotoSize) && GetOwner())
	{
		Photos = NewObject<UNexusPhotoDirector>(GetOwner(), TEXT("Photos"));
		Photos->SetSize(PhotoSize);
		Photos->RegisterComponent();
	}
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
			if (Photos && !Engaged.Contains(Threat->GetFName()))
			{
				Photos->Request(FString::Printf(TEXT("fight_%s"), *Threat->GetName()), Threat, UNexusPhotoDirector::EFraming::Pair, 0.35f);
			}
			Engaged.Add(Threat->GetFName());
			bFighting = true;
			PC->StopMovement();
			const FRotator Face = (Threat->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D().Rotation();
			TurnHero(Hero, Face, DeltaTime);
			AimCamera(PC, FRotator(bCinematic ? -10.0f : 0.0f, Face.Yaw, 0.0f), DeltaTime, 5.0f);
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
			if (Photos)
			{
				Photos->Request(TEXT("arrival"), nullptr, UNexusPhotoDirector::EFraming::OverShoulder, 0.2f);
			}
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
		WatchForPhotos(Hero);
		if (bCinematic && Hero->GetVelocity().Size2D() > 100.0f)
		{
			AimCamera(PC, FRotator(-10.0f, Hero->GetVelocity().Rotation().Yaw, 0.0f), DeltaTime, 2.2f);
		}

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
		TurnHero(Hero, ToFocus.Rotation(), DeltaTime);
		AimCamera(PC, FRotator(bCinematic ? -14.0f : 0.0f, ToFocus.Rotation().Yaw, 0.0f), DeltaTime, 4.0f);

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
				if (Photos)
				{
					// Stations power up for 1.6 s; the photo waits for the finished, glowing state
					const bool bStation = TargetActor->IsA<ANexusPowerNode>();
					Photos->Request(FString::Printf(TEXT("%s_%s"), bStation ? TEXT("station") : TEXT("terminal"), *TargetActor->GetName()), TargetActor,
						UNexusPhotoDirector::EFraming::Shoulder, bStation ? 1.8f : 0.6f);
					// Stay until the photo is taken; walking on at once left the station out of most photos
					Step = EStep::Holding;
					StepTime = 0.0f;
					HoldTime = bStation ? 2.1f : 0.9f;
					break;
				}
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

	case EStep::Holding:
		if (StepTime > HoldTime)
		{
			StartNextTarget();
		}
		break;

	case EStep::MovingToGateway:
	{
		ANexusGateway* Gate = Cast<ANexusGateway>(Gateway);
		if (!Hero || !Gate)
		{
			break;
		}
		Hero->SetGodMode(true);
		WatchForPhotos(Hero);
		if (bCinematic && Hero->GetVelocity().Size2D() > 100.0f)
		{
			AimCamera(PC, FRotator(-8.0f, Hero->GetVelocity().Rotation().Yaw, 0.0f), DeltaTime, 2.2f);
		}
		if (Photos && Gate->GetState() == ENexusGatewayState::Open && FVector::Dist2D(Hero->GetActorLocation(), Gate->GetEntryLocation()) < 1800.0f)
		{
			Photos->Request(TEXT("gateway_open"), Gate, UNexusPhotoDirector::EFraming::Gateway, 0.0f);
		}
		if (Gate->GetState() == ENexusGatewayState::Ending)
		{
			Step = EStep::WaitingForEnding;
			StepTime = 0.0f;
			TakeScreenshot(TEXT("ending"));
			if (Photos)
			{
				// After the gateway's 1.2 s camera blend, so the photo shows the ending's own camera
				Photos->Request(TEXT("ending"), Gate, UNexusPhotoDirector::EFraming::Gateway, 1.6f);
			}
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

void UNexusAutopilotComponent::NotifyEndScreenShown(const FNexusLevelResult& Result)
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

	const FNexusMissionStats& Stats = Result.Stats;
	const bool bAllNodes = Stats.NodesTotal > 0 && Stats.NodesActivated == Stats.NodesTotal;
	const FString LevelLine = FString::Printf(TEXT("level %d/%d %s: %s in %.1f s game time, nodes %d/%d, logs %d/%d, %.2f fps"),
		Result.LevelIndex + 1, Result.LevelCount, *GetNameSafe(GetWorld()), bAllNodes ? TEXT("PASS") : TEXT("FAIL"), Stats.ElapsedSeconds,
		Stats.NodesActivated, Stats.NodesTotal, Stats.LogsFound, Stats.LogsTotal, AverageFps());

	if (bCampaign && !Result.bFinal && bAllNodes && StopAfterNodes <= 0)
	{
		// Campaign run: keep this level's verdict and go on through NEXT SECTOR, the button a player would press
		Step = EStep::Done;
		UE_LOG(LogNexus, Display, TEXT("NEXUS_AUTOPILOT LEVEL: %s"), *LevelLine);
		if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
		{
			GI->AutopilotLevelLines.Add(LevelLine);
			GI->Trace(FString::Printf(TEXT("autopilot %s; pressing NEXT SECTOR"), *LevelLine));
		}
		WriteReport(TEXT("LEVEL_PASS"), LevelLine, FString::Printf(TEXT("AutopilotResult_Level%d.txt"), Result.LevelIndex + 1));
		const int32 NextLevel = Result.LevelIndex + 2;
		FTimerHandle NextHandle;
		GetWorld()->GetTimerManager().SetTimer(NextHandle, FTimerDelegate::CreateWeakLambda(this, [this, NextLevel]()
		{
			ANexusPlayerController* PC = Cast<ANexusPlayerController>(GetOwner());
			if (!PC || !PC->PressEndScreenPrimary())
			{
				Finish(false, TEXT("campaign: NEXT SECTOR could not be pressed"));
				return;
			}
			// The map load replaces this world and its timers; if this one still fires, the next sector never opened
			// (code review: a failed travel fell back to the menu and the run replayed sector 1 forever)
			FTimerHandle WatchHandle;
			GetWorld()->GetTimerManager().SetTimer(WatchHandle, FTimerDelegate::CreateWeakLambda(this, [this, NextLevel]()
			{
				Finish(false, FString::Printf(TEXT("campaign: NEXT SECTOR did not open level %d within 120 s"), NextLevel));
			}), 120.0f, false);
		}), 3.0f, false);
		return;
	}

	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->AutopilotLevelLines.Add(LevelLine);
	}
	if (bCampaign)
	{
		const FNexusMissionStats& T = Result.RunTotals;
		const bool bRunAllNodes = T.NodesTotal > 0 && T.NodesActivated == T.NodesTotal;
		Finish(bAllNodes && bRunAllNodes && Result.bFinal, FString::Printf(TEXT("campaign end screen shown after %d levels; run nodes %d/%d, logs %d/%d, run time %.1fs%s"),
			Result.LevelsPlayed, T.NodesActivated, T.NodesTotal, T.LogsFound, T.LogsTotal, T.ElapsedSeconds,
			Result.bFinal ? TEXT("") : TEXT(" (stopped before the last level)")));
		return;
	}
	Finish(bAllNodes, FString::Printf(TEXT("end screen shown; nodes %d/%d, logs %d/%d, mission time %.1fs"),
		Stats.NodesActivated, Stats.NodesTotal, Stats.LogsFound, Stats.LogsTotal, Stats.ElapsedSeconds));
}

double UNexusAutopilotComponent::AverageFps() const
{
	const double RealSeconds = FirstTickTime > 0.0 ? FPlatformTime::Seconds() - FirstTickTime : 0.0;
	return RealSeconds > 0.0 ? Frames / RealSeconds : 0.0;
}

void UNexusAutopilotComponent::WriteReport(const TCHAR* Verdict, const FString& Reason, const FString& FileName) const
{
	// The verdict as a file, because Shipping builds write no log
	const UNexusWarmupComponent* Warmup = GetOwner() ? GetOwner()->FindComponentByClass<UNexusWarmupComponent>() : nullptr;
	const double RealSeconds = FirstTickTime > 0.0 ? FPlatformTime::Seconds() - FirstTickTime : 0.0;
	FString Report = FString::Printf(TEXT(
		"result=%s\nreason=%s\nbuild=%s\nmap=%s\nprocess_seconds_at_level_begin_play=%.1f\nwarmup_seconds=%.1f\nwarmup_peak_pipeline_requests=%u\n"
		"warmup_timed_out=%d\nprocess_seconds_at_first_autopilot_tick=%.1f\nmission_game_seconds=%.1f\nrun_real_seconds=%.1f\nframes=%d\naverage_fps=%.2f\n"),
		Verdict, *Reason, LexToString(FApp::GetBuildConfiguration()), *GetNameSafe(GetWorld()), ProcessSecondsAtBeginPlay,
		Warmup ? Warmup->GetWarmupSeconds() : 0.0f, Warmup ? Warmup->GetPeakRequests() : 0u, Warmup && Warmup->TimedOut() ? 1 : 0,
		FirstTickTime > 0.0 ? FirstTickTime - GStartTime : 0.0, TotalTime, RealSeconds, Frames, RealSeconds > 0.0 ? Frames / RealSeconds : 0.0);
	if (const UNexusGameInstance* GI = UNexusGameInstance::Get(this); GI && bCampaign)
	{
		for (int32 i = 0; i < GI->AutopilotLevelLines.Num(); ++i)
		{
			Report += FString::Printf(TEXT("campaign_level_%d=%s\n"), i + 1, *GI->AutopilotLevelLines[i]);
		}
	}
	const FString ReportPath = FPaths::ProjectSavedDir() / TEXT("Autopilot") / FileName;
	FFileHelper::SaveStringToFile(Report, *ReportPath);
	UE_LOG(LogNexus, Display, TEXT("NEXUS_AUTOPILOT report written to %s"), *ReportPath);
}

void UNexusAutopilotComponent::Finish(bool bPass, const FString& Reason)
{
	Step = EStep::Done;
	if (APlayerController* PC = Cast<APlayerController>(GetOwner()))
	{
		PC->ConsoleCommand(TEXT("stopfpschart"), false);
	}
	UE_LOG(LogNexus, Display, TEXT("NEXUS_AUTOPILOT RESULT: %s after %.1fs - %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), TotalTime, *Reason);

	WriteReport(bPass ? TEXT("PASS") : TEXT("FAIL"), Reason, TEXT("AutopilotResult.txt"));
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
		}), FMath::Max(QuitDelay, 2.0f), false);
	}
}

void UNexusAutopilotComponent::TakeScreenshot(const TCHAR* Tag)
{
	if (ShotInterval <= 0.0f)
	{
		return;
	}
	const UNexusGameInstance* GI = UNexusGameInstance::Get(this);
	const int32 Level = GI && GI->GetCurrentLevelIndex() != INDEX_NONE ? GI->GetCurrentLevelIndex() + 1 : 0;
	const FString Name = FString::Printf(TEXT("Autopilot_L%d_%03d_%s.png"), Level, ShotIndex++, Tag);
	FScreenshotRequest::RequestScreenshot(Name, true, false);
}

void UNexusAutopilotComponent::AimCamera(APlayerController* PC, const FRotator& Desired, float DeltaTime, float Speed)
{
	if (!PC)
	{
		return;
	}
	if (!bCinematic)
	{
		PC->SetControlRotation(Desired);
		return;
	}
	PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Desired, DeltaTime, Speed));
}

void UNexusAutopilotComponent::TurnHero(ANexusCharacter* Hero, const FRotator& Desired, float DeltaTime)
{
	if (!Hero)
	{
		return;
	}
	Hero->SetActorRotation(bCinematic ? FMath::RInterpTo(Hero->GetActorRotation(), Desired, DeltaTime, 10.0f) : Desired);
}

void UNexusAutopilotComponent::WatchForPhotos(ANexusCharacter* Hero)
{
	if (!Photos || !Hero)
	{
		return;
	}
	// A drone charging its laser at the player, half-way through the charge: the aim line is visible
	for (TActorIterator<ANexusSecurityDrone> It(GetWorld()); It; ++It)
	{
		const ANexusSecurityAIController* AI = Cast<ANexusSecurityAIController>(It->GetController());
		if (AI && AI->GetAIState() == ENexusAIState::Attack && FVector::Dist(It->GetActorLocation(), Hero->GetActorLocation()) < 1500.0f)
		{
			Photos->Request(FString::Printf(TEXT("drone_laser_%s"), *It->GetName()), *It, UNexusPhotoDirector::EFraming::Shoulder, 0.55f);
		}
	}
}
