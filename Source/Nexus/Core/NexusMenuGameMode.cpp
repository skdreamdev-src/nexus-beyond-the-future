// NEXUS: Beyond the Future

#include "NexusMenuGameMode.h"
#include "NexusVisuals.h"
#include "NexusMainMenuWidget.h"
#include "NexusGameData.h"
#include "Nexus.h"
#include "Camera/CameraActor.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "GameFramework/SpectatorPawn.h"
#include "NexusWarmupComponent.h"
#include "NexusGameInstance.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformMisc.h"

ANexusMenuGameMode::ANexusMenuGameMode()
{
	PlayerControllerClass = ANexusMenuPlayerController::StaticClass();
	DefaultPawnClass = ASpectatorPawn::StaticClass();
	bStartPlayersAsSpectators = true;
}

ANexusMenuPlayerController::ANexusMenuPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	bAutoManageActiveCameraTarget = false;
	Warmup = CreateDefaultSubobject<UNexusWarmupComponent>(TEXT("Warmup"));
	Warmup->FadeInTime = 1.5f;   // the menu stays usable during warm-up; only the backdrop waits
}

void ANexusMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalPlayerController())
	{
		return;
	}

	for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("MenuCamera")))
		{
			MenuCamera = *It;
			break;
		}
	}
	if (MenuCamera)
	{
		CameraStart = MenuCamera->GetActorTransform();
		SetViewTarget(MenuCamera);
	}
	else
	{
		UE_LOG(LogNexus, Warning, TEXT("Main menu: no CameraActor tagged MenuCamera"));
	}

	MenuWidget = CreateWidget<UNexusMainMenuWidget>(this, UNexusMainMenuWidget::StaticClass());
	if (MenuWidget)
	{
		MenuWidget->AddToViewport(10);
		MenuWidget->EnterMenuInput();
	}

	// Autopilot from the main menu. Shipping builds ignore a map on the command line (engine rule, see ADR-020),
	// so a packaged autopilot run starts here and presses Start Mission like a player would, once the menu is
	// visible. In the editor the autopilot is launched straight into the district and never reaches this.
	UNexusGameInstance* CampaignGI = UNexusGameInstance::Get(this);
	if (FParse::Param(FCommandLine::Get(), TEXT("NexusAutopilotCampaign")) && CampaignGI && CampaignGI->AutopilotLevelLines.Num() > 0)
	{
		const FString Reason = FString::Printf(TEXT("campaign run returned to the main menu after %d level(s): a level failed to load"),
			CampaignGI->AutopilotLevelLines.Num());
		CampaignGI->Trace(TEXT("autopilot FAIL: ") + Reason);
		FFileHelper::SaveStringToFile(FString::Printf(TEXT("result=FAIL\nreason=%s\n"), *Reason),
			*(FPaths::ProjectSavedDir() / TEXT("Autopilot/AutopilotResult.txt")));
		FPlatformMisc::RequestExitWithStatus(false, 1);
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("NexusAutopilot")))
	{
		// Evidence for the warm-up backdrop: a frame 4 s in, if the warm-up is still holding the live scene back
		FTimerHandle WarmupShotHandle;
		GetWorldTimerManager().SetTimer(WarmupShotHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (!Warmup->IsSceneReady())
			{
				FScreenshotRequest::RequestScreenshot(TEXT("Autopilot_menu_warmup.png"), true, false);
				if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
				{
					GI->Trace(FString::Printf(TEXT("autopilot: screenshot during the menu warm-up (backdrop %s)"),
						MenuWidget && MenuWidget->IsWarmupBackdropShown() ? TEXT("shown") : TEXT("not shown")));
				}
			}
		}), 4.0f, false);

		Warmup->WhenSceneReady(FSimpleDelegate::CreateWeakLambda(this, [this]()
		{
			FTimerHandle ShotHandle, StartHandle;
			GetWorldTimerManager().SetTimer(ShotHandle, FTimerDelegate::CreateWeakLambda(this, []()
			{
				FScreenshotRequest::RequestScreenshot(TEXT("Autopilot_menu.png"), true, false);
			}), 2.0f, false);
			GetWorldTimerManager().SetTimer(StartHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
				{
					GI->Trace(TEXT("autopilot: pressing Start Mission on the main menu"));
				}
				if (MenuWidget)
				{
					MenuWidget->PressStart();
				}
			}), 3.0f, false);
		}));
	}

	if (const UNexusGameData* Data = UNexusGameData::Get(); Data && Data->MenuMusic)
	{
		Music = UGameplayStatics::SpawnSound2D(this, Data->MenuMusic, 0.6f);
		NexusVisuals::ReportSound({ Data->MenuMusic, FVector::ZeroVector, true, true, 0.6f, 1.0f, Music.Get() });
	}
}

void ANexusMenuPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!MenuCamera)
	{
		return;
	}
	// While the warm-up shows the still backdrop (captured from the start pose), hold the start pose, so the
	// cross-fade to the live scene lines up. The drift starts from zero once the scene is ready (ADR-022).
	if (Warmup && !Warmup->IsSceneReady())
	{
		return;
	}
	// Slow cinematic drift so the backdrop feels alive
	Elapsed += DeltaSeconds;
	const FVector Right = CameraStart.GetRotation().GetRightVector();
	const FVector Offset = Right * FMath::Sin(Elapsed * 0.08f) * 220.0f + FVector(0, 0, FMath::Sin(Elapsed * 0.11f) * 40.0f);
	const FRotator Rot = CameraStart.Rotator() + FRotator(0.0f, FMath::Sin(Elapsed * 0.08f) * -3.0f, 0.0f);
	MenuCamera->SetActorLocationAndRotation(CameraStart.GetLocation() + Offset, Rot);
}
