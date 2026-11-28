// NEXUS: Beyond the Future

#include "NexusPlayerController.h"
#include "NexusInputSubsystem.h"
#include "NexusCharacter.h"
#include "NexusGameMode.h"
#include "NexusHUDWidget.h"
#include "NexusPauseMenuWidget.h"
#include "NexusEndScreenWidget.h"
#include "NexusGameInstance.h"
#include "NexusAutopilotComponent.h"
#include "NexusWarmupComponent.h"
#include "Nexus.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedInputComponent.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/UserWidget.h"
#include "Misc/CommandLine.h"

ANexusPlayerController::ANexusPlayerController()
{
	Autopilot = CreateDefaultSubobject<UNexusAutopilotComponent>(TEXT("Autopilot"));
	Warmup = CreateDefaultSubobject<UNexusWarmupComponent>(TEXT("Warmup"));
	Warmup->FadeInTime = 2.0f;
	Warmup->bPauseWhileWarming = true;
}

void ANexusPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalPlayerController())
	{
		HUDWidget = CreateWidget<UNexusHUDWidget>(this, UNexusHUDWidget::StaticClass());
		if (HUDWidget)
		{
			HUDWidget->AddToViewport(0);
			if (APawn* CurrentPawn = GetPawn())
			{
				HUDWidget->BindToCharacter(Cast<ANexusCharacter>(CurrentPawn));
			}
		}
		ApplyGameInputMode();

		// Over the warm-up's black hold: the sector's title card (ADR-024), dismissed when the scene is ready
		if (!Warmup->IsSceneReady())
		{
			LoadingCard = CreateWidget<UNexusLoadingCardWidget>(this, UNexusLoadingCardWidget::StaticClass());
			if (LoadingCard)
			{
				LoadingCard->AddToViewport(60);
			}
		}

		// The warm-up gate fades in; the intro title waits until the level is actually visible
		Warmup->WhenSceneReady(FSimpleDelegate::CreateWeakLambda(this, [this]()
		{
			if (LoadingCard)
			{
				LoadingCard->Dismiss();
				LoadingCard = nullptr;
			}
			const UNexusGameInstance* GI = UNexusGameInstance::Get(this);
			const FNexusCampaignLevel* Level = GI ? GI->GetCurrentLevel() : nullptr;
			const FText Title = Level ? FText::FromString(Level->Title.ToUpper()) : NSLOCTEXT("Nexus", "IntroTitle", "NEXUS RESEARCH DISTRICT");
			const FText Sub = Level && !Level->Intro.IsEmpty() ? FText::FromString(Level->Intro)
				: NSLOCTEXT("Nexus", "IntroSub", "Power grid offline. Security system still active.");
			ShowBanner(Title, Sub, 5.0f);
		}));
	}
}

void ANexusPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	const UNexusInputSubsystem* Actions = UNexusInputSubsystem::Get(this);
	if (!IsLocalPlayerController() || !Actions)
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->ClearAllMappings();
		Subsystem->AddMappingContext(Actions->GameplayContext, 0);
	}

	if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent))
	{
		Input->BindAction(Actions->PauseAction, ETriggerEvent::Started, this, &ANexusPlayerController::HandlePauseAction);
	}
}

void ANexusPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (InPawn)
	{
		InPawn->OnDestroyed.AddUniqueDynamic(this, &ANexusPlayerController::OnPawnDestroyed);
	}
	if (HUDWidget)
	{
		HUDWidget->BindToCharacter(Cast<ANexusCharacter>(InPawn));
	}
}

void ANexusPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bMissionEnded = true; // never respawn during level teardown
	Super::EndPlay(EndPlayReason);
}

void ANexusPlayerController::InitRespawnTransform(const FTransform& Transform)
{
	if (!bHasRespawnTransform)
	{
		SetRespawnTransform(Transform);
	}
}

void ANexusPlayerController::SetRespawnTransform(const FTransform& Transform)
{
	RespawnTransform = Transform;
	bHasRespawnTransform = true;
}

void ANexusPlayerController::OnPawnDestroyed(AActor* DestroyedActor)
{
	UWorld* World = GetWorld();
	if (bMissionEnded || !World || World->bIsTearingDown)
	{
		return;
	}
	ANexusGameMode* GM = World->GetAuthGameMode<ANexusGameMode>();
	if (!GM || GM->IsMissionComplete())
	{
		return;
	}

	UClass* PawnClass = GM->GetDefaultPawnClassForController(this);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	if (APawn* NewPawn = World->SpawnActor<APawn>(PawnClass, RespawnTransform, Params))
	{
		Possess(NewPawn);
		SetControlRotation(RespawnTransform.Rotator());
		GM->NotifyPlayerRespawned();
		ShowBanner(NSLOCTEXT("Nexus", "Rebooted", "SYSTEMS REBOOTED"), NSLOCTEXT("Nexus", "RebootedSub", "Restored at last checkpoint"), 2.5f);
		UE_LOG(LogNexus, Log, TEXT("Player respawned at %s"), *RespawnTransform.GetLocation().ToCompactString());
	}
	else
	{
		UE_LOG(LogNexus, Error, TEXT("Failed to respawn player at %s"), *RespawnTransform.GetLocation().ToCompactString());
	}
}

void ANexusPlayerController::ShowBanner(const FText& Title, const FText& Subtitle, float Duration)
{
	if (HUDWidget)
	{
		HUDWidget->ShowBanner(Title, Subtitle, Duration);
	}
}

void ANexusPlayerController::ShowTerminal(AActor* Source, const FText& Title, const FText& Body)
{
	if (HUDWidget)
	{
		HUDWidget->ShowTerminal(Source, Title, Body);
	}
}

void ANexusPlayerController::BeginCinematic()
{
	bInCinematic = true;
	if (ANexusCharacter* Hero = Cast<ANexusCharacter>(GetPawn()))
	{
		Hero->SetInputLocked(true);
	}
	if (HUDWidget)
	{
		HUDWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void ANexusPlayerController::ShowEndScreen(const FNexusMissionStats& Stats)
{
	bMissionEnded = true;
	// The campaign records the level (progress, best time, run totals) and says which screen this is (ADR-024)
	FNexusLevelResult Result;
	Result.Stats = Stats;
	Result.RunTotals = Stats;
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		Result = GI->RecordLevelComplete(Stats);
	}
	if (!EndWidget)
	{
		EndWidget = CreateWidget<UNexusEndScreenWidget>(this, UNexusEndScreenWidget::StaticClass());
	}
	if (EndWidget)
	{
		EndWidget->SetResult(Result);
		EndWidget->AddToViewport(50);
		EndWidget->EnterMenuInput();
	}
	if (PlayerCameraManager)
	{
		PlayerCameraManager->StopCameraFade();
	}
	if (Autopilot)
	{
		Autopilot->NotifyEndScreenShown(Result);
	}
}

bool ANexusPlayerController::PressEndScreenPrimary()
{
	if (EndWidget && EndWidget->IsInViewport())
	{
		EndWidget->PressPrimary();
		return true;
	}
	return false;
}

void ANexusPlayerController::HandlePauseAction()
{
	TogglePause();
}

void ANexusPlayerController::TogglePause()
{
	if (bInCinematic || bMissionEnded || (Warmup && !Warmup->IsSceneReady()))
	{
		return;   // the warm-up owns the pause until the district is visible
	}
	if (IsPaused())
	{
		ResumeGame();
		return;
	}

	if (!PauseWidget)
	{
		PauseWidget = CreateWidget<UNexusPauseMenuWidget>(this, UNexusPauseMenuWidget::StaticClass());
	}
	if (PauseWidget && SetPause(true))
	{
		PauseWidget->AddToViewport(40);
		PauseWidget->EnterMenuInput();
	}
}

void ANexusPlayerController::ResumeGame()
{
	if (PauseWidget)
	{
		PauseWidget->RemoveFromParent();
	}
	SetPause(false);
	ApplyGameInputMode();
}

void ANexusPlayerController::ApplyGameInputMode()
{
	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
}
