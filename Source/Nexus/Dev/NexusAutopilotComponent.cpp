// NEXUS: Beyond the Future

#include "NexusAutopilotComponent.h"
#include "NexusCharacter.h"
#include "NexusInteractable.h"
#include "NexusInteractionComponent.h"
#include "NexusPowerNode.h"
#include "NexusInfoTerminal.h"
#include "NexusGateway.h"
#include "NexusObjectiveSubsystem.h"
#include "Nexus.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Blueprint/AIBlueprintHelperLibrary.h"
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

	UE_LOG(LogNexus, Log, TEXT("NEXUS_AUTOPILOT: enabled (quit=%d, shots every %.1fs)"), bQuitWhenDone ? 1 : 0, ShotInterval);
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

	switch (Step)
	{
	case EStep::Starting:
		if (Hero && StepTime > 2.0f)
		{
			Hero->SetGodMode(true);
			BuildPlan();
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
		}
		if (StepTime > 150.0f)
		{
			Finish(false, FString::Printf(TEXT("could not reach %s (%.0f cm away)"), *TargetActor->GetName(), Dist));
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
			Finish(false, FString::Printf(TEXT("could not interact with %s (focus: %s)"), *TargetActor->GetName(), *GetNameSafe(Hero->GetInteraction()->GetFocusedActor())));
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
	TakeScreenshot(TEXT("endscreen"));
	const bool bAllNodes = Stats.NodesTotal > 0 && Stats.NodesActivated == Stats.NodesTotal;
	Finish(bAllNodes, FString::Printf(TEXT("end screen shown; nodes %d/%d, logs %d/%d, mission time %.1fs"),
		Stats.NodesActivated, Stats.NodesTotal, Stats.LogsFound, Stats.LogsTotal, Stats.ElapsedSeconds));
}

void UNexusAutopilotComponent::Finish(bool bPass, const FString& Reason)
{
	Step = EStep::Done;
	UE_LOG(LogNexus, Display, TEXT("NEXUS_AUTOPILOT RESULT: %s after %.1fs - %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), TotalTime, *Reason);
	if (bQuitWhenDone)
	{
		FTimerHandle Handle;
		GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, bPass]()
		{
			FPlatformMisc::RequestExitWithStatus(false, bPass ? 0 : 1);
		}), 2.0f, false);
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
