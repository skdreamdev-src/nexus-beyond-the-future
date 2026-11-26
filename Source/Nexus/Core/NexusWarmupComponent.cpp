// NEXUS: Beyond the Future

#include "NexusWarmupComponent.h"
#include "Nexus.h"
#include "PipelineStateCache.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "NexusGameInstance.h"

UNexusWarmupComponent::UNexusWarmupComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.bTickEvenWhenPaused = true;
}

void UNexusWarmupComponent::WhenSceneReady(const FSimpleDelegate& Callback)
{
	if (bReady)
	{
		Callback.ExecuteIfBound();
	}
	else
	{
		OnSceneReady.Add(Callback);
	}
}

bool UNexusWarmupComponent::ArePipelinesReady()
{
	return PipelineStateCache::NumActivePrecacheRequests() == 0;
}

void UNexusWarmupComponent::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !PC->IsLocalPlayerController() || !PC->PlayerCameraManager)
	{
		OpenGate(false);
		return;
	}

	PC->PlayerCameraManager->SetManualCameraFade(1.0f, FLinearColor::Black, false);
	if (bPauseWhileWarming && !UGameplayStatics::IsGamePaused(this))
	{
		bPausedByWarmup = UGameplayStatics::SetGamePaused(this, true);
	}
	StartTime = LastTime = FPlatformTime::Seconds();
	PeakRequests = PipelineStateCache::NumActivePrecacheRequests();
	SetComponentTickEnabled(true);
}

void UNexusWarmupComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Real time: the world clock stops while the game is paused
	const double Now = FPlatformTime::Seconds();
	const float Step = static_cast<float>(Now - LastTime);
	LastTime = Now;

	const uint32 Pending = PipelineStateCache::NumActivePrecacheRequests();
	PeakRequests = FMath::Max(PeakRequests, Pending);
	Stable = Pending == 0 ? Stable + Step : 0.0f;

	if (Stable >= StableTime)
	{
		OpenGate(false);
	}
	else if (Now - StartTime >= MaxWait)
	{
		OpenGate(true);
	}
}

void UNexusWarmupComponent::OpenGate(bool bInTimedOut)
{
	if (bReady)
	{
		return;
	}
	bReady = true;
	bTimedOut = bInTimedOut;
	WarmupSeconds = StartTime > 0.0 ? static_cast<float>(FPlatformTime::Seconds() - StartTime) : 0.0f;
	SetComponentTickEnabled(false);

	if (bPausedByWarmup)
	{
		UGameplayStatics::SetGamePaused(this, false);
		bPausedByWarmup = false;
	}
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (PC && PC->PlayerCameraManager && StartTime > 0.0)
	{
		PC->PlayerCameraManager->StartCameraFade(1.0f, 0.0f, FadeInTime, FLinearColor::Black, false, false);
		UE_LOG(LogNexus, Log, TEXT("NEXUS_WARMUP: %s scene ready after %.1f s (peak %u pipeline precache requests)%s"),
			*GetNameSafe(GetWorld()), FPlatformTime::Seconds() - StartTime, PeakRequests,
			bTimedOut ? TEXT(" - TIMED OUT, some objects may pop in") : TEXT(""));
	}
	if (UNexusGameInstance* GI = UNexusGameInstance::Get(this))
	{
		GI->Trace(FString::Printf(TEXT("warm-up gate open on %s after %.1f s (peak %u requests%s)"), *GetNameSafe(GetWorld()),
			WarmupSeconds, PeakRequests, bTimedOut ? TEXT(", timed out") : TEXT("")));
	}
	OnSceneReady.Broadcast();
	OnSceneReady.Clear();
}
