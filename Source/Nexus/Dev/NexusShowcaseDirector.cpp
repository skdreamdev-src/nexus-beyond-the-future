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
#include "HAL/PlatformTime.h"
#include "HAL/IConsoleManager.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PrimitiveComponent.h"
#include "Misc/App.h"
#include "DynamicRHI.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "NexusHubReactor.h"
#include "NexusWarmupComponent.h"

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
	// Packaged builds can need longer on the first camera (shader and pipeline warm-up)
	FParse::Value(Cmd, TEXT("NexusShowcaseSettle="), SettleTime);
	// Scene-only captures at a fixed size, independent of the window (e.g. the menu warm-up backdrop, ADR-022):
	// -NexusShowcaseHighRes=1920x1080 renders each view at that size with HighResShot, which never includes UI
	FParse::Value(Cmd, TEXT("NexusShowcaseHighRes="), HighResSize);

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

	bPerfProbe = FParse::Param(Cmd, TEXT("NexusPerfProbe"));
	if (bPerfProbe)
	{
		FString CamFilter;
		if (FParse::Value(Cmd, TEXT("NexusPerfCams="), CamFilter, false))
		{
			TArray<FString> Wanted;
			CamFilter.ParseIntoArray(Wanted, TEXT(","), true);
			Cameras.RemoveAll([&Wanted](const TObjectPtr<ACameraActor>& Cam)
			{
				const FString Key = Cam->Tags.Num() > 1 ? Cam->Tags[1].ToString() : Cam->GetName();
				return !Wanted.ContainsByPredicate([&Key](const FString& W) { return Key.Contains(W); });
			});
		}
		FParse::Value(Cmd, TEXT("NexusPerfProfile="), ProbeProfileVariant);
		FString CVarList;
		if (FParse::Value(Cmd, TEXT("NexusPerfCVars="), CVarList, false))
		{
			TArray<FString> Pairs;
			CVarList.ParseIntoArray(Pairs, TEXT("+"), true);
			for (const FString& Pair : Pairs)
			{
				FString Name, Value;
				IConsoleVariable* CVar = Pair.Split(TEXT("="), &Name, &Value) ? IConsoleManager::Get().FindConsoleVariable(*Name) : nullptr;
				if (!CVar)
				{
					UE_LOG(LogNexus, Warning, TEXT("NEXUS_PERF: unknown console variable in '%s'"), *Pair);
					continue;
				}
				ProbeCVars.Add({ Name, Value, CVar->GetString() });
			}
		}
		BuildProbeGroups();
	}

	UE_LOG(LogNexus, Log, TEXT("NEXUS_SHOWCASE: %d cameras%s"), Cameras.Num(), bPerfProbe ? TEXT(" (perf probe)") : TEXT(""));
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

	if (!bSceneWarm)
	{
		// Real time: the warm-up pauses gameplay maps
		const float Step = FApp::GetDeltaTime();
		const UNexusWarmupComponent* Warmup = PC->FindComponentByClass<UNexusWarmupComponent>();
		const bool bReady = Warmup ? Warmup->IsSceneReady() : UNexusWarmupComponent::ArePipelinesReady();
		WarmClock = bReady ? WarmClock + Step : 0.0f;
		WarmTotal += Step;
		const float Needed = Warmup ? Warmup->FadeInTime + 0.2f : 0.5f;
		if (WarmClock < Needed && WarmTotal < 40.0f)
		{
			return;
		}
		bSceneWarm = true;
		UE_LOG(LogNexus, Log, TEXT("NEXUS_SHOWCASE: scene warm after %.1f s%s"), WarmTotal, WarmClock < Needed ? TEXT(" (gave up waiting)") : TEXT(""));
	}

	if (bPerfProbe)
	{
		TickPerfProbe(DeltaSeconds, PC);
		return;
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
		if (!HighResSize.IsEmpty())
		{
			PC->ConsoleCommand(FString::Printf(TEXT("HighResShot %s filename=Showcase_%s_HighRes.png"), *HighResSize, *Tag), false);
		}
		else
		{
			FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Showcase_%s.png"), *Tag), bCaptureUI, false);
		}
		// Render evidence for packaged-build QA: where the view is, and how many visible primitives the renderer
		// actually drew in the last half second (0 means the frame shows no scene geometry at all)
		int32 Visible = 0, Drawn = 0;
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			for (const UActorComponent* Component : It->GetComponents())
			{
				const UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Component);
				if (Primitive && Primitive->IsRegistered() && Primitive->IsVisible() && !It->IsHidden())
				{
					++Visible;
					Drawn += Primitive->WasRecentlyRendered(0.5f) ? 1 : 0;
				}
			}
		}
		const FVector ViewLoc = PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
		UE_LOG(LogNexus, Log, TEXT("NEXUS_SHOWCASE: captured %s (view %s, %d of %d visible primitives drawn in the last 0.5 s)"),
			*Tag, *ViewLoc.ToCompactString(), Drawn, Visible);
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

void ANexusShowcaseDirector::BuildProbeGroups()
{
	// Groups follow the mesh folders the content builder writes; the reactor is matched by class.
	struct FRule { const TCHAR* Name; TArray<const TCHAR*> MeshPaths; bool bPhaseC; };
	const TArray<FRule> Rules = {
		{ TEXT("Towers"),       { TEXT("/Skyline/SM_Tower_") },                                 true },
		{ TEXT("SpireBeam"),    { TEXT("/Skyline/SM_Nexus_") },                                 true },
		{ TEXT("Backdrop"),     { TEXT("/Skyline/SM_Facility"), TEXT("/Skyline/SM_Block_") },   true },
		{ TEXT("StreetProps"),  { TEXT("/Environment/Street/") },                               true },
		{ TEXT("HubReactor"),   { },                                                            true },
		{ TEXT("LampPosts"),    { TEXT("/SM_LampPost.") },                                      false },
		{ TEXT("SkyCityFloor"), { TEXT("/Skyline/SM_SkyDome"), TEXT("/Skyline/SM_Planet") },    false },
	};
	const int32 ReactorGroup = 4;
	const int32 SkyGroup = 6;
	ProbeGroups.Reset();
	for (const FRule& Rule : Rules)
	{
		FProbeGroup& Group = ProbeGroups.AddDefaulted_GetRef();
		Group.Name = Rule.Name;
		Group.bPhaseC = Rule.bPhaseC;
	}

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Actor = *It;
		if (Actor->IsA<ANexusHubReactor>())
		{
			ProbeGroups[ReactorGroup].Actors.Add(Actor);
			continue;
		}
		const AStaticMeshActor* MeshActor = Cast<AStaticMeshActor>(Actor);
		const UStaticMesh* Mesh = MeshActor && MeshActor->GetStaticMeshComponent() ? MeshActor->GetStaticMeshComponent()->GetStaticMesh() : nullptr;
		if (!Mesh || Actor->IsHidden())
		{
			continue;
		}
		const FString Path = Mesh->GetPathName();
		// The city floor is the one floor tile far below the district
		if (Path.Contains(TEXT("/SM_Floor_400.")) && Actor->GetActorLocation().Z < -3000.0f)
		{
			ProbeGroups[SkyGroup].Actors.Add(Actor);
			continue;
		}
		for (int32 G = 0; G < Rules.Num(); ++G)
		{
			if (Rules[G].MeshPaths.ContainsByPredicate([&Path](const TCHAR* P) { return Path.Contains(P); }))
			{
				ProbeGroups[G].Actors.Add(Actor);
				break;
			}
		}
	}

	ProbeVariants.Reset();
	ProbeVariants.Add(-1);
	for (int32 G = 0; G < ProbeGroups.Num(); ++G)
	{
		ProbeVariants.Add(G);
		UE_LOG(LogNexus, Display, TEXT("NEXUS_PERF: group %s = %d actors%s"), *ProbeGroups[G].Name, ProbeGroups[G].Actors.Num(),
			ProbeGroups[G].bPhaseC ? TEXT(" (Phase C)") : TEXT(""));
	}
	ProbeVariants.Add(ProbeGroups.Num());   // all Phase C groups hidden together
	for (int32 K = 0; K < ProbeCVars.Num(); ++K)
	{
		ProbeVariants.Add(ProbeGroups.Num() + 1 + K);
		UE_LOG(LogNexus, Display, TEXT("NEXUS_PERF: cvar variant %s=%s (was %s)"), *ProbeCVars[K].Name, *ProbeCVars[K].Value, *ProbeCVars[K].Original);
	}
	ProbeVariants.Add(-1);                  // everything visible again, to measure drift
	ProbeDeltaTotals.Init(0.0, ProbeVariants.Num());

	// ProfileGPU prints its pass tree to the log; skip the UI and the unicode bars, drop passes under 0.5 %
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->ConsoleCommand(TEXT("r.ProfileGPU.ShowUI 0"), false);
		PC->ConsoleCommand(TEXT("r.ProfileGPU.UnicodeOutput 0"), false);
		PC->ConsoleCommand(TEXT("r.ProfileGPU.ThresholdPercent 0.5"), false);
	}
}

FString ANexusShowcaseDirector::ProbeVariantName(int32 Variant) const
{
	if (Variant < 0)
	{
		return TEXT("All visible");
	}
	if (ProbeGroups.IsValidIndex(Variant))
	{
		return TEXT("-") + ProbeGroups[Variant].Name;
	}
	const int32 K = Variant - ProbeGroups.Num() - 1;
	if (ProbeCVars.IsValidIndex(K))
	{
		return FString::Printf(TEXT("+%s=%s"), *ProbeCVars[K].Name, *ProbeCVars[K].Value);
	}
	return TEXT("-AllPhaseC");
}

void ANexusShowcaseDirector::ApplyProbeVariant(int32 Variant)
{
	for (int32 G = 0; G < ProbeGroups.Num(); ++G)
	{
		const bool bHide = Variant == G || (Variant == ProbeGroups.Num() && ProbeGroups[G].bPhaseC);
		for (const TWeakObjectPtr<AActor>& Actor : ProbeGroups[G].Actors)
		{
			if (Actor.IsValid())
			{
				Actor->SetActorHiddenInGame(bHide);
			}
		}
	}
	for (int32 K = 0; K < ProbeCVars.Num(); ++K)
	{
		if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(*ProbeCVars[K].Name))
		{
			const FString& Wanted = Variant == ProbeGroups.Num() + 1 + K ? ProbeCVars[K].Value : ProbeCVars[K].Original;
			if (CVar->GetString() != Wanted)
			{
				CVar->Set(*Wanted, ECVF_SetByCode);
			}
		}
	}
}

void ANexusShowcaseDirector::TickPerfProbe(float DeltaSeconds, APlayerController* PC)
{
	if (Index < 0)
	{
		Index = 0;
		ProbeStep = 0;
		Elapsed = 0.0f;
		if (!Cameras.IsValidIndex(Index) || ProbeVariants.Num() == 0)
		{
			Finish();
			return;
		}
		PC->SetViewTarget(Cameras[Index]);
		ApplyProbeVariant(ProbeVariants[ProbeStep]);
		return;
	}

	Elapsed += DeltaSeconds;
	const int32 Variant = ProbeVariants[ProbeStep];
	if (Elapsed < ProbeSettleTime)
	{
		// Pass breakdowns on the first camera (everything visible, then Phase C hidden), inside the settle window
		const bool bProfileStep = Index == 0 && (ProbeStep == 0 || ProbeVariantName(Variant).Contains(ProbeProfileVariant));
		if (bProfileStep && Elapsed >= ProbeSettleTime * 0.5f && !bProfiledGpu)
		{
			UE_LOG(LogNexus, Display, TEXT("NEXUS_PERF: ProfileGPU [%s]"), *ProbeVariantName(Variant));
			PC->ConsoleCommand(TEXT("ProfileGPU"), false);
			bProfiledGpu = true;
		}
		return;
	}

	ProbeGpuMsSum += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0));
	ProbeFrameMsSum += FApp::GetDeltaTime() * 1000.0;
	++ProbeFrames;
	if (Elapsed < ProbeSettleTime + ProbeSampleTime)
	{
		return;
	}

	const ACameraActor* Cam = Cameras[Index];
	const FString Tag = Cam->Tags.Num() > 1 ? Cam->Tags[1].ToString() : Cam->GetName();
	const double GpuMs = ProbeGpuMsSum / FMath::Max(ProbeFrames, 1);
	UE_LOG(LogNexus, Display, TEXT("NEXUS_PERF: %s [%s] gpu %.2f ms, frame %.2f ms, %d frames"), *Tag, *ProbeVariantName(Variant),
		GpuMs, ProbeFrameMsSum / FMath::Max(ProbeFrames, 1), ProbeFrames);
	ProbeCameraResults.Add(GpuMs);
	ProbeGpuMsSum = 0.0;
	ProbeFrameMsSum = 0.0;
	ProbeFrames = 0;
	Elapsed = 0.0f;
	if (Index == 0 && ProbeStep == 0)
	{
		bProfiledGpu = false;   // allow the second breakdown (Phase C hidden) on the first camera
	}

	if (++ProbeStep < ProbeVariants.Num())
	{
		ApplyProbeVariant(ProbeVariants[ProbeStep]);
		return;
	}

	// Camera summary: what hiding each group saves, against the mean of the two all-visible baselines
	const double Base = 0.5 * (ProbeCameraResults[0] + ProbeCameraResults.Last());
	FString Line = FString::Printf(TEXT("NEXUS_PERF_SUMMARY: %s base %.2f ms (drift %+.2f) saves:"), *Tag, Base,
		ProbeCameraResults.Last() - ProbeCameraResults[0]);
	for (int32 S = 1; S < ProbeVariants.Num() - 1; ++S)
	{
		const double Saving = Base - ProbeCameraResults[S];
		ProbeDeltaTotals[S] += Saving;
		Line += FString::Printf(TEXT(" | %s %.2f"), *ProbeVariantName(ProbeVariants[S]).RightChop(1), Saving);
	}
	ProbeDeltaTotals[0] += Base;
	UE_LOG(LogNexus, Display, TEXT("%s"), *Line);
	ProbeCameraResults.Reset();
	++ProbeCamerasDone;
	bProfiledGpu = true;

	ProbeStep = 0;
	if (!Cameras.IsValidIndex(++Index))
	{
		const double N = FMath::Max(ProbeCamerasDone, 1);
		FString Avg = FString::Printf(TEXT("NEXUS_PERF_AVERAGE: %d cameras, base %.2f ms saves:"), ProbeCamerasDone, ProbeDeltaTotals[0] / N);
		for (int32 S = 1; S < ProbeVariants.Num() - 1; ++S)
		{
			Avg += FString::Printf(TEXT(" | %s %.2f"), *ProbeVariantName(ProbeVariants[S]).RightChop(1), ProbeDeltaTotals[S] / N);
		}
		UE_LOG(LogNexus, Display, TEXT("%s"), *Avg);
		ApplyProbeVariant(-1);
		Finish();
		return;
	}
	PC->SetViewTarget(Cameras[Index]);
	ApplyProbeVariant(ProbeVariants[ProbeStep]);
}

ANexusShowcaseGameMode::ANexusShowcaseGameMode()
{
	DefaultPawnClass = ASpectatorPawn::StaticClass();
	bStartPlayersAsSpectators = true;
}
