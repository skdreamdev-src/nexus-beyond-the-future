// NEXUS: Beyond the Future

#include "NexusShowcaseDirector.h"
#include "Nexus.h"
#include "Camera/CameraActor.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpectatorPawn.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"
#include "HAL/PlatformMisc.h"

ANexusShowcaseDirector::ANexusShowcaseDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ANexusShowcaseDirector::BeginPlay()
{
	Super::BeginPlay();

	const TCHAR* Cmd = FCommandLine::Get();
	if (!bAutoRun && !FParse::Param(Cmd, TEXT("NexusShowcase")))
	{
		return;
	}
	bQuitWhenDone = FParse::Param(Cmd, TEXT("NexusShowcaseQuit"));

	for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("ShowcaseCam")))
		{
			Cameras.Add(*It);
		}
	}
	Cameras.Sort([](const ACameraActor& A, const ACameraActor& B)
	{
		const FString KeyA = A.Tags.Num() > 1 ? A.Tags[1].ToString() : A.GetName();
		const FString KeyB = B.Tags.Num() > 1 ? B.Tags[1].ToString() : B.GetName();
		return KeyA < KeyB;
	});

	UE_LOG(LogNexus, Log, TEXT("NEXUS_SHOWCASE: %d cameras"), Cameras.Num());
	SetActorTickEnabled(true);
}

void ANexusShowcaseDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		return;
	}

	// Hide the gameplay HUD unless requested
	if (!bCaptureUI)
	{
		PC->SetShowMouseCursor(false);
	}

	if (Index < 0 || (bCaptured && Elapsed > 0.6f))
	{
		++Index;
		Elapsed = 0.0f;
		bCaptured = false;
		if (!Cameras.IsValidIndex(Index))
		{
			Finish();
			return;
		}
		PC->SetViewTarget(Cameras[Index]);
		return;
	}

	Elapsed += DeltaSeconds;
	if (!bCaptured && Elapsed >= SettleTime)
	{
		ACameraActor* Cam = Cameras[Index];
		const FString Tag = Cam->Tags.Num() > 1 ? Cam->Tags[1].ToString() : Cam->GetName();
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Showcase_%s.png"), *Tag), bCaptureUI, false);
		UE_LOG(LogNexus, Log, TEXT("NEXUS_SHOWCASE: captured %s"), *Tag);
		bCaptured = true;
		Elapsed = 0.0f;
	}
}

void ANexusShowcaseDirector::Finish()
{
	SetActorTickEnabled(false);
	UE_LOG(LogNexus, Display, TEXT("NEXUS_SHOWCASE: done (%d shots)"), Cameras.Num());
	if (bQuitWhenDone)
	{
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, []()
		{
			FPlatformMisc::RequestExit(false);
		}), 1.5f, false);
	}
}

ANexusShowcaseGameMode::ANexusShowcaseGameMode()
{
	DefaultPawnClass = ASpectatorPawn::StaticClass();
	bStartPlayersAsSpectators = true;
}
