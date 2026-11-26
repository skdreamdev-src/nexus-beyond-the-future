// NEXUS: Beyond the Future

#include "NexusMenuGameMode.h"
#include "NexusMainMenuWidget.h"
#include "NexusGameData.h"
#include "Nexus.h"
#include "Camera/CameraActor.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "GameFramework/SpectatorPawn.h"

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
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(MenuWidget->TakeWidget());
		SetInputMode(Mode);
		SetShowMouseCursor(true);
		MenuWidget->FocusDefault();
	}

	if (const UNexusGameData* Data = UNexusGameData::Get(); Data && Data->MenuMusic)
	{
		Music = UGameplayStatics::SpawnSound2D(this, Data->MenuMusic, 0.6f);
	}

	PlayerCameraManager->StartCameraFade(1.0f, 0.0f, 1.5f, FLinearColor::Black, false, false);
}

void ANexusMenuPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!MenuCamera)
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
