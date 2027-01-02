// NEXUS: Beyond the Future

#include "NexusGameplayQASubsystem.h"
#include "NexusCharacter.h"
#include "NexusPlayerController.h"
#include "NexusHUDWidget.h"
#include "NexusInteractionComponent.h"
#include "NexusInteractable.h"
#include "NexusPowerNode.h"
#include "NexusInfoTerminal.h"
#include "NexusHealthPickup.h"
#include "NexusObjectiveSubsystem.h"
#include "NexusWarmupComponent.h"
#include "NexusGameMode.h"
#include "NexusGameInstance.h"
#include "NexusEnemyCharacter.h"
#include "NexusSecurityDrone.h"
#include "NexusSecurityAIController.h"
#include "NexusAIStateLogic.h"
#include "NexusPatrolRoute.h"
#include "Nexus.h"
#include "NexusSyntheticInput.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Containers/Ticker.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NavigationSystem.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Sight.h"
#include "UnrealClient.h"
#include "Widgets/SViewport.h"

namespace
{
	const TCHAR* StateName(ENexusAIState State)
	{
		return NexusAIStateName(State);
	}

	FString JoinProblems(const TArray<FString>& Problems)
	{
		return Problems.Num() > 0 ? TEXT(", PROBLEM: ") + FString::Join(Problems, TEXT("; ")) : FString();
	}
}

// ---------------------------------------------------------------------------
// Lifetime
// ---------------------------------------------------------------------------

bool UNexusGameplayQASubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	if (!World || !World->IsGameWorld() || !Super::ShouldCreateSubsystem(Outer))
	{
		return false;
	}
	FString Flow;
	return FParse::Param(FCommandLine::Get(), TEXT("NexusGameplayQA"))
		|| (FParse::Value(FCommandLine::Get(), TEXT("NexusUIFlow="), Flow) && Flow == TEXT("gameplay"));
}

void UNexusGameplayQASubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// Standalone runs start on their own in the district; the UI flow starts them itself after pressing START MISSION
	if (FParse::Param(FCommandLine::Get(), TEXT("NexusGameplayQA")) && InWorld.GetAuthGameMode<ANexusGameMode>())
	{
		Begin(FParse::Param(FCommandLine::Get(), TEXT("NexusGameplayQAQuit")));
	}
}

void UNexusGameplayQASubsystem::Deinitialize()
{
	if (bRunning && !bFinished)
	{
		bFinished = true;
		++Failures;
		Record(TEXT("FAIL  the world closed before the checks finished"));
		WriteResult(TEXT("FAIL"));
	}
	ClearBlockers();
	Super::Deinitialize();
}

TStatId UNexusGameplayQASubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UNexusGameplayQASubsystem, STATGROUP_Tickables);
}

void UNexusGameplayQASubsystem::Begin(bool bInQuitWhenDone)
{
	if (bRunning)
	{
		return;
	}
	bQuitWhenDone = bInQuitWhenDone;
	bShots = FParse::Param(FCommandLine::Get(), TEXT("NexusGameplayQAShots"));
	ResultPath = FPaths::ProjectSavedDir() / TEXT("Autopilot/GameplayQAResult.txt");
	IFileManager::Get().Delete(*ResultPath, false, false, true);
	BuildSteps();
	bRunning = true;
	StartReal = FPlatformTime::Seconds();
	Record(FString::Printf(TEXT("START %d steps on %s"), Steps.Num(), *GetWorld()->GetMapName()));
}

FString UNexusGameplayQASubsystem::GetSummary() const
{
	return FString::Printf(TEXT("%s, %d/%d steps passed (%s)"), bFinished ? (HasPassed() ? TEXT("PASS") : TEXT("FAIL")) : TEXT("running"),
		Passed, Steps.Num(), *TallyText());
}

// ---------------------------------------------------------------------------
// Step runner (game time: AI timings are in game seconds)
// ---------------------------------------------------------------------------

UNexusGameplayQASubsystem::FStep& UNexusGameplayQASubsystem::Add(const FString& Test, const FString& Name, FProbe Action, FProbe Check, float Timeout, float Settle)
{
	FStep& Step = Steps.AddDefaulted_GetRef();
	Step.Test = Test;
	Step.Name = Name;
	Step.Action = MoveTemp(Action);
	Step.Check = MoveTemp(Check);
	Step.Timeout = Timeout;
	Step.Settle = Settle;
	return Step;
}

void UNexusGameplayQASubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bRunning || bFinished)
	{
		return;
	}
	Clock += DeltaTime;
	// Smoothed frame time: a duration measured between two observations is only accurate to about one frame, which
	// matters when other work on the PC slows the game to a few frames a second (2026-12-01: about 8 fps)
	AvgDelta = FMath::Lerp(AvgDelta, DeltaTime, 0.1f);
	if (Clock > 900.0f)
	{
		++Failures;
		Record(TEXT("FAIL  overall timeout (15 min of game time)"));
		Finish();
		return;
	}

	while (KeyQueue.Num() > 0 && KeyQueue[0].At <= Clock)
	{
		const FQueuedKey Key = KeyQueue[0];
		KeyQueue.RemoveAt(0);
		SendKey(Key.Key, Key.bDown);
	}

	UpdateMonitor();
	if (bTrackPatrols)
	{
		for (FPatrolTrack& Track : Tracks)
		{
			UpdateTrack(Track, DeltaTime);
		}
	}
	if (bTrackStall)
	{
		UpdateTrack(StallTrack, DeltaTime);
	}

	if (!Steps.IsValidIndex(StepIndex))
	{
		Finish();
		return;
	}
	FStep& Step = Steps[StepIndex];
	if (!bActed)
	{
		if (Elapsed() < Step.Settle)
		{
			return;
		}
		bActed = true;
		StepClock = Clock;
		bFailNow = false;
		ActionDetail.Reset();
		if (Step.Action && !Step.Action(ActionDetail))
		{
			Conclude(false, FString());
			return;
		}
	}

	FString Detail;
	if (!Step.Check || Step.Check(Detail))
	{
		Conclude(true, Detail);
		return;
	}
	if (bFailNow)
	{
		Conclude(false, Detail);
		return;
	}
	if (Elapsed() > Step.Timeout)
	{
		Conclude(false, FString::Printf(TEXT("%s (timed out after %.1f s)"), Detail.IsEmpty() ? TEXT("condition not met") : *Detail, Elapsed()));
	}
}

void UNexusGameplayQASubsystem::Conclude(bool bPass, const FString& Detail)
{
	const FStep& Step = Steps[StepIndex];
	FString Line = FString::Printf(TEXT("%s  %-5s %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), *Step.Test, *Step.Name);
	for (const FString& Part : { ActionDetail, Detail })
	{
		if (!Part.IsEmpty())
		{
			Line += TEXT(" | ") + Part;
		}
	}
	FIntPoint& Count = Tally.FindOrAdd(Step.Test);
	if (bPass)
	{
		++Passed;
		++Count.X;
		if (!Step.ShotOnPass.IsEmpty())
		{
			Shot(Step.ShotOnPass);
		}
	}
	else
	{
		++Failures;
		++Count.Y;
		Shot(FString::Printf(TEXT("QA_FAIL_%02d.png"), StepIndex));
	}
	Record(Line);

	const bool bStop = !bPass && Step.bFatal;
	++StepIndex;
	bActed = false;
	bFailNow = false;
	StepClock = Clock;
	if (bStop || !Steps.IsValidIndex(StepIndex))
	{
		Finish();
	}
}

void UNexusGameplayQASubsystem::Finish()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	bTrackPatrols = bTrackStall = false;
	ClearBlockers();
	for (const TWeakObjectPtr<ANexusEnemyCharacter>& Enemy : Enemies)
	{
		if (Enemy.IsValid())
		{
			SetSight(Enemy.Get(), true);
		}
	}
	SetHeroVisibleToAI(true);

	const bool bPass = HasPassed();
	Record(FString::Printf(TEXT("RESULT %s  %d/%d steps passed (%s), %.1f s of game time"), bPass ? TEXT("PASS") : TEXT("FAIL"), Passed, Steps.Num(), *TallyText(), Clock));
	WriteResult(bPass ? TEXT("PASS") : TEXT("FAIL"));
	if (bQuitWhenDone)
	{
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([bPass](float)
		{
			FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
			return false;
		}), 1.5f);
	}
}

// ---------------------------------------------------------------------------
// The checks
// ---------------------------------------------------------------------------

void UNexusGameplayQASubsystem::BuildSteps()
{
	// ---- Set-up --------------------------------------------------------------------------------------------------------
	Add(TEXT("setup"), TEXT("district ready: hero, HUD, 3 power stations, briefing terminal, 2 drones, 2 robots"), nullptr,
		[this](FString& Out) { return FindFixtures(Out); }, 90.0f, 1.0f).bFatal = true;

	// ---- T05 interaction prompt; T06/T07 with the real key ----------------------------------------------------------
	Add(TEXT("T05"), TEXT("station in reach, player facing away: no prompt"), [this](FString& Out)
	{
		const FVector A = Station->GetApproachLocation();
		const FVector F = Station->GetInteractionFocusPoint();
		return PlaceHero(A, (F - A).Rotation().Yaw + 180.0f, Out);
	}, NoPrompt());

	Add(TEXT("T05"), TEXT("turning to face the station: the prompt names it"), [this](FString& Out)
	{
		FaceHeroTo(Station->GetInteractionFocusPoint());
		return true;
	}, PromptIs([this]() -> const AActor* { return Station.Get(); }));

	Add(TEXT("T05"), TEXT("a wall between the player and the station: the prompt hides"), [this](FString& Out)
	{
		const FVector Eye = Hero()->GetActorLocation() + FVector(0.0f, 0.0f, 50.0f);
		const FVector F = Station->GetInteractionFocusPoint();
		const FVector Mid = Eye + (F - Eye) * 0.45f;
		SpawnBlocker(Mid, FVector(4.0f, 70.0f, 70.0f), FRotator(0.0f, (F - Eye).Rotation().Yaw, 0.0f));
		Out = FString::Printf(TEXT("thin wall %.0f cm in front of the player's eyes, across the line to the station"), FVector::Dist(Eye, Mid));
		return true;
	}, NoPrompt(0.25f)).ShotOnPass = TEXT("QA_T05_WallHidesPrompt.png");

	Add(TEXT("T05"), TEXT("wall removed: the prompt shows again"), [this](FString& Out)
	{
		ClearBlockers();
		return true;
	}, PromptIs([this]() -> const AActor* { return Station.Get(); }));

	Add(TEXT("T05"), TEXT("4 m back from the reach point, still facing the station: the prompt hides"), [this](FString& Out)
	{
		const FVector A = Station->GetApproachLocation();
		const FVector F = Station->GetInteractionFocusPoint();
		const FVector Back = A - (F - A).GetSafeNormal2D() * 400.0f;
		if (!PlaceHero(Back, (F - Back).Rotation().Yaw, Out))
		{
			return false;
		}
		Out += FString::Printf(TEXT(", %.0f cm from the station's focus point (reach %.0f cm)"), FVector::Dist2D(Hero()->GetActorLocation(), F),
			Hero()->GetInteraction()->InteractionRadius);
		return true;
	}, NoPrompt());

	Add(TEXT("T05"), TEXT("back at the reach point facing it: the prompt shows"), [this](FString& Out)
	{
		const FVector A = Station->GetApproachLocation();
		const FVector F = Station->GetInteractionFocusPoint();
		return PlaceHero(A, (F - A).Rotation().Yaw, Out);
	}, PromptIs([this]() -> const AActor* { return Station.Get(); })).ShotOnPass = TEXT("QA_T05_PromptShown.png");

	Add(TEXT("T06"), TEXT("E key through the game's input route activates the station: 0/3 -> 1/3, the prompt hides"), [this](FString& Out)
	{
		const UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this);
		CountBefore = Objectives ? Objectives->GetActivatedCount() : -1;
		PressKey(EKeys::E);
		Out = FString::Printf(TEXT("stations before: %d/%d"), CountBefore, Objectives ? Objectives->GetTotalCount() : -1);
		return CountBefore == 0;
	}, [this](FString& Out)
	{
		const UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this);
		const int32 Count = Objectives ? Objectives->GetActivatedCount() : -1;
		const ENexusPowerNodeState State = Station->GetState();
		Out = FString::Printf(TEXT("stations %d/%d, station %s, prompt \"%s\", key sent via %s"), Count, Objectives ? Objectives->GetTotalCount() : -1,
			State == ENexusPowerNodeState::Active ? TEXT("active") : (State == ENexusPowerNodeState::Activating ? TEXT("activating") : TEXT("inactive")),
			*PromptShown(), *InputRoute);
		return Count == CountBefore + 1 && State == ENexusPowerNodeState::Active && PromptShown().IsEmpty();
	}, 6.0f).ShotOnPass = TEXT("QA_T06_StationActive.png");

	Add(TEXT("T07"), TEXT("E pressed again at the active station: still 1/3"), [this](FString& Out)
	{
		PressKey(EKeys::E);
		return true;
	}, Hold(1.5f, [this](FString& Out)
	{
		const UNexusObjectiveSubsystem* Objectives = UNexusObjectiveSubsystem::Get(this);
		const int32 Count = Objectives ? Objectives->GetActivatedCount() : -1;
		Out = FString::Printf(TEXT("stations %d/%d, prompt \"%s\""), Count, Objectives ? Objectives->GetTotalCount() : -1, *PromptShown());
		return Count == CountBefore + 1 && PromptShown().IsEmpty();
	}));

	Add(TEXT("T05"), TEXT("briefing terminal in reach, player facing away: no prompt"), [this](FString& Out)
	{
		const FVector A = Terminal->GetApproachLocation();
		const FVector F = Terminal->GetInteractionFocusPoint();
		return PlaceHero(A, (F - A).Rotation().Yaw + 180.0f, Out);
	}, NoPrompt());

	Add(TEXT("T05"), TEXT("facing the briefing terminal: the prompt reads \"Access control terminal\""), [this](FString& Out)
	{
		FaceHeroTo(Terminal->GetInteractionFocusPoint());
		return true;
	}, PromptIs([this]() -> const AActor* { return Terminal.Get(); }));

	// ---- Health pack: the call when the hero is badly hurt, then the heal and the suit surge, walked with the real key ----
	Add(TEXT("HEAL"), TEXT("the hero at 3/10 integrity, 3.5 m from an unused health pack: its glow beats to over 1.5 times its resting level and sinks back between beats"), [this](FString& Out)
	{
		return PrepareHealthPack(Out);
	}, [this](FString& Out)
	{
		const ANexusHealthPickup* HealthPack = Pack.Get();
		const UPointLightComponent* Glow = HealthPack ? HealthPack->FindComponentByClass<UPointLightComponent>() : nullptr;
		if (!Glow || HealthPack->IsConsumed())
		{
			Out = TEXT("the pack is gone or already used");
			bFailNow = true;
			return false;
		}
		if (Glow->Intensity > PackGlowPeak)
		{
			PackGlowPeak = Glow->Intensity;
			PackGlowDip = PackGlowPeak;   // the dip that counts comes after the brightest moment
		}
		PackGlowDip = FMath::Min(PackGlowDip, Glow->Intensity);
		Out = FString::Printf(TEXT("integrity %.1f/%.0f, glow at rest %.1f cd, peak %.1f cd, then down to %.1f cd"), Hero()->GetCurrentHP(), Hero()->GetMaxHP(),
			PackGlowRest, PackGlowPeak, PackGlowDip);
		return PackGlowPeak > PackGlowRest * 1.5f && PackGlowDip < PackGlowRest * 1.2f;
	}, 5.0f);

	Add(TEXT("HEAL"), TEXT("walking onto the pack uses it: integrity rises by its heal amount, the suit lights surge and are back to normal within 1.5 s"), [this](FString& Out)
	{
		HPBefore = Hero()->GetCurrentHP();
		HealedAt = -1.0f;
		HealedBy = SuitPeak = 0.0f;
		HoldKey(EKeys::W, 0.1f, 1.1f);
		return true;
	}, [this](FString& Out)
	{
		ANexusCharacter* Player = Hero();
		const ANexusHealthPickup* HealthPack = Pack.Get();
		if (!HealthPack)
		{
			Out = TEXT("no pack");
			bFailNow = true;
			return false;
		}
		if (!HealthPack->IsConsumed())
		{
			HPBefore = Player->GetCurrentHP();
			Out = FString::Printf(TEXT("pack not used, player %.0f cm away"), FVector::Dist2D(Player->GetActorLocation(), HealthPack->GetActorLocation()));
			return false;
		}
		if (HealedAt < 0.0f)
		{
			HealedAt = Clock;
			HealedBy = Player->GetCurrentHP() - HPBefore;
		}
		const float Scale = Player->GetSuitLightScale();
		if (Scale > SuitPeak)
		{
			SuitPeak = Scale;
			Shot(TEXT("QA_HEAL_SuitSurge.png"));
		}
		const float Since = Clock - HealedAt;
		Out = FString::Printf(TEXT("integrity %.1f -> %.1f (pack heals %.0f), suit lights (%d) peaked at %.2fx, %.2fx after %.2f s"), HPBefore, HPBefore + HealedBy,
			HealthPack->HealAmount, Player->GetNumSuitLights(), SuitPeak, Scale, Since);
		// A slow frame can miss the top of the surge, so the limit is below its 1.8x peak
		const bool bSurged = Player->GetNumSuitLights() > 0 && SuitPeak > 1.3f && Scale == 1.0f;
		if (!bSurged && Since < 1.5f)
		{
			return false;
		}
		const bool bOk = bSurged && FMath::IsNearlyEqual(HealedBy, HealthPack->HealAmount, 0.1f);
		bFailNow = !bOk;
		// The later checks expect an unhurt hero who cannot be hurt
		Player->ApplyHealing(Player->GetMaxHP(), nullptr);
		Player->SetGodMode(true);
		return bOk;
	}, 5.0f);

	// ---- T11 patrols ----------------------------------------------------------------------------------------------------
	Add(TEXT("setup"), TEXT("player back at the arrival platform, unseen by the AI"), [this](FString& Out)
	{
		return PlaceHero(HeroStart, HeroStartYaw, Out);
	}, nullptr);

	Add(TEXT("T11"), TEXT("patrols: both drones and the hub robot visit every waypoint in route order for a full loop without stalling or leaving Patrol; the bay guard holds its post"),
		[this](FString& Out)
	{
		Tracks.Reset();
		for (const TWeakObjectPtr<ANexusEnemyCharacter>& Enemy : Enemies)
		{
			if (Enemy.IsValid())
			{
				Tracks.Add(MakeTrack(Enemy.Get()));
			}
		}
		bTrackPatrols = true;
		// The district's units: both drones and the hub robot on routes, the bay robot guarding a post. A unit that lost its
		// route would otherwise be judged as a guard and pass.
		int32 Routed = 0;
		int32 Guards = 0;
		bool bDronesRouted = true;
		for (const FPatrolTrack& Track : Tracks)
		{
			Track.Points.Num() > 0 ? ++Routed : ++Guards;
			if (Cast<ANexusSecurityDrone>(Track.Enemy.Get()) && Track.Points.Num() == 0)
			{
				bDronesRouted = false;
			}
		}
		Out = FString::Printf(TEXT("%d units tracked: %d on a route, %d guarding a post%s"), Tracks.Num(), Routed, Guards,
			bDronesRouted ? TEXT("") : TEXT(", a drone has no route"));
		return Routed == 3 && Guards == 1 && bDronesRouted;
	}, [this](FString& Out)
	{
		// Watch until every patrolling unit has done a full loop (the whole picture), then judge
		bool bAllLooped = true;
		bool bProblems = false;
		TArray<FString> Parts;
		for (const FPatrolTrack& Track : Tracks)
		{
			bProblems |= Track.Problems.Num() > 0;
			if (Track.Points.Num() > 0 && Track.Good < Track.Points.Num() + 1)
			{
				bAllLooped = false;
			}
			Parts.Add(DescribeTrack(Track));
		}
		Out = FString::Join(Parts, TEXT(" | "));
		if (!bAllLooped)
		{
			return false;
		}
		bTrackPatrols = false;
		bFailNow = bProblems;
		return !bProblems;
	}, 200.0f, 0.5f);

	// ---- T12 detection and fairness, one drone at a time --------------------------------------------------------------
	Add(TEXT("T12"), TEXT("set-up: the plaza drone is measured; the other units' sight is off; the player is visible to the AI again"), [this](FString& Out)
	{
		ANexusSecurityDrone* Drone = TestDrone.Get();
		for (const TWeakObjectPtr<ANexusEnemyCharacter>& Enemy : Enemies)
		{
			if (Enemy.IsValid() && Enemy.Get() != Drone)
			{
				SetSight(Enemy.Get(), false);
			}
		}
		SetHeroVisibleToAI(true);
		Marks.Reset();
		LastState = StateOf(Drone);
		Marks.Add({ Clock, LastState });
		MaxPursueSpeed = 0.0f;
		const FNexusAITuning Tuning = Drone->GetAITuning();
		Out = FString::Printf(TEXT("%s: sight %.0f cm, half-angle %.0f deg, alert %.1f s (re-acquire %.2f s), laser charge %.1f s with a %.1f s lock, chase %.0f cm/s"),
			*Drone->GetName(), Drone->GetSightRadius(), Drone->GetSightHalfAngle(), Tuning.AlertDuration, Tuning.ReacquireAlertDuration,
			Drone->ChargeTime, Drone->LockTime, Drone->GetChaseSpeed());
		return true;
	}, nullptr);

	Add(TEXT("T12"), TEXT("waiting for the drone to fly a straight stretch"), nullptr, MidLeg([this]() -> const ANexusSecurityDrone* { return TestDrone.Get(); }, 3.0f), 60.0f, 0.0f);

	Add(TEXT("T12"), TEXT("7 m behind the drone in the open: not detected for 2 s"), [this](FString& Out)
	{
		ANexusSecurityDrone* Drone = TestDrone.Get();
		FVector Dir = Drone->GetActorForwardVector().GetSafeNormal2D();
		IsMidLeg(Drone, 0.0f, Dir);
		for (const float Distance : { 700.0f, 800.0f, 600.0f, 900.0f })
		{
			FVector Spot;
			if (NavPoint(Drone->GetActorLocation() - Dir * Distance, Spot, 150.0f)
				&& ClearLine(EyeOf(Drone), Spot + FVector(0.0f, 0.0f, 90.0f), Drone, Hero()))
			{
				if (!PlaceHero(Spot, (Drone->GetActorLocation() - Spot).Rotation().Yaw, Out))
				{
					return false;
				}
				Out += FString::Printf(TEXT(", %.0f cm behind it with a clear line of sight"), Distance);
				return true;
			}
		}
		Out = TEXT("no open spot behind the drone");
		return false;
	}, Hold(2.0f, [this](FString& Out)
	{
		const ANexusSecurityDrone* Drone = TestDrone.Get();
		const FVector To = Hero()->GetActorLocation() - Drone->GetActorLocation();
		const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Drone->GetActorForwardVector().GetSafeNormal2D(), To.GetSafeNormal2D()), -1.0f, 1.0f)));
		Out = FString::Printf(TEXT("drone %s, %.0f cm away, %.0f deg off its view direction"), StateName(StateOf(Drone)), To.Size2D(), Angle);
		return StateOf(Drone) == ENexusAIState::Patrol;
	}), 3.0f, 0.0f);

	Add(TEXT("T12"), TEXT("waiting for a straight stretch with an open, unshielded spot ahead of the drone"), [this](FString& Out)
	{
		bSpotAhead = false;
		return true;
	}, [this](FString& Out)
	{
		bSpotAhead = FindSpotAhead(TestDrone.Get(), SpotAhead, Out);
		return bSpotAhead;
	}, 90.0f, 0.0f);

	Add(TEXT("T12"), TEXT("9-12 m ahead of the drone with a wall in between: not detected for 1.5 s"), [this](FString& Out)
	{
		ANexusSecurityDrone* Drone = TestDrone.Get();
		if (!bSpotAhead)
		{
			Out = TEXT("no spot ahead of the drone was found");
			return false;
		}
		if (!PlaceHero(SpotAhead, (Drone->GetActorLocation() - SpotAhead).Rotation().Yaw, Out))
		{
			return false;
		}
		const FVector Eye = EyeOf(Drone);
		const FVector Target = Hero()->GetActorLocation();
		const FVector WallCenter = Eye + (Target - Eye).GetSafeNormal() * 650.0f;
		SpawnBlocker(WallCenter, FVector(10.0f, 500.0f, 400.0f), FRotator(0.0f, (Target - Eye).Rotation().Yaw, 0.0f));
		Out += FString::Printf(TEXT(", %.0f cm from the drone's eye with an open line (and a clear laser line) without the wall; wall 6.5 m in front of the drone"),
			FVector::Dist(Eye, Target));
		return true;
	}, Hold(1.5f, [this](FString& Out)
	{
		const ANexusSecurityDrone* Drone = TestDrone.Get();
		Out = FString::Printf(TEXT("drone %s, %.0f cm away"), StateName(StateOf(Drone)), FVector::Dist(Hero()->GetActorLocation(), Drone->GetActorLocation()));
		return StateOf(Drone) == ENexusAIState::Patrol;
	}), 3.0f, 0.0f);

	Add(TEXT("T12"), TEXT("wall removed: the drone spots the player within 1 s (Alert)"), [this](FString& Out)
	{
		ClearBlockers();
		Mark = Clock;
		return true;
	}, [this](FString& Out)
	{
		const float AlertAt = EntryTime(ENexusAIState::Alert, Mark);
		Out = AlertAt >= 0.0f ? FString::Printf(TEXT("Alert %.2f s after the wall went"), AlertAt - Mark)
			: FString::Printf(TEXT("drone %s"), StateName(StateOf(TestDrone.Get())));
		return AlertAt >= 0.0f && AlertAt - Mark <= 1.0f;
	}, 1.5f, 0.0f).ShotOnPass = TEXT("QA_T12_DroneAlert.png");

	Add(TEXT("T12"), TEXT("alert telegraph: at least 0.9 s of warning before the drone chases or shoots (to within one frame)"), nullptr, [this](FString& Out)
	{
		const float AlertAt = EntryTime(ENexusAIState::Alert, Mark);
		ENexusAIState Next = ENexusAIState::Alert;
		const float NextAt = NextMarkAfter(AlertAt, Next);
		if (AlertAt < 0.0f || NextAt < 0.0f)
		{
			Out = TEXT("still alerted");
			return false;
		}
		Out = FString::Printf(TEXT("Alert lasted %.2f s (drone setting %.1f s), then %s; frame %.0f ms"), NextAt - AlertAt, TestDrone->GetAITuning().AlertDuration, StateName(Next), AvgDelta * 1000.0f);
		const bool bOk = (Next == ENexusAIState::Pursue || Next == ENexusAIState::Attack) && NextAt - AlertAt >= 0.9f - AvgDelta;
		bFailNow = !bOk;
		return bOk;
	}, 4.0f, 0.0f);

	Add(TEXT("T12"), TEXT("laser: the aim charges for at least 1.0 s; a player standing still is hit and loses 1 HP (god mode off)"), [this](FString& Out)
	{
		ANexusCharacter* Player = Hero();
		Player->SetGodMode(false);
		HPBefore = Player->GetCurrentHP();
		ShotsBefore = TestDrone->GetShotsFired();
		ShotAt = -1.0f;
		Out = FString::Printf(TEXT("HP %.0f/%.0f"), HPBefore, Player->GetMaxHP());
		return true;
	}, [this](FString& Out)
	{
		const ANexusSecurityDrone* Drone = TestDrone.Get();
		if (Drone->GetShotsFired() <= ShotsBefore)
		{
			Out = FString::Printf(TEXT("drone %s, no shot yet"), StateName(StateOf(Drone)));
			return false;
		}
		if (ShotAt < 0.0f)
		{
			ShotAt = Clock;
		}
		if (Clock - ShotAt < 0.2f)
		{
			return false;   // let the damage land
		}
		float AttackAt = -1.0f;
		for (const FStateMark& M : Marks)
		{
			if (M.State == ENexusAIState::Attack && M.Time <= ShotAt)
			{
				AttackAt = M.Time;
			}
		}
		const float HP = Hero()->GetCurrentHP();
		const AActor* Blocker = Drone->LastShotHitPlayer() ? nullptr : LaserBlocker(Drone);
		Out = FString::Printf(TEXT("%.2f s from Attack to the shot (charge setting %.1f s, aim locked for the last %.1f s), hit %s%s, HP %.1f -> %.1f"),
			AttackAt >= 0.0f ? ShotAt - AttackAt : -1.0f, Drone->ChargeTime, Drone->LockTime, Drone->LastShotHitPlayer() ? TEXT("yes") : TEXT("no"),
			Blocker ? *FString::Printf(TEXT(" (the line to the player is blocked by %s)"), *Blocker->GetName()) : TEXT(""), HPBefore, HP);
		const bool bOk = AttackAt >= 0.0f && ShotAt - AttackAt >= 1.0f && Drone->LastShotHitPlayer() && HP <= HPBefore - 0.5f;
		bFailNow = !bOk;
		return bOk;
	}, 10.0f, 0.0f);

	Add(TEXT("T12"), TEXT("laser: stepping 3.5 m aside during the 0.4 s aim lock makes the next shot miss"), [this](FString& Out)
	{
		ShotsBefore = TestDrone->GetShotsFired();
		HPBefore = Hero()->GetCurrentHP();
		ShotAt = -1.0f;
		bSideStepped = false;
		Mark = Clock;
		return true;
	}, [this](FString& Out)
	{
		ANexusSecurityDrone* Drone = TestDrone.Get();
		const float AttackAt = LastEntry(ENexusAIState::Attack);
		if (!bSideStepped)
		{
			if (Drone->GetShotsFired() > ShotsBefore)
			{
				Out = TEXT("a shot came before the step aside");
				bFailNow = true;
				return false;
			}
			if (AttackAt < Mark)
			{
				Out = FString::Printf(TEXT("waiting for the next charge (drone %s)"), StateName(StateOf(Drone)));
				return false;
			}
			if (Clock - AttackAt < 0.85f)
			{
				return false;
			}
			// Sideways to the drone's line of fire: the aim is locked now, so a player who moves leaves the line
			const FVector From = Drone->GetActorLocation();
			const FVector Player = Hero()->GetActorLocation();
			const FVector Side = FVector::CrossProduct((Player - From).GetSafeNormal2D(), FVector::UpVector);
			for (const float Sign : { 1.0f, -1.0f })
			{
				FVector Spot;
				FString Ignored;
				if (NavPoint(Player + Side * Sign * 350.0f, Spot, 100.0f) && FVector::Dist2D(Spot, Player) > 250.0f && PlaceHero(Spot, Hero()->GetActorRotation().Yaw, Ignored))
				{
					bSideStepped = true;
					SideStepAfter = Clock - AttackAt;
					break;
				}
			}
			if (!bSideStepped)
			{
				Out = TEXT("no room to step aside");
				bFailNow = true;
			}
			return false;
		}
		if (Drone->GetShotsFired() <= ShotsBefore)
		{
			Out = FString::Printf(TEXT("stepped aside %.2f s into the charge, waiting for the shot"), SideStepAfter);
			return false;
		}
		if (ShotAt < 0.0f)
		{
			ShotAt = Clock;
		}
		if (Clock - ShotAt < 0.2f)
		{
			return false;
		}
		const float HP = Hero()->GetCurrentHP();
		Out = FString::Printf(TEXT("stepped aside %.2f s into the charge, shot %.2f s into it, hit %s, HP %.1f -> %.1f"), SideStepAfter, ShotAt - AttackAt,
			Drone->LastShotHitPlayer() ? TEXT("yes") : TEXT("no"), HPBefore, HP);
		const bool bOk = !Drone->LastShotHitPlayer() && HP >= HPBefore - 0.01f;
		bFailNow = !bOk;
		return bOk;
	}, 12.0f, 0.0f);

	Add(TEXT("T12"), TEXT("the player backs off to 16-19 m, still in view: the drone chases, slower than the player jogs (and sprints)"), [this](FString& Out)
	{
		ANexusCharacter* Player = Hero();
		Player->SetGodMode(true);
		ANexusSecurityDrone* Drone = TestDrone.Get();
		const FVector Away = (Player->GetActorLocation() - Drone->GetActorLocation()).GetSafeNormal2D();
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Away);
		const FVector Eye = EyeOf(Drone);
		// Beyond the laser's 13 m range but inside the 20 m sight radius: the drone has to come closer
		for (const float Distance : { 1800.0f, 1700.0f, 1900.0f, 1600.0f })
		{
			for (const float Lateral : { 0.0f, 300.0f, -300.0f })
			{
				FVector Spot;
				if (!NavPoint(Drone->GetActorLocation() + Away * Distance + Side * Lateral, Spot, 150.0f) || !ClearLine(Eye, Spot + FVector(0.0f, 0.0f, 90.0f), Drone, Player))
				{
					continue;
				}
				if (!PlaceHero(Spot, (Drone->GetActorLocation() - Spot).Rotation().Yaw, Out))
				{
					return false;
				}
				MaxPursueSpeed = 0.0f;
				Out += FString::Printf(TEXT(", %.0f cm from the drone, in its view"), FVector::Dist2D(Spot, Drone->GetActorLocation()));
				return true;
			}
		}
		Out = TEXT("no open spot 16-19 m from the drone");
		return false;
	}, [this](FString& Out)
	{
		const ANexusSecurityDrone* Drone = TestDrone.Get();
		const ANexusCharacter* Player = Hero();
		Out = FString::Printf(TEXT("fastest seen while chasing: %.0f cm/s (setting %.0f), player jog %.0f, sprint %.0f; drone %s"), MaxPursueSpeed,
			Drone->GetChaseSpeed(), Player->GetJogSpeed(), Player->GetSprintSpeed(), StateName(StateOf(Drone)));
		if (Elapsed() < 2.5f)
		{
			return false;
		}
		const bool bOk = MaxPursueSpeed > 100.0f && MaxPursueSpeed <= Player->GetJogSpeed() + 1.0f && Drone->GetChaseSpeed() < Player->GetJogSpeed();
		bFailNow = !bOk;
		return bOk;
	}, 5.0f, 0.0f);

	// ---- T13 losing the drone ----------------------------------------------------------------------------------------
	// As a player would: a wall breaks the line of sight, then the player gets away. (Teleporting in plain view would
	// hand the AI the new position: the sight sense reports a lost target where it is now.)
	Add(TEXT("T13"), TEXT("a wall drops between the drone and the player: the drone loses sight of them"), [this](FString& Out)
	{
		const FVector Eye = EyeOf(TestDrone.Get());
		const FVector Player = Hero()->GetActorLocation();
		const FVector Dir = (Player - Eye).GetSafeNormal();
		const float Distance = FVector::Dist(Eye, Player);
		SpawnBlocker(Eye + Dir * FMath::Max(Distance * 0.5f, 150.0f), FVector(10.0f, 600.0f, 500.0f), FRotator(0.0f, Dir.Rotation().Yaw, 0.0f));
		Mark = Clock;
		Out = FString::Printf(TEXT("12 m wide wall half-way along the drone's %.0f cm line of sight"), Distance);
		return true;
	}, [this](FString& Out)
	{
		const ANexusSecurityAIController* AI = AIOf(TestDrone.Get());
		const bool bLost = AI && !AI->IsTargetVisible();
		Out = bLost ? FString::Printf(TEXT("sight lost %.2f s after the wall appeared"), Elapsed()) : FString(TEXT("the drone still sees the player"));
		return bLost;
	}, 3.0f, 0.0f);

	Add(TEXT("T13"), TEXT("the player gets away (to the arrival platform): the drone starts searching within 3.5 s of losing sight"), [this](FString& Out)
	{
		// Where the drone believes the player is: it should be where the player stood when the wall cut the view
		LastKnown = AIOf(TestDrone.Get())->GetLastKnownLocation();
		const float Offset = FVector::Dist2D(LastKnown, Hero()->GetActorLocation());
		NearestToLastKnown = TNumericLimits<float>::Max();
		WaypointAtPatrol = INDEX_NONE;
		if (!PlaceHero(HeroStart, HeroStartYaw, Out))
		{
			return false;
		}
		ClearBlockers();   // the drone must be able to reach the spot it searches
		Out += FString::Printf(TEXT(", %.0f m from the drone; the drone's last known position is %.0f cm from where the player stood"),
			FVector::Dist(Hero()->GetActorLocation(), TestDrone->GetActorLocation()) / 100.0f, Offset);
		return Offset <= 200.0f;
	}, [this](FString& Out)
	{
		const float SearchAt = EntryTime(ENexusAIState::Search, Mark);
		Out = SearchAt >= 0.0f ? FString::Printf(TEXT("Search %.2f s after the wall cut the view (grace %.1f s)"), SearchAt - Mark, TestDrone->GetAITuning().LoseTargetGrace)
			: FString::Printf(TEXT("drone %s"), StateName(StateOf(TestDrone.Get())));
		return SearchAt >= 0.0f && SearchAt - Mark <= 3.5f;
	}, 5.0f, 0.0f);

	Add(TEXT("T13"), TEXT("search: it heads for the spot where it last saw the player, looks around, and gives up after about 6 s"), nullptr, [this](FString& Out)
	{
		const ANexusSecurityDrone* Drone = TestDrone.Get();
		NearestToLastKnown = FMath::Min(NearestToLastKnown, FVector::Dist2D(Drone->GetActorLocation(), LastKnown));
		const float SearchAt = EntryTime(ENexusAIState::Search, Mark);
		const float ReturnAt = EntryTime(ENexusAIState::Return, SearchAt);
		if (ReturnAt < 0.0f)
		{
			Out = FString::Printf(TEXT("searching for %.1f s, nearest %.0f cm to the last known position"), Clock - SearchAt, NearestToLastKnown);
			return false;
		}
		Out = FString::Printf(TEXT("searched %.1f s (setting %.1f s), came within %.0f cm of where it last saw the player"), ReturnAt - SearchAt,
			Drone->GetAITuning().SearchDuration, NearestToLastKnown);
		const bool bOk = ReturnAt - SearchAt >= 5.0f && ReturnAt - SearchAt <= 10.0f && NearestToLastKnown <= 400.0f;
		bFailNow = !bOk;
		return bOk;
	}, 20.0f, 0.0f);

	Add(TEXT("T13"), TEXT("return: back on its route, Patrol again, then on to the next waypoint"), nullptr, [this](FString& Out)
	{
		const ANexusSecurityDrone* Drone = TestDrone.Get();
		const ANexusPatrolRoute* Route = Drone->GetPatrolRoute();
		const int32 Count = Route ? Route->NumPoints() : 0;
		const float ReturnAt = LastEntry(ENexusAIState::Return);
		const float PatrolAt = EntryTime(ENexusAIState::Patrol, ReturnAt);
		if (PatrolAt < 0.0f || Count == 0)
		{
			Out = FString::Printf(TEXT("drone %s"), StateName(StateOf(Drone)));
			return false;
		}
		if (WaypointAtPatrol == INDEX_NONE)
		{
			WaypointAtPatrol = AIOf(Drone)->GetPatrolIndex() % Count;
		}
		const int32 Next = (WaypointAtPatrol + 1) % Count;
		const int32 Near = WaypointNear(Drone);
		Out = FString::Printf(TEXT("returned in %.1f s to waypoint %d, Patrol again, next waypoint %d %s (%.1f s later)"), PatrolAt - ReturnAt, WaypointAtPatrol, Next,
			Near == Next ? TEXT("reached") : TEXT("not reached yet"), Clock - PatrolAt);
		if (StateOf(Drone) != ENexusAIState::Patrol)
		{
			bFailNow = true;
			return false;
		}
		return Near == Next;
	}, 60.0f, 0.0f);

	// ---- Stall recovery on the other drone (part of T11: "recovers from path failure") --------------------------------
	Add(TEXT("T11"), TEXT("waiting for the lane drone to fly a straight stretch"), nullptr, MidLeg([this]() -> const ANexusSecurityDrone* { return OtherDrone.Get(); }, 3.5f), 60.0f, 0.0f);

	Add(TEXT("T11"), TEXT("walls dropped around the lane drone's front: it stalls, gives up on the blocked moves, and goes on to a waypoint it can reach"), [this](FString& Out)
	{
		ANexusSecurityDrone* Drone = OtherDrone.Get();
		const ANexusSecurityAIController* AI = AIOf(Drone);
		FVector Dir = Drone->GetActorForwardVector().GetSafeNormal2D();
		IsMidLeg(Drone, 0.0f, Dir);
		StuckBefore = AI->GetStuckAborts();
		IndexBefore = AI->GetPatrolIndex();
		StallSince = -1.0f;
		FirstAbortAt = -1.0f;
		ReachedAfterStall = INDEX_NONE;
		// Three walls the NavMesh does not know about: ahead and on both sides, open behind. Sliding along a single wall can
		// take the drone around it; inside the trap it must stall, give up on the blocked waypoints and leave backwards.
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Dir);
		const FVector Base = Drone->GetActorLocation() + FVector(0.0f, 0.0f, 150.0f);
		const FRotator Facing(0.0f, Dir.Rotation().Yaw, 0.0f);
		WallAt = Drone->GetActorLocation() + Dir * 260.0f;
		SpawnBlocker(Base + Dir * 260.0f, FVector(25.0f, 175.0f, 300.0f), Facing);
		SpawnBlocker(Base + Dir * 55.0f + Side * 175.0f, FVector(230.0f, 25.0f, 300.0f), Facing);
		SpawnBlocker(Base + Dir * 55.0f - Side * 175.0f, FVector(230.0f, 25.0f, 300.0f), Facing);
		const int32 Count = Drone->GetPatrolRoute() ? Drone->GetPatrolRoute()->NumPoints() : 1;
		Out = FString::Printf(TEXT("U-shaped trap (3 m wide, open behind) around the drone, front wall 2.6 m ahead; it was heading for waypoint %d"), IndexBefore % FMath::Max(Count, 1));
		return true;
	}, [this](FString& Out)
	{
		const ANexusSecurityDrone* Drone = OtherDrone.Get();
		const ANexusSecurityAIController* AI = AIOf(Drone);
		if (Drone->GetVelocity().Size2D() < 15.0f && StallSince < 0.0f && WaypointNear(Drone) == INDEX_NONE)
		{
			StallSince = Clock;
			StallAt = Drone->GetActorLocation();
		}
		const int32 Aborts = AI->GetStuckAborts() - StuckBefore;
		const int32 Count = FMath::Max(Drone->GetPatrolRoute() ? Drone->GetPatrolRoute()->NumPoints() : 1, 1);
		if (Aborts >= 1 && FirstAbortAt < 0.0f)
		{
			FirstAbortAt = Clock;
		}
		// Recovered: after giving up on the blocked move it reaches a waypoint it can get to
		const int32 Near = WaypointNear(Drone);
		if (FirstAbortAt >= 0.0f && Near != INDEX_NONE && ReachedAfterStall == INDEX_NONE)
		{
			ReachedAfterStall = Near;
			ReachedAt = Clock;
		}
		Out = FString::Printf(TEXT("stalled at the wall %s; %d stalled move(s) aborted%s; %s; drone %s"),
			StallSince >= 0.0f ? *FString::Printf(TEXT("%.1f s after it appeared"), StallSince - StepClock) : TEXT("(not yet)"), Aborts,
			FirstAbortAt >= 0.0f && StallSince >= 0.0f ? *FString::Printf(TEXT(" (the first %.1f s after the stall)"), FirstAbortAt - StallSince) : TEXT(""),
			ReachedAfterStall != INDEX_NONE ? *FString::Printf(TEXT("then reached waypoint %d %.1f s later"), ReachedAfterStall, ReachedAt - FirstAbortAt)
				: *FString::Printf(TEXT("heading for waypoint %d"), AI->GetPatrolIndex() % Count), StateName(StateOf(Drone)));
		if (StateOf(Drone) != ENexusAIState::Patrol)
		{
			bFailNow = true;
			return false;
		}
		return StallSince >= 0.0f && Aborts >= 1 && AI->GetPatrolIndex() != IndexBefore && ReachedAfterStall != INDEX_NONE;
	}, 50.0f, 0.0f);

	Add(TEXT("T11"), TEXT("walls removed: the lane drone reaches its next three waypoints in order"), [this](FString& Out)
	{
		ClearBlockers();
		StallTrack = MakeTrack(OtherDrone.Get());
		bTrackStall = true;
		return true;
	}, [this](FString& Out)
	{
		Out = DescribeTrack(StallTrack);
		if (StallTrack.Problems.Num() > 0)
		{
			bFailNow = true;
			return false;
		}
		if (StallTrack.Good >= 3)
		{
			bTrackStall = false;
			return true;
		}
		return false;
	}, 90.0f, 0.0f);

	// ---- T04 movement, jump, dodge, collision and camera (ADR-031) -----------------------------------------------------
	// Measured numbers in place of a person's impression; each limit is stated in the step's name. Keys go through the
	// game's input route (SendKey); the camera step enters at the Look action's handler (DoLook).
	Add(TEXT("setup"), TEXT("T04 set-up: walls gone, the AI blind to the player, an open, level runway of 13 m"), [this](FString& Out)
	{
		ClearBlockers();
		for (const TWeakObjectPtr<ANexusEnemyCharacter>& Enemy : Enemies)
		{
			if (Enemy.IsValid())
			{
				SetSight(Enemy.Get(), false);
			}
		}
		SetHeroVisibleToAI(false);
		Hero()->SetGodMode(true);
		if (!FindRunway(1300.0f, FeelSpot, FeelYaw, Out))
		{
			return false;
		}
		const FString Runway = Out;
		if (!PlaceHero(FeelSpot, FeelYaw, Out))
		{
			return false;
		}
		Out = Runway + TEXT("; ") + Out;
		return true;
	}, nullptr, 5.0f, 0.5f);

	Add(TEXT("T04"), TEXT("run: holding W, the hero moves within 0.10 s (or 2 frames), reaches 90 % of jog speed within 0.35 s and stops within 0.35 s of the release (each to within one frame), tops out at jog speed (within 3 %), and stays level (within 3 cm)"),
		[this](FString& Out)
	{
		ResetFeel();
		FeelStartZ = FeelMinZ = FeelMaxZ = Hero()->GetActorLocation().Z;
		FeelDownAt = Clock + 0.1f;
		FeelUpAt = Clock + 1.6f;
		HoldKey(EKeys::W, 0.1f, 1.6f);
		Out = TEXT("W held for 1.5 s");
		return true;
	}, [this](FString& Out)
	{
		const ANexusCharacter* Player = Hero();
		const float Speed = Player->GetVelocity().Size2D();
		const float Jog = Player->GetJogSpeed();
		if (Clock >= FeelDownAt)
		{
			if (FeelFirstMoveAt < 0.0f && Speed > 5.0f) { FeelFirstMoveAt = Clock; }
			if (FeelReach90At < 0.0f && Speed >= 0.9f * Jog) { FeelReach90At = Clock; }
			FeelTopSpeed = FMath::Max(FeelTopSpeed, Speed);
		}
		if (Clock >= FeelUpAt && FeelStopAt < 0.0f && Speed < 10.0f) { FeelStopAt = Clock; }
		if (Player->GetCharacterMovement()->IsMovingOnGround())
		{
			FeelMinZ = FMath::Min(FeelMinZ, Player->GetActorLocation().Z);
			FeelMaxZ = FMath::Max(FeelMaxZ, Player->GetActorLocation().Z);
		}
		if (Clock < FeelUpAt + 0.8f)
		{
			return false;
		}
		const float Move = FeelFirstMoveAt < 0.0f ? 99.0f : FeelFirstMoveAt - FeelDownAt;
		const float To90 = FeelReach90At < 0.0f ? 99.0f : FeelReach90At - FeelDownAt;
		const float Stop = FeelStopAt < 0.0f ? 99.0f : FeelStopAt - FeelUpAt;
		Out = FString::Printf(TEXT("first motion after %.3f s, 90 %% of jog after %.3f s, top %.0f cm/s (jog %.0f), stopped %.3f s after release, height range %.1f cm; frame %.0f ms (input route: %s)"),
			Move, To90, FeelTopSpeed, Jog, Stop, FeelMaxZ - FeelMinZ, AvgDelta * 1000.0f, *InputRoute);
		const bool bOk = Move <= FMath::Max(0.10f, 2.0f * AvgDelta + 0.01f) && To90 <= 0.35f + AvgDelta && FMath::Abs(FeelTopSpeed - Jog) <= 0.03f * Jog
			&& Stop <= 0.35f + AvgDelta && FeelMaxZ - FeelMinZ <= 3.0f;
		bFailNow = !bOk;
		return bOk;
	}, 4.0f, 0.5f);

	Add(TEXT("T04"), TEXT("jump: Space lifts the hero 60-250 cm, lands within 1.6 s and back at the start height (within 5 cm)"), [this](FString& Out)
	{
		if (!PlaceHero(FeelSpot, FeelYaw, Out))
		{
			return false;
		}
		ResetFeel();
		FeelDownAt = Clock + 0.6f;   // after the teleport's 2 cm settle
		HoldKey(EKeys::SpaceBar, 0.6f, 0.75f);
		return true;
	}, [this](FString& Out)
	{
		const ANexusCharacter* Player = Hero();
		const UCharacterMovementComponent* Move = Player->GetCharacterMovement();
		const float Z = Player->GetActorLocation().Z;
		if (Clock < FeelDownAt)
		{
			FeelStartZ = Z;
			return false;
		}
		if (Move->IsFalling()) { bFeelLeftGround = true; }
		FeelApex = FMath::Max(FeelApex, Z - FeelStartZ);
		if (bFeelLeftGround && FeelLandAt < 0.0f && Move->IsMovingOnGround()) { FeelLandAt = Clock; }
		if (FeelLandAt < 0.0f || Clock < FeelLandAt + 0.2f)
		{
			Out = FString::Printf(TEXT("apex so far %.0f cm, %s"), FeelApex, bFeelLeftGround ? TEXT("in the air") : TEXT("not off the ground yet"));
			return false;
		}
		const float Air = FeelLandAt - FeelDownAt;
		const float Landing = Z - FeelStartZ;
		Out = FString::Printf(TEXT("apex %.0f cm, back on the ground after %.2f s, landed %.1f cm from the start height (jump velocity %.0f cm/s, gravity scale %.2f)"),
			FeelApex, Air, Landing, Move->JumpZVelocity, Move->GravityScale);
		const bool bOk = FeelApex >= 60.0f && FeelApex <= 250.0f && Air <= 1.6f && FMath::Abs(Landing) <= 5.0f;
		bFailNow = !bOk;
		return bOk;
	}, 4.0f, 0.3f);

	Add(TEXT("T04"), TEXT("dodge: Ctrl while running dashes the hero 1.5-6 m at over twice jog speed in under 0.8 s, then the run goes on at jog speed (within 5 %)"), [this](FString& Out)
	{
		if (!PlaceHero(FeelSpot, FeelYaw, Out))
		{
			return false;
		}
		ResetFeel();
		FeelDownAt = Clock + 1.2f;   // the dodge press; W is held from 0.5 s to 2.4 s
		FeelUpAt = Clock + 2.4f;
		HoldKey(EKeys::W, 0.5f, 2.4f);
		HoldKey(EKeys::LeftControl, 1.2f, 1.32f);
		return true;
	}, [this](FString& Out)
	{
		const ANexusCharacter* Player = Hero();
		const float Speed = Player->GetVelocity().Size2D();
		const float Jog = Player->GetJogSpeed();
		const FVector Location = Player->GetActorLocation();
		if (Clock >= FeelDownAt)
		{
			if (FeelDashStartAt < 0.0f && Speed > 1.3f * Jog) { FeelDashStartAt = Clock; FeelDashFrom = Location; }
			FeelDashPeak = FMath::Max(FeelDashPeak, Speed);
			if (FeelDashStartAt >= 0.0f && FeelDashEndAt < 0.0f && Speed <= 1.05f * Jog) { FeelDashEndAt = Clock; FeelDashTo = Location; }
			if (FeelDashEndAt >= 0.0f && FeelResumeSpeed < 0.0f && Clock >= FeelDashEndAt + 0.4f) { FeelResumeSpeed = Speed; }
		}
		if (Clock < FeelUpAt - 0.05f)
		{
			return false;
		}
		const float Distance = FeelDashEndAt >= 0.0f ? FVector::Dist2D(FeelDashFrom, FeelDashTo) : 0.0f;
		const float Duration = FeelDashEndAt >= 0.0f ? FeelDashEndAt - FeelDashStartAt : 99.0f;
		Out = FString::Printf(TEXT("dash %.0f cm in %.2f s, peak %.0f cm/s (jog %.0f), run speed 0.4 s after the dash %.0f cm/s"),
			Distance, Duration, FeelDashPeak, Jog, FeelResumeSpeed);
		const bool bOk = Distance >= 150.0f && Distance <= 600.0f && FeelDashPeak >= 2.0f * Jog && Duration <= 0.8f && FMath::Abs(FeelResumeSpeed - Jog) <= 0.05f * Jog;
		bFailNow = !bOk;
		return bOk;
	}, 4.0f, 0.3f);

	Add(TEXT("T04"), TEXT("collision: running into a wall stops the hero at the wall, not in it, and holds still there (under 2 cm of movement over 0.5 s)"), [this](FString& Out)
	{
		if (!PlaceHero(FeelSpot, FeelYaw, Out))
		{
			return false;
		}
		ResetFeel();
		const FVector Dir = FRotator(0.0f, FeelYaw, 0.0f).Vector();
		SpawnBlocker(FeelSpot + Dir * 420.0f + FVector(0.0f, 0.0f, 150.0f), FVector(20.0f, 250.0f, 150.0f), FRotator(0.0f, FeelYaw, 0.0f));
		FeelWallFace = FeelSpot + Dir * 400.0f;
		FeelUpAt = Clock + 2.8f;
		HoldKey(EKeys::W, 0.3f, 2.8f);
		Out += TEXT(", a wall 4 m ahead");
		return true;
	}, [this](FString& Out)
	{
		const ANexusCharacter* Player = Hero();
		const FVector Location = Player->GetActorLocation();
		if (Clock >= FeelUpAt - 0.5f && Clock < FeelUpAt)
		{
			FeelRecent.Add(Location);
		}
		if (Clock < FeelUpAt)
		{
			return false;
		}
		float Jitter = 0.0f;
		for (const FVector& A : FeelRecent)
		{
			for (const FVector& B : FeelRecent)
			{
				Jitter = FMath::Max(Jitter, FVector::Dist(A, B));
			}
		}
		const FVector Dir = FRotator(0.0f, FeelYaw, 0.0f).Vector();
		const float Radius = Player->GetCapsuleComponent()->GetScaledCapsuleRadius();
		const float Gap = FVector::DotProduct(FeelWallFace - Location, Dir) - Radius;   // < 0 = inside the wall
		Out = FString::Printf(TEXT("gap between capsule and wall %.1f cm, movement over the last 0.5 s %.2f cm (%d samples)"), Gap, Jitter, FeelRecent.Num());
		ClearBlockers();
		const bool bOk = FeelRecent.Num() >= 3 && Gap >= -1.0f && Gap <= 5.0f && Jitter <= 2.0f;
		bFailNow = !bOk;
		return bOk;
	}, 4.0f, 0.3f);

	Add(TEXT("T04"), TEXT("camera: a look input turns the view in the same frame (no rotation lag), and in the open the camera sits at its set distance (within 10 cm)"), [this](FString& Out)
	{
		if (!PlaceHero(FeelSpot, FeelYaw, Out))
		{
			return false;
		}
		ResetFeel();
		FeelDownAt = Clock + 1.0f;   // the camera's position lag settles after the teleport first
		return true;
	}, [this](FString& Out)
	{
		ANexusCharacter* Player = Hero();
		const ANexusPlayerController* Controller = PC();
		if (!Controller)
		{
			Out = TEXT("no player controller");
			return false;
		}
		const USpringArmComponent* Boom = Player->GetCameraBoom();
		const UCameraComponent* Camera = Player->GetFollowCamera();
		if (Clock < FeelDownAt)
		{
			return false;
		}
		if (FeelLookBefore > 900.0f)
		{
			const FVector Expected = FVector(-Boom->TargetArmLength, 0.0f, 0.0f) + Boom->SocketOffset;
			FeelArmRest = FVector::Dist(Camera->GetComponentLocation(), Boom->GetComponentLocation());
			FeelArmExpected = Expected.Size();
			FeelLookBefore = Controller->GetControlRotation().Yaw;
			Player->DoLook(12.0f, 0.0f);   // the Look action's handler: what a mouse or stick movement calls
			FeelLookAt = Clock;
			return false;
		}
		if (Clock < FeelLookAt + 0.25f)
		{
			return false;
		}
		const float Turned = FMath::Abs(FRotator::NormalizeAxis(Controller->GetControlRotation().Yaw - FeelLookBefore));
		const float Lag = FMath::Abs(FRotator::NormalizeAxis(Camera->GetComponentRotation().Yaw - Controller->GetControlRotation().Yaw));
		Out = FString::Printf(TEXT("view turned %.1f deg, camera %.2f deg off the aim; arm %.1f cm from its pivot at rest (set: %.1f cm)"),
			Turned, Lag, FeelArmRest, FeelArmExpected);
		const bool bOk = Turned >= 2.0f && Lag <= 1.0f && FMath::Abs(FeelArmRest - FeelArmExpected) <= 10.0f;
		bFailNow = !bOk;
		return bOk;
	}, 4.0f, 0.3f);

	// ---- Difficulty (ADR-032): applied live to the hero and the security units, then back to Medium ---------------
	Add(TEXT("DIFF"), TEXT("difficulty: Easy, Medium and Hard set the hero's integrity (16 / 10 / 6) and the units' sight, chase and alert; the warning never gets shorter and units never chase faster than on Medium"),
		[this](FString& Out)
	{
		UNexusGameInstance* Instance = UNexusGameInstance::Get(this);
		ANexusCharacter* Player = Hero();
		const ANexusSecurityDrone* Drone = TestDrone.Get();
		if (!Instance || !Player || !Drone)
		{
			Out = TEXT("no game instance, hero or drone");
			return false;
		}
		const ENexusDifficulty Before = Instance->GetDifficulty();
		const float MediumAlert = Drone->GetAITuning().AlertDuration;
		const float MediumChase = Drone->GetChaseSpeed();
		bool bOk = Before == ENexusDifficulty::Medium;
		TArray<FString> Parts;
		for (const ENexusDifficulty Level : { ENexusDifficulty::Easy, ENexusDifficulty::Medium, ENexusDifficulty::Hard })
		{
			Instance->SetDifficulty(Level);
			const float Expected = Level == ENexusDifficulty::Easy ? 16.0f : Level == ENexusDifficulty::Hard ? 6.0f : 10.0f;
			const float Alert = Drone->GetAITuning().AlertDuration;
			const float Chase = Drone->GetChaseSpeed();
			Parts.Add(FString::Printf(TEXT("%s: integrity %.0f/%.0f, drone sight %.0f, chase %.0f, alert %.2f s"), *NexusDifficulty::Name(Level).ToString(),
				Player->GetCurrentHP(), Player->GetMaxHP(), Drone->GetSightRadius(), Chase, Alert));
			bOk &= FMath::IsNearlyEqual(Player->GetMaxHP(), Expected) && FMath::IsNearlyEqual(Player->GetCurrentHP(), Expected)
				&& Alert >= MediumAlert - KINDA_SMALL_NUMBER && Chase <= MediumChase + KINDA_SMALL_NUMBER && Chase < Player->GetJogSpeed();
		}
		Instance->SetDifficulty(ENexusDifficulty::Medium);
		bOk &= FMath::IsNearlyEqual(Player->GetMaxHP(), 10.0f);
		Out = FString::Join(Parts, TEXT("; "));
		return bOk;
	}, nullptr, 5.0f, 0.3f);

	Add(TEXT("setup"), TEXT("restore: walls gone, every unit can see again, player back at the start"), [this](FString& Out)
	{
		ClearBlockers();
		for (const TWeakObjectPtr<ANexusEnemyCharacter>& Enemy : Enemies)
		{
			if (Enemy.IsValid())
			{
				SetSight(Enemy.Get(), true);
			}
		}
		SetHeroVisibleToAI(true);
		Hero()->SetGodMode(true);
		return PlaceHero(HeroStart, HeroStartYaw, Out);
	}, nullptr);
}

// ---------------------------------------------------------------------------
// Health pack (HEAL)
// ---------------------------------------------------------------------------

bool UNexusGameplayQASubsystem::PrepareHealthPack(FString& Out)
{
	// The nearest unused pack with open NavMesh ground 3.5 m away on some side
	constexpr float Distance = 350.0f;
	TArray<ANexusHealthPickup*> Packs;
	for (TActorIterator<ANexusHealthPickup> It(GetWorld()); It; ++It)
	{
		if (!It->IsConsumed())
		{
			Packs.Add(*It);
		}
	}
	Packs.Sort([this](const ANexusHealthPickup& A, const ANexusHealthPickup& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), HeroStart) < FVector::DistSquared(B.GetActorLocation(), HeroStart);
	});
	ANexusCharacter* Player = Hero();
	for (ANexusHealthPickup* Candidate : Packs)
	{
		const FVector At = Candidate->GetActorLocation();
		for (int32 Side = 0; Side < 8; ++Side)
		{
			const FVector Dir = FRotator(0.0f, Side * 45.0f, 0.0f).Vector();
			const FVector Wanted = At - Dir * Distance;
			FVector Ground;
			const FVector Knee(0.0f, 0.0f, 50.0f);
			const FVector Chest(0.0f, 0.0f, 130.0f);
			if (!NavPoint(Wanted, Ground, 30.0f) || FMath::Abs(Ground.Z - At.Z) > 30.0f || !ClearLine(Ground + Knee, At + Knee, Player, Candidate)
				|| !ClearLine(Ground + Chest, At + Chest, Player, Candidate))
			{
				continue;
			}
			const UPointLightComponent* Glow = Candidate->FindComponentByClass<UPointLightComponent>();
			if (!Glow || !PlaceHero(Ground, Dir.Rotation().Yaw, Out))
			{
				return false;
			}
			Pack = Candidate;
			PackGlowRest = PackGlowPeak = PackGlowDip = Glow->Intensity;
			Player->SetGodMode(false);
			Player->ApplyDamage(Player->GetCurrentHP() - 0.3f * Player->GetMaxHP(), nullptr, Player->GetActorLocation(), FVector::ZeroVector);
			Out += FString::Printf(TEXT(", %.0f cm from %s"), FVector::Dist2D(Player->GetActorLocation(), At), *Candidate->GetName());
			return true;
		}
	}
	Out = FString::Printf(TEXT("%d unused health packs, none with open ground 3.5 m away"), Packs.Num());
	return false;
}

// ---------------------------------------------------------------------------
// Movement feel (T04)
// ---------------------------------------------------------------------------

void UNexusGameplayQASubsystem::ResetFeel()
{
	FeelDownAt = FeelUpAt = FeelFirstMoveAt = FeelReach90At = FeelStopAt = -1.0f;
	FeelTopSpeed = FeelApex = FeelStartZ = FeelMinZ = FeelMaxZ = 0.0f;
	FeelLandAt = FeelDashStartAt = FeelDashEndAt = FeelResumeSpeed = -1.0f;
	FeelDashPeak = 0.0f;
	bFeelLeftGround = false;
	FeelDashFrom = FeelDashTo = FVector::ZeroVector;
	FeelRecent.Reset();
	FeelLookBefore = 1000.0f;   // not measured yet
	FeelLookAt = -1.0f;
	FeelArmRest = FeelArmExpected = 0.0f;
}

void UNexusGameplayQASubsystem::HoldKey(const FKey& Key, float From, float To)
{
	KeyQueue.Add({ Key, true, Clock + From });
	KeyQueue.Add({ Key, false, Clock + To });
	// The queue is sent front first: keep it in time order when two keys overlap (the dodge step)
	KeyQueue.StableSort([](const FQueuedKey& A, const FQueuedKey& B) { return A.At < B.At; });
}

bool UNexusGameplayQASubsystem::FindRunway(float Length, FVector& OutSpot, float& OutYaw, FString& Out) const
{
	// Open, level ground for Length cm ahead: nothing at knee or chest height, and floor within 3 cm of the start
	// height every 100 cm. Tried on a 500 cm grid out to 30 m from the hero's start, nearest first.
	const ANexusCharacter* Player = Hero();
	TArray<FVector> Origins;
	for (float X = -3000.0f; X <= 3000.0f; X += 500.0f)
	{
		for (float Y = -3000.0f; Y <= 3000.0f; Y += 500.0f)
		{
			Origins.Add(HeroStart + FVector(X, Y, 0.0f));
		}
	}
	Origins.Sort([this](const FVector& A, const FVector& B) { return FVector::DistSquared2D(A, HeroStart) < FVector::DistSquared2D(B, HeroStart); });
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NexusQARunway), false, Player);
	for (const FVector& Origin : Origins)
	{
		FVector Ground;
		if (!NavPoint(Origin, Ground, 400.0f))
		{
			continue;
		}
		// The floor's real height under the start (the NavMesh point floats a few cm above it)
		FHitResult StartFloor;
		if (!GetWorld()->LineTraceSingleByChannel(StartFloor, Ground + FVector(0.0f, 0.0f, 80.0f), Ground - FVector(0.0f, 0.0f, 120.0f), ECC_Visibility, Params))
		{
			continue;
		}
		const float FloorZ = StartFloor.ImpactPoint.Z;
		for (int32 Step = 0; Step < 12; ++Step)
		{
			const float Yaw = HeroStartYaw + 30.0f * Step;
			const FVector Dir = FRotator(0.0f, Yaw, 0.0f).Vector();
			bool bClear = true;
			for (const float Height : { 40.0f, 120.0f })
			{
				const FVector A = Ground + FVector(0.0f, 0.0f, Height);
				if (GetWorld()->LineTraceTestByChannel(A, A + Dir * (Length + 100.0f), ECC_Pawn, Params))
				{
					bClear = false;
					break;
				}
			}
			for (float Along = 100.0f; bClear && Along <= Length; Along += 100.0f)
			{
				const FVector P = Ground + Dir * Along;
				FHitResult Floor;
				if (!GetWorld()->LineTraceSingleByChannel(Floor, P + FVector(0.0f, 0.0f, 80.0f), P - FVector(0.0f, 0.0f, 120.0f), ECC_Visibility, Params)
					|| FMath::Abs(Floor.ImpactPoint.Z - FloorZ) > 3.0f)
				{
					bClear = false;
				}
			}
			if (bClear)
			{
				OutSpot = Ground;
				OutYaw = Yaw;
				Out = FString::Printf(TEXT("runway of %.0f m from %s heading %.0f deg"), Length / 100.0f, *Ground.ToCompactString(), FRotator::NormalizeAxis(Yaw));
				return true;
			}
		}
	}
	Out = FString::Printf(TEXT("no open, level runway of %.0f m within 30 m of the start"), Length / 100.0f);
	return false;
}

// ---------------------------------------------------------------------------
// Probes
// ---------------------------------------------------------------------------

UNexusGameplayQASubsystem::FProbe UNexusGameplayQASubsystem::PromptIs(TFunction<const AActor*()> Target)
{
	return [this, Target](FString& Out)
	{
		const AActor* Actor = Target();
		const INexusInteractable* Interactable = Cast<INexusInteractable>(Actor);
		const FString Want = Interactable ? Interactable->GetInteractionPrompt().ToString() : FString();
		const FString Got = PromptShown();
		Out = FString::Printf(TEXT("prompt \"%s\", focus %s"), *Got, *GetNameSafe(Focused()));
		return Actor && !Want.IsEmpty() && Got == Want && Focused() == Actor;
	};
}

UNexusGameplayQASubsystem::FProbe UNexusGameplayQASubsystem::NoPrompt(float After)
{
	return [this, After](FString& Out)
	{
		Out = FString::Printf(TEXT("prompt \"%s\", focus %s"), *PromptShown(), *GetNameSafe(Focused()));
		return Elapsed() >= After && PromptShown().IsEmpty() && Focused() == nullptr;
	};
}

UNexusGameplayQASubsystem::FProbe UNexusGameplayQASubsystem::Hold(float Seconds, FProbe StillOk)
{
	return [this, Seconds, StillOk](FString& Out)
	{
		if (!StillOk(Out))
		{
			bFailNow = true;
			return false;
		}
		return Elapsed() >= Seconds;
	};
}

UNexusGameplayQASubsystem::FProbe UNexusGameplayQASubsystem::MidLeg(TFunction<const ANexusSecurityDrone*()> Drone, float SecondsLeft)
{
	return [this, Drone, SecondsLeft](FString& Out)
	{
		const ANexusSecurityDrone* Unit = Drone();
		FVector Dir;
		const bool bReady = Unit && IsMidLeg(Unit, SecondsLeft, Dir);
		Out = Unit ? FString::Printf(TEXT("drone %s at %.0f cm/s"), StateName(StateOf(Unit)), Unit->GetVelocity().Size2D()) : FString(TEXT("drone missing"));
		return bReady;
	};
}

// ---------------------------------------------------------------------------
// World
// ---------------------------------------------------------------------------

ANexusPlayerController* UNexusGameplayQASubsystem::PC() const
{
	return GetWorld() ? Cast<ANexusPlayerController>(GetWorld()->GetFirstPlayerController()) : nullptr;
}

ANexusCharacter* UNexusGameplayQASubsystem::Hero() const
{
	const ANexusPlayerController* Controller = PC();
	return Controller ? Cast<ANexusCharacter>(Controller->GetPawn()) : nullptr;
}

FString UNexusGameplayQASubsystem::PromptShown() const
{
	const ANexusPlayerController* Controller = PC();
	const UNexusHUDWidget* HUD = Controller ? Controller->GetHUDWidget() : nullptr;
	return HUD ? HUD->GetPromptText().ToString() : FString();
}

AActor* UNexusGameplayQASubsystem::Focused() const
{
	const ANexusCharacter* Player = Hero();
	return Player && Player->GetInteraction() ? Player->GetInteraction()->GetFocusedActor() : nullptr;
}

bool UNexusGameplayQASubsystem::FindFixtures(FString& Out)
{
	ANexusCharacter* Player = Hero();
	const ANexusPlayerController* Controller = PC();
	if (!Player || !Controller || !Controller->GetHUDWidget())
	{
		Out = TEXT("no hero or HUD yet");
		return false;
	}
	if (const UNexusWarmupComponent* Warmup = Controller->FindComponentByClass<UNexusWarmupComponent>(); Warmup && !Warmup->IsSceneReady())
	{
		Out = TEXT("district still warming up");
		return false;
	}

	UWorld* World = GetWorld();
	TArray<ANexusPowerNode*> Nodes;
	for (TActorIterator<ANexusPowerNode> It(World); It; ++It)
	{
		Nodes.Add(*It);
	}
	const FVector From = Player->GetActorLocation();
	Nodes.Sort([From](const ANexusPowerNode& A, const ANexusPowerNode& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), From) < FVector::DistSquared(B.GetActorLocation(), From);
	});
	Terminal = nullptr;
	for (TActorIterator<ANexusInfoTerminal> It(World); It; ++It)
	{
		if (It->bIsBriefing)
		{
			Terminal = *It;
			break;
		}
	}
	TArray<ANexusSecurityDrone*> Drones;
	int32 Robots = 0;
	Enemies.Reset();
	for (TActorIterator<ANexusEnemyCharacter> It(World); It; ++It)
	{
		if (It->IsDead())
		{
			continue;
		}
		Enemies.Add(*It);
		if (ANexusSecurityDrone* Drone = Cast<ANexusSecurityDrone>(*It))
		{
			Drones.Add(Drone);
		}
		else
		{
			++Robots;
		}
	}
	// The drone with the widest route is measured: it has the most open ground around it
	auto RouteArea = [](const ANexusEnemyCharacter* Enemy)
	{
		const ANexusPatrolRoute* Route = Enemy ? Enemy->GetPatrolRoute() : nullptr;
		if (!Route || Route->NumPoints() == 0)
		{
			return 0.0f;
		}
		FBox Box(ForceInit);
		for (int32 i = 0; i < Route->NumPoints(); ++i)
		{
			Box += Route->GetPoint(i);
		}
		return static_cast<float>(Box.GetSize().X * Box.GetSize().Y);
	};
	Drones.Sort([&RouteArea](const ANexusSecurityDrone& A, const ANexusSecurityDrone& B) { return RouteArea(&A) > RouteArea(&B); });

	Out = FString::Printf(TEXT("%d stations, briefing terminal %s, %d drones, %d robots, player at %s"), Nodes.Num(),
		Terminal.IsValid() ? TEXT("found") : TEXT("MISSING"), Drones.Num(), Robots, *From.ToCompactString());
	if (Nodes.Num() != 3 || !Terminal.IsValid() || Drones.Num() != 2 || Robots != 2 || Nodes[0]->GetState() != ENexusPowerNodeState::Inactive)
	{
		return false;
	}
	Station = Nodes[0];
	TestDrone = Drones[0];
	OtherDrone = Drones[1];
	Out += FString::Printf(TEXT("; station %s, measured drone %s, lane drone %s"), *Station->GetName(), *TestDrone->GetName(), *OtherDrone->GetName());

	Player->SetGodMode(true);
	HeroStart = Player->GetActorLocation();
	HeroStartYaw = Player->GetActorRotation().Yaw;
	SetHeroVisibleToAI(false);   // the interaction and patrol checks must not be disturbed by an alerted unit
	return true;
}

// ---------------------------------------------------------------------------
// Placement
// ---------------------------------------------------------------------------

bool UNexusGameplayQASubsystem::NavPoint(const FVector& Near, FVector& Out, float Radius) const
{
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation Location;
	if (Nav && Nav->ProjectPointToNavigation(Near, Location, FVector(Radius, Radius, 600.0f)))
	{
		Out = Location.Location;
		return true;
	}
	return false;
}

bool UNexusGameplayQASubsystem::PlaceHero(const FVector& Ground, float Yaw, FString& Out)
{
	ANexusCharacter* Player = Hero();
	if (!Player)
	{
		Out = TEXT("no hero");
		return false;
	}
	FVector Spot;
	if (!NavPoint(Ground, Spot))
	{
		Out = FString::Printf(TEXT("no NavMesh near %s"), *Ground.ToCompactString());
		return false;
	}
	if (ANexusPlayerController* Controller = PC())
	{
		Controller->StopMovement();
	}
	Player->GetCharacterMovement()->StopMovementImmediately();
	const FRotator Rotation(0.0f, Yaw, 0.0f);
	const FVector Location = Spot + FVector(0.0f, 0.0f, Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0f);
	if (!Player->TeleportTo(Location, Rotation))
	{
		Player->SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::TeleportPhysics);
	}
	Player->SetActorRotation(Rotation);
	if (ANexusPlayerController* Controller = PC())
	{
		Controller->SetControlRotation(FRotator(-12.0f, Yaw, 0.0f));
	}
	Out = FString::Printf(TEXT("player at %s facing %.0f deg"), *Player->GetActorLocation().ToCompactString(), FRotator::NormalizeAxis(Yaw));
	return true;
}

void UNexusGameplayQASubsystem::FaceHeroTo(const FVector& Point)
{
	ANexusCharacter* Player = Hero();
	if (!Player)
	{
		return;
	}
	const float Yaw = (Point - Player->GetActorLocation()).Rotation().Yaw;
	Player->SetActorRotation(FRotator(0.0f, Yaw, 0.0f));
	if (ANexusPlayerController* Controller = PC())
	{
		Controller->SetControlRotation(FRotator(-12.0f, Yaw, 0.0f));
	}
}

bool UNexusGameplayQASubsystem::ClearLine(const FVector& From, const FVector& To, const AActor* IgnoreA, const AActor* IgnoreB) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NexusQALine), false);
	if (IgnoreA)
	{
		Params.AddIgnoredActor(IgnoreA);
	}
	if (IgnoreB)
	{
		Params.AddIgnoredActor(IgnoreB);
	}
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params);
}

AActor* UNexusGameplayQASubsystem::LaserBlocker(const ANexusSecurityDrone* Drone) const
{
	const ANexusCharacter* Player = Hero();
	return Player ? LaserBlockerAt(Drone, Player->GetActorLocation() + FVector(0.0f, 0.0f, 30.0f)) : nullptr;
}

AActor* UNexusGameplayQASubsystem::LaserBlockerAt(const ANexusSecurityDrone* Drone, const FVector& Chest) const
{
	const ANexusCharacter* Player = Hero();
	if (!Drone || !Player)
	{
		return nullptr;
	}
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NexusQALaser), false, Drone);
	Params.AddIgnoredActor(Player);
	FHitResult Hit;
	const FVector Eye = EyeOf(Drone);
	return GetWorld()->LineTraceSingleByObjectType(Hit, Eye, Chest, Objects, Params) ? Hit.GetActor() : nullptr;
}

bool UNexusGameplayQASubsystem::FindSpotAhead(const ANexusSecurityDrone* Drone, FVector& OutSpot, FString& Out) const
{
	FVector Dir = Drone->GetActorForwardVector().GetSafeNormal2D();
	if (!IsMidLeg(Drone, 4.0f, Dir))
	{
		Out = FString::Printf(TEXT("drone %s at %.0f cm/s, not on a long straight stretch"), StateName(StateOf(Drone)), Drone->GetVelocity().Size2D());
		return false;
	}
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Dir);
	const FVector Eye = EyeOf(Drone);
	FString Rejected;
	for (const float Distance : { 1100.0f, 1000.0f, 1200.0f, 900.0f })
	{
		for (const float Lateral : { 0.0f, 250.0f, -250.0f, 500.0f, -500.0f })
		{
			FVector Spot;
			if (!NavPoint(Drone->GetActorLocation() + Dir * Distance + Side * Lateral, Spot, 120.0f))
			{
				continue;
			}
			const FVector Chest = Spot + FVector(0.0f, 0.0f, 120.0f);   // standing capsule centre (about 90 cm) + the laser's 30 cm
			const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Dir, (Spot - Drone->GetActorLocation()).GetSafeNormal2D()), -1.0f, 1.0f)));
			if (Angle > 30.0f || !ClearLine(Eye, Spot + FVector(0.0f, 0.0f, 90.0f), Drone, Hero()))
			{
				continue;
			}
			if (const AActor* Blocker = LaserBlockerAt(Drone, Chest))
			{
				Rejected = Blocker->GetName();
				continue;   // seen but not hittable (e.g. the locked gateway's barrier stops the laser, not the sight)
			}
			OutSpot = Spot;
			Out = FString::Printf(TEXT("spot %.0f cm ahead, %.0f cm to the side"), Distance, Lateral);
			return true;
		}
	}
	Out = Rejected.IsEmpty() ? FString(TEXT("no open spot ahead")) : FString::Printf(TEXT("spots ahead would be shielded by %s"), *Rejected);
	return false;
}

void UNexusGameplayQASubsystem::SpawnBlocker(const FVector& Center, const FVector& Extent, const FRotator& Rotation)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* Wall = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Rotation, Center), Params);
	if (!Wall)
	{
		return;
	}
	UBoxComponent* Box = NewObject<UBoxComponent>(Wall, TEXT("QAWall"));
	Box->SetMobility(EComponentMobility::Movable);
	Box->SetCanEverAffectNavigation(false);   // a surprise obstacle: the NavMesh does not know about it
	Box->SetBoxExtent(Extent);
	Box->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Wall->SetRootComponent(Box);
	Box->RegisterComponent();
	Wall->SetActorTransform(FTransform(Rotation, Center));
	Blockers.Add(Wall);
}

void UNexusGameplayQASubsystem::ClearBlockers()
{
	for (const TWeakObjectPtr<AActor>& Wall : Blockers)
	{
		if (Wall.IsValid())
		{
			Wall->Destroy();
		}
	}
	Blockers.Reset();
}

// ---------------------------------------------------------------------------
// Input: the same entry points real key presses use
// ---------------------------------------------------------------------------

void UNexusGameplayQASubsystem::PressKey(const FKey& Key)
{
	KeyQueue.Add({ Key, true, Clock + 0.02f });
	KeyQueue.Add({ Key, false, Clock + 0.14f });
}

void UNexusGameplayQASubsystem::SendKey(const FKey& Key, bool bDown)
{
	// 1. Slate, when the game viewport has keyboard focus: the route a key press from Windows takes
	if (FSlateApplication::IsInitialized() && GEngine && GEngine->GameViewport)
	{
		const TSharedPtr<SViewport> Viewport = GEngine->GameViewport->GetGameViewportWidget();
		const uint32* KeyCode = nullptr;
		const uint32* CharCode = nullptr;
		FInputKeyManager::Get().GetCodesFromKey(Key, KeyCode, CharCode);
		// A zero-sized scene viewport (no rendering: -nullrhi) takes Slate key events without passing them on
		// (FSceneViewport::OnKeyDown), so Slate is only used when the game is actually drawn
		const FViewport* SceneViewport = GEngine->GameViewport->Viewport;
		const bool bDrawn = SceneViewport && SceneViewport->GetSizeXY().X > 0 && SceneViewport->GetSizeXY().Y > 0;
		if (bDrawn && Viewport.IsValid() && (Viewport->HasKeyboardFocus() || Viewport->HasFocusedDescendants()) && (KeyCode || CharCode))
		{
			// As Windows sends it: a letter key arrives with its virtual-key code, which for A-Z equals the upper-case
			// character (the engine's key map lists letters by character only, so GetCodesFromKey gives no key code)
			const uint32 Char = CharCode ? *CharCode : 0;
			const int32 Code = KeyCode ? static_cast<int32>(*KeyCode) : static_cast<int32>(Char);
			const NexusDev::FSyntheticInputScope Synthetic;   // not real desktop input, for the UI flow's watcher
			const bool bHandled = bDown ? FSlateApplication::Get().OnKeyDown(Code, Char, false) : FSlateApplication::Get().OnKeyUp(Code, Char, false);
			if (bHandled)
			{
				InputRoute = TEXT("Slate key event to the focused game viewport");
				return;
			}
		}
	}
	// 2. The game viewport client, which Slate's viewport widget calls
	const FInputDeviceId Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
	if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
	{
		GEngine->GameViewport->InputKey(FInputKeyEventArgs(GEngine->GameViewport->Viewport, Device, Key, bDown ? IE_Pressed : IE_Released, FPlatformTime::Cycles64()));
		InputRoute = TEXT("game viewport client InputKey (not through Slate: the game is not drawn, the viewport has no keyboard focus, or no widget took the key)");
		return;
	}
	// 3. Headless without a viewport: the player controller's input stack, where Enhanced Input reads keys
	if (ANexusPlayerController* Controller = PC())
	{
		Controller->InputKey(FInputKeyEventArgs(nullptr, Device, Key, bDown ? IE_Pressed : IE_Released, FPlatformTime::Cycles64()));
		InputRoute = TEXT("player controller InputKey (no viewport)");
	}
}

// ---------------------------------------------------------------------------
// Enemies
// ---------------------------------------------------------------------------

ANexusSecurityAIController* UNexusGameplayQASubsystem::AIOf(const ANexusEnemyCharacter* Enemy) const
{
	return Enemy ? Cast<ANexusSecurityAIController>(Enemy->GetController()) : nullptr;
}

ENexusAIState UNexusGameplayQASubsystem::StateOf(const ANexusEnemyCharacter* Enemy) const
{
	const ANexusSecurityAIController* AI = AIOf(Enemy);
	return AI ? AI->GetAIState() : ENexusAIState::Idle;
}

FVector UNexusGameplayQASubsystem::EyeOf(const ANexusEnemyCharacter* Enemy) const
{
	FVector Location;
	FRotator Rotation;
	Enemy->GetActorEyesViewPoint(Location, Rotation);
	return Location;
}

void UNexusGameplayQASubsystem::SetHeroVisibleToAI(bool bVisible)
{
	// The security AI and the laser only react to actors tagged "Player"
	if (ANexusCharacter* Player = Hero())
	{
		if (bVisible)
		{
			Player->Tags.AddUnique(FName(TEXT("Player")));
		}
		else
		{
			Player->Tags.Remove(FName(TEXT("Player")));
		}
	}
}

void UNexusGameplayQASubsystem::SetSight(ANexusEnemyCharacter* Enemy, bool bEnabled)
{
	ANexusSecurityAIController* AI = AIOf(Enemy);
	if (UAIPerceptionComponent* Perception = AI ? AI->GetPerceptionComponent() : nullptr)
	{
		Perception->SetSenseEnabled(UAISense_Sight::StaticClass(), bEnabled);
	}
}

bool UNexusGameplayQASubsystem::IsMidLeg(const ANexusEnemyCharacter* Enemy, float MinSecondsLeft, FVector& OutDir) const
{
	if (!Enemy)
	{
		return false;
	}
	const FVector Velocity = Enemy->GetVelocity();
	const float Speed = Velocity.Size2D();
	if (Speed < 100.0f || StateOf(Enemy) != ENexusAIState::Patrol)
	{
		return false;
	}
	OutDir = Velocity.GetSafeNormal2D();
	const ANexusPatrolRoute* Route = Enemy->GetPatrolRoute();
	const ANexusSecurityAIController* AI = AIOf(Enemy);
	if (!Route || Route->NumPoints() == 0 || !AI)
	{
		return MinSecondsLeft <= 0.0f;
	}
	const float Left = FVector::Dist2D(Enemy->GetActorLocation(), Route->GetPoint(AI->GetPatrolIndex()));
	return Left / Speed >= MinSecondsLeft;
}

int32 UNexusGameplayQASubsystem::WaypointNear(const ANexusEnemyCharacter* Enemy, float Radius) const
{
	const ANexusPatrolRoute* Route = Enemy ? Enemy->GetPatrolRoute() : nullptr;
	if (!Route)
	{
		return INDEX_NONE;
	}
	int32 Best = INDEX_NONE;
	float BestDistance = Radius;
	for (int32 i = 0; i < Route->NumPoints(); ++i)
	{
		const float Distance = FVector::Dist2D(Enemy->GetActorLocation(), Route->GetPoint(i));
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = i;
		}
	}
	return Best;
}

UNexusGameplayQASubsystem::FPatrolTrack UNexusGameplayQASubsystem::MakeTrack(ANexusEnemyCharacter* Enemy) const
{
	FPatrolTrack Track;
	Track.Enemy = Enemy;
	Track.Home = Enemy ? Enemy->GetActorLocation() : FVector::ZeroVector;
	if (const ANexusPatrolRoute* Route = Enemy ? Enemy->GetPatrolRoute() : nullptr)
	{
		for (int32 i = 0; i < Route->NumPoints(); ++i)
		{
			Track.Points.Add(Route->GetPoint(i));
		}
	}
	return Track;
}

void UNexusGameplayQASubsystem::UpdateTrack(FPatrolTrack& Track, float DeltaTime)
{
	const ANexusEnemyCharacter* Enemy = Track.Enemy.Get();
	if (!Enemy)
	{
		Track.Problems.AddUnique(TEXT("unit gone"));
		return;
	}
	const ENexusAIState State = StateOf(Enemy);
	if (Track.Points.Num() == 0)
	{
		// A guard without a route turns on the spot and stays at its post
		Track.MaxFromHome = FMath::Max(Track.MaxFromHome, static_cast<float>(FVector::Dist2D(Enemy->GetActorLocation(), Track.Home)));
		if (State != ENexusAIState::Idle)
		{
			Track.Problems.AddUnique(FString::Printf(TEXT("state %s"), StateName(State)));
		}
		if (Track.MaxFromHome > 300.0f)
		{
			Track.Problems.AddUnique(TEXT("left its post"));
		}
		return;
	}
	if (State != ENexusAIState::Patrol)
	{
		Track.Problems.AddUnique(FString::Printf(TEXT("state %s"), StateName(State)));
	}
	// Arrivals come from the AI's own progression: it moves on to the next waypoint (its patrol index goes up by one)
	// after reaching the current one or after giving up on it. Reaching = coming within 1.7 m before moving on; a
	// NavMesh path may pass near other waypoints on the way, so positions alone would mis-order the visits.
	const int32 Count = Track.Points.Num();
	const ANexusSecurityAIController* AI = AIOf(Enemy);
	if (!AI)
	{
		Track.Problems.AddUnique(TEXT("no AI controller"));
		return;
	}
	const int32 Target = AI->GetPatrolIndex() % Count;
	if (Target != Track.Target)
	{
		if (Track.Target != INDEX_NONE)
		{
			Track.Targets += FString::Printf(TEXT("%s%d:%.0f"), Track.Targets.IsEmpty() ? TEXT("") : TEXT(" "), Track.Target, Track.Closest);
			if (Target != (Track.Target + 1) % Count)
			{
				Track.Problems.AddUnique(FString::Printf(TEXT("jumped from waypoint %d to %d"), Track.Target, Target));
			}
			if (Track.Closest <= 170.0f)
			{
				if (Track.FirstAt < 0.0f)
				{
					Track.FirstAt = Clock;
				}
				++Track.Good;   // arrivals; Count + 1 arrivals = back at the first one = a full loop
				if (Track.Good == Count + 1)
				{
					Track.LoopSeconds = Clock - Track.FirstAt;
				}
				Track.Sequence += FString::Printf(TEXT("%s%d"), Track.Sequence.IsEmpty() ? TEXT("") : TEXT("->"), Track.Target);
			}
			else
			{
				Track.Problems.AddUnique(FString::Printf(TEXT("moved on from waypoint %d without reaching it (closest %.0f cm)"), Track.Target, Track.Closest));
			}
		}
		Track.Target = Target;
		Track.Closest = TNumericLimits<float>::Max();
	}
	Track.Closest = FMath::Min(Track.Closest, static_cast<float>(FVector::Dist2D(Enemy->GetActorLocation(), Track.Points[Target])));
	const int32 Near = WaypointNear(Enemy);

	// A stop away from every waypoint (waypoints have a 1-2 s pause) is a stall
	if (Enemy->GetVelocity().Size2D() < 15.0f && Near == INDEX_NONE)
	{
		Track.Stall += DeltaTime;
		if (Track.Stall > 4.0f)
		{
			Track.Problems.AddUnique(FString::Printf(TEXT("stalled over 4 s at %s"), *Enemy->GetActorLocation().ToCompactString()));
		}
	}
	else
	{
		Track.Stall = 0.0f;
	}
}

FString UNexusGameplayQASubsystem::DescribeTrack(const FPatrolTrack& Track) const
{
	const ANexusEnemyCharacter* Enemy = Track.Enemy.Get();
	const FString Name = Enemy ? Enemy->GetName() : FString(TEXT("(gone)"));
	if (Track.Points.Num() == 0)
	{
		return FString::Printf(TEXT("%s (no route): %s, at most %.0f cm from its post%s"), *Name, StateName(StateOf(Enemy)), Track.MaxFromHome, *JoinProblems(Track.Problems));
	}
	return FString::Printf(TEXT("%s: %d waypoints, visited %s%s (targets left, index:closest cm: %s)%s"), *Name, Track.Points.Num(),
		Track.Sequence.IsEmpty() ? TEXT("none yet") : *Track.Sequence, Track.LoopSeconds >= 0.0f ? *FString::Printf(TEXT(", full loop in %.1f s"), Track.LoopSeconds) : TEXT(""),
		Track.Targets.IsEmpty() ? TEXT("none yet") : *Track.Targets, *JoinProblems(Track.Problems));
}

void UNexusGameplayQASubsystem::UpdateMonitor()
{
	const ANexusSecurityDrone* Drone = TestDrone.Get();
	if (!Drone)
	{
		return;
	}
	const ENexusAIState State = StateOf(Drone);
	if (State != LastState)
	{
		Marks.Add({ Clock, State });
		LastState = State;
	}
	if (State == ENexusAIState::Pursue)
	{
		MaxPursueSpeed = FMath::Max(MaxPursueSpeed, static_cast<float>(Drone->GetVelocity().Size2D()));
	}
}

float UNexusGameplayQASubsystem::EntryTime(ENexusAIState State, float After) const
{
	if (After < 0.0f)
	{
		return -1.0f;
	}
	for (const FStateMark& M : Marks)
	{
		if (M.State == State && M.Time >= After)
		{
			return M.Time;
		}
	}
	return -1.0f;
}

float UNexusGameplayQASubsystem::LastEntry(ENexusAIState State) const
{
	for (int32 i = Marks.Num() - 1; i >= 0; --i)
	{
		if (Marks[i].State == State)
		{
			return Marks[i].Time;
		}
	}
	return -1.0f;
}

float UNexusGameplayQASubsystem::NextMarkAfter(float After, ENexusAIState& OutState) const
{
	for (const FStateMark& M : Marks)
	{
		if (M.Time > After)
		{
			OutState = M.State;
			return M.Time;
		}
	}
	return -1.0f;
}

// ---------------------------------------------------------------------------
// Reporting
// ---------------------------------------------------------------------------

void UNexusGameplayQASubsystem::Record(const FString& Line)
{
	Report.Add(FString::Printf(TEXT("[%6.1f s] %s"), Clock, *Line));
	UE_LOG(LogNexus, Display, TEXT("NEXUS_GAMEPLAYQA: %s"), *Line);
	if (const UNexusGameInstance* Instance = UNexusGameInstance::Get(this))
	{
		Instance->Trace(TEXT("gameplayqa: ") + Line);
	}
	WriteResult(nullptr);
}

FString UNexusGameplayQASubsystem::TallyText() const
{
	TArray<FString> Parts;
	for (const TPair<FString, FIntPoint>& Pair : Tally)
	{
		Parts.Add(FString::Printf(TEXT("%s %d/%d"), *Pair.Key, Pair.Value.X, Pair.Value.X + Pair.Value.Y));
	}
	return FString::Join(Parts, TEXT(", "));
}

void UNexusGameplayQASubsystem::WriteResult(const TCHAR* Result)
{
	if (Result)
	{
		LastResult = Result;
	}
	FString Text = FString::Printf(TEXT("result=%s\nbuild=%s\nmap=%s\nsteps_passed=%d/%d\nfailures=%d\ngame_seconds=%.1f\nreal_seconds=%.1f\ninput_route=%s\ntests=%s\n--- steps\n"),
		*LastResult, LexToString(FApp::GetBuildConfiguration()), GetWorld() ? *GetWorld()->GetMapName() : TEXT("?"), Passed, Steps.Num(), Failures, Clock,
		FPlatformTime::Seconds() - StartReal, *InputRoute, *TallyText());
	for (const FString& Line : Report)
	{
		Text += Line + TEXT("\n");
	}
	FFileHelper::SaveStringToFile(Text, *ResultPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

void UNexusGameplayQASubsystem::Shot(const FString& Name) const
{
	if (bShots)
	{
		FScreenshotRequest::RequestScreenshot(Name, true, false);
	}
}
