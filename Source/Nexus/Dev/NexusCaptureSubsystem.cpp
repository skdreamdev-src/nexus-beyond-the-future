// NEXUS: Beyond the Future

#include "NexusCaptureSubsystem.h"
#include "NexusVisuals.h"
#include "Nexus.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameEngine.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/SWindow.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "FrameGrabber.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "RenderingThread.h"
#include "Slate/SceneViewport.h"
#include "Sound/SoundBase.h"

namespace
{
	/** Tags each grabbed frame with the game frame it belongs to (frames come back a few engine frames later) */
	struct FNexusFramePayload : public IFramePayload
	{
		int64 Frame = 0;
	};
}

bool UNexusCaptureSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	FString Dir;
	// bShouldStopOnSeparator = false: UE passes an argument without spaces unquoted, and the parser would otherwise cut a
	// path such as D:\Work\(2026)Clips\Run at its ')'
	return FParse::Value(FCommandLine::Get(), TEXT("NexusRecord="), Dir, false) && Super::ShouldCreateSubsystem(Outer);
}

void UNexusCaptureSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const TCHAR* Cmd = FCommandLine::Get();
	FParse::Value(Cmd, TEXT("NexusRecord="), OutDir, false);
	FParse::Value(Cmd, TEXT("NexusRecordFPS="), Fps);
	FParse::Value(Cmd, TEXT("NexusRecordQuality="), Quality);
	FParse::Value(Cmd, TEXT("NexusRecordPngEvery="), PngEvery);
	FParse::Value(Cmd, TEXT("NexusRecordMaxFrames="), MaxFrames);
	Fps = FMath::Clamp(Fps, 10, 120);
	Quality = FMath::Clamp(Quality, 50, 100);
	FPaths::NormalizeDirectoryName(OutDir);
	if (OutDir.IsEmpty() || !IFileManager::Get().MakeDirectory(*OutDir, true))
	{
		UE_LOG(LogNexus, Error, TEXT("NEXUS_RECORD: cannot use output folder '%s'"), *OutDir);
		return;
	}
	// A reused folder must not mix frames from an earlier run into this one
	TArray<FString> Old;
	IFileManager::Get().FindFiles(Old, *(OutDir / TEXT("frame_*")), true, false);
	for (const FString& Name : Old)
	{
		IFileManager::Get().Delete(*(OutDir / Name));
	}
	IFileManager::Get().Delete(*(OutDir / TEXT("summary.txt")), false, false, true);

	ImageWrapper = &FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));

	// A fixed step: every frame advances the game, and Slate's widget clock, by exactly 1/Fps s however long it takes to
	// draw and save. Without the Slate half, HUD timers and fades would run in real time and look several times too fast.
	FApp::SetUseFixedTimeStep(true);
	FApp::SetFixedDeltaTime(1.0 / Fps);
	SlateFixedDeltaBefore = FSlateApplication::GetFixedDeltaTime();
	FSlateApplication::SetFixedDeltaTime(1.0 / Fps);
	if (IConsoleVariable* SlateFixed = IConsoleManager::Get().FindConsoleVariable(TEXT("Slate.UseFixedDeltaTime")))
	{
		bSlateFixedBefore = SlateFixed->GetBool();
		SlateFixed->Set(true);
	}

	SoundHandle = NexusVisuals::OnSoundPlayed().AddUObject(this, &UNexusCaptureSubsystem::HandleSound);
	StopHandle = NexusVisuals::OnSoundStopped().AddUObject(this, &UNexusCaptureSubsystem::HandleSoundStop);
	FFileHelper::SaveStringToFile(TEXT("frame,game_seconds,real_seconds,map,cam_x,cam_y,cam_z,cam_yaw,cam_pitch,cam_roll,fov\n"), *(OutDir / TEXT("frames.csv")));
	FFileHelper::SaveStringToFile(TEXT("frame,kind,loop_id,sound,x,y,z,volume,pitch\n"), *(OutDir / TEXT("sounds.csv")));
	StartReal = FPlatformTime::Seconds();
	bRecording = true;
	UE_LOG(LogNexus, Display, TEXT("NEXUS_RECORD: recording to %s at a fixed %d fps step (JPEG quality %d, PNG every %d)"), *OutDir, Fps, Quality, PngEvery);
}

void UNexusCaptureSubsystem::Deinitialize()
{
	StopRecording();
	Super::Deinitialize();
}

TStatId UNexusCaptureSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UNexusCaptureSubsystem, STATGROUP_Tickables);
}

void UNexusCaptureSubsystem::EnsureGrabber()
{
	if (Grabber.IsValid())
	{
		return;
	}
	const UGameEngine* GameEngine = Cast<UGameEngine>(GEngine);
	if (!GameEngine || !GameEngine->SceneViewport.IsValid())
	{
		return;
	}
	const FIntPoint Size = GameEngine->SceneViewport->GetSizeXY();
	if (Size.X <= 0 || Size.Y <= 0)
	{
		return;
	}
	FrameSize = Size;
	Grabber = MakeShared<FFrameGrabber>(GameEngine->SceneViewport.ToSharedRef(), Size);
	Grabber->StartCapturingFrames();
	UE_LOG(LogNexus, Display, TEXT("NEXUS_RECORD: grabbing %dx%d frames from the game window's back buffer"), Size.X, Size.Y);
}

void UNexusCaptureSubsystem::Tick(float DeltaTime)
{
	if (!bRecording)
	{
		return;
	}
	// The last requested frame was drawn and grabbed in the previous engine frame: stop before asking for another
	if (MaxFrames > 0 && RequestedFrame + 1 >= MaxFrames)
	{
		UE_LOG(LogNexus, Display, TEXT("NEXUS_RECORD: %d frames reached, stopping"), MaxFrames);
		StopRecording();
		FPlatformMisc::RequestExitWithStatus(false, 0);
		return;
	}

	EnsureGrabber();
	++RequestedFrame;
	GameSeconds += DeltaTime;
	// The grabber pairs requests with presented frames in order: a frame Slate does not present (a minimised window)
	// would shift every later image to an older index, so such frames are not requested (they stay missing)
	const TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
	const bool bPresented = !Window.IsValid() || !Window->IsWindowMinimized();
	if (!bPresented)
	{
		++SkippedFrames;
	}
	if (Grabber.IsValid() && bPresented)
	{
		const TSharedRef<FNexusFramePayload, ESPMode::ThreadSafe> Payload = MakeShared<FNexusFramePayload, ESPMode::ThreadSafe>();
		Payload->Frame = RequestedFrame;
		Grabber->CaptureThisFrame(Payload);   // grabbed when Slate presents this frame
	}
	DrainFrames();

	const UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	FVector CamLocation = FVector::ZeroVector;
	FRotator CamRotation = FRotator::ZeroRotator;
	float Fov = 0.0f;
	if (PC && PC->PlayerCameraManager)
	{
		CamLocation = PC->PlayerCameraManager->GetCameraLocation();
		CamRotation = PC->PlayerCameraManager->GetCameraRotation();
		Fov = PC->PlayerCameraManager->GetFOVAngle();
	}
	FrameLines.Add(FString::Printf(TEXT("%lld,%.4f,%.3f,%s,%.1f,%.1f,%.1f,%.2f,%.2f,%.2f,%.1f"), RequestedFrame, GameSeconds, FPlatformTime::Seconds() - StartReal,
		World ? *World->GetMapName() : TEXT("none"), CamLocation.X, CamLocation.Y, CamLocation.Z, CamRotation.Yaw, CamRotation.Pitch, CamRotation.Roll, Fov));

	// Looping emitters move with their owners and change volume and pitch (a station's hum, the portal): sample them
	if (RequestedFrame % 3 == 0)
	{
		for (FLoop& Loop : Loops)
		{
			if (Loop.bStopped)
			{
				continue;
			}
			const UAudioComponent* Component = Loop.Component.Get();
			if (!Component || !Component->IsPlaying())
			{
				// Only looping sounds are tracked here, and those end when the game stops them, i.e. in game time
				Loop.bStopped = true;
				SoundLines.Add(FString::Printf(TEXT("%lld,loop_stop,%d,,,,,,"), RequestedFrame, Loop.Id));
				continue;
			}
			const FVector P = Component->GetComponentLocation();
			SoundLines.Add(FString::Printf(TEXT("%lld,loop_pos,%d,,%.1f,%.1f,%.1f,%.3f,%.3f"), RequestedFrame, Loop.Id, P.X, P.Y, P.Z,
				Component->VolumeMultiplier, Component->PitchMultiplier));
		}
	}
	if (RequestedFrame % 150 == 0)
	{
		FlushLogs();
	}
}

void UNexusCaptureSubsystem::DrainFrames()
{
	if (!Grabber.IsValid())
	{
		return;
	}
	TArray<FCapturedFrameData> Frames = Grabber->GetCapturedFrames();
	for (FCapturedFrameData& Frame : Frames)
	{
		const FNexusFramePayload* Payload = static_cast<const FNexusFramePayload*>(Frame.Payload.Get());
		if (Payload && Frame.ColorBuffer.Num() > 0)
		{
			Save(Payload->Frame, MoveTemp(Frame.ColorBuffer), Frame.BufferSize);
		}
	}
}

void UNexusCaptureSubsystem::Save(int64 Index, TArray<FColor>&& Pixels, FIntPoint Size)
{
	// Keep the queue of image writes short, so memory stays bounded
	Writes.RemoveAll([](const UE::Tasks::FTask& Task) { return Task.IsCompleted(); });
	while (Writes.Num() > 6)
	{
		Writes[0].Wait();
		Writes.RemoveAt(0);
	}
	const bool bPng = PngEvery > 0 && Index % PngEvery == 0;
	++FramesSaved;
	if (bPng)
	{
		++PngsSaved;
	}
	// The task owns everything it uses (no pointer back to this subsystem); StopRecording waits for all of them
	IImageWrapperModule* Module = ImageWrapper;
	Writes.Add(UE::Tasks::Launch(UE_SOURCE_LOCATION, [Module, Pixels = MoveTemp(Pixels), Size, Index, bPng, Dir = OutDir, JpegQuality = Quality]()
	{
		// The back buffer's alpha is not coverage: written as is, a PNG shows the 3D scene as transparent
		TArray<FColor> Opaque = Pixels;
		for (FColor& Pixel : Opaque)
		{
			Pixel.A = 255;
		}
		const auto Write = [&](EImageFormat Format, int32 Compression, const TCHAR* Extension)
		{
			const TSharedPtr<IImageWrapper> Wrapper = Module->CreateImageWrapper(Format);
			if (Wrapper.IsValid() && Wrapper->SetRaw(Opaque.GetData(), Opaque.Num() * sizeof(FColor), Size.X, Size.Y, ERGBFormat::BGRA, 8))
			{
				const TArray64<uint8> Bytes = Wrapper->GetCompressed(Compression);
				FFileHelper::SaveArrayToFile(Bytes, *FString::Printf(TEXT("%s/frame_%06lld.%s"), *Dir, Index, Extension));
			}
		};
		Write(EImageFormat::JPEG, JpegQuality, TEXT("jpg"));
		if (bPng)
		{
			Write(EImageFormat::PNG, 0, TEXT("png"));
		}
	}));
}

void UNexusCaptureSubsystem::HandleSound(const FNexusSoundEvent& Event)
{
	if (!bRecording || !Event.Sound)
	{
		return;
	}
	// Sounds start during the world tick, before this frame's Tick above counts the frame: they belong to the next index
	const int64 Frame = RequestedFrame + 1;
	int32 LoopId = -1;
	if (Event.Component)
	{
		LoopId = NextLoopId++;
		AttachedIds.Add(Event.Component, LoopId);
	}
	if (Event.bLoop)
	{
		if (LoopId < 0)
		{
			LoopId = NextLoopId++;
		}
		Loops.Add({ LoopId, Event.Component, Event.Component == nullptr });
	}
	const TCHAR* Kind = Event.bLoop ? (Event.b2D ? TEXT("loop_2d") : TEXT("loop_3d")) : (Event.b2D ? TEXT("2d") : TEXT("3d"));
	SoundLines.Add(FString::Printf(TEXT("%lld,%s,%d,%s,%.1f,%.1f,%.1f,%.3f,%.3f"), Frame, Kind, LoopId, *Event.Sound->GetName(),
		Event.Location.X, Event.Location.Y, Event.Location.Z, Event.Volume, Event.Pitch));
}

void UNexusCaptureSubsystem::HandleSoundStop(const UAudioComponent* Component)
{
	const int32* Id = bRecording ? AttachedIds.Find(Component) : nullptr;
	if (!Id)
	{
		return;
	}
	// Stopped by game code during the world tick: like a start, it belongs to the next frame index
	SoundLines.Add(FString::Printf(TEXT("%lld,stop,%d,,,,,,"), RequestedFrame + 1, *Id));
	for (FLoop& Loop : Loops)
	{
		if (Loop.Id == *Id)
		{
			Loop.bStopped = true;
		}
	}
}

void UNexusCaptureSubsystem::FlushLogs()
{
	const auto Append = [this](TArray<FString>& Lines, const TCHAR* File)
	{
		if (Lines.Num() > 0)
		{
			FFileHelper::SaveStringToFile(FString::Join(Lines, TEXT("\n")) + TEXT("\n"), *(OutDir / File), FFileHelper::EEncodingOptions::AutoDetect,
				&IFileManager::Get(), FILEWRITE_Append);
			Lines.Reset();
		}
	};
	Append(FrameLines, TEXT("frames.csv"));
	Append(SoundLines, TEXT("sounds.csv"));
}

void UNexusCaptureSubsystem::StopRecording()
{
	if (!bRecording)
	{
		return;
	}
	bRecording = false;
	NexusVisuals::OnSoundPlayed().Remove(SoundHandle);
	NexusVisuals::OnSoundStopped().Remove(StopHandle);
	if (Grabber.IsValid())
	{
		// Frames still in flight on the GPU: let the render thread finish their readback, then save them
		Grabber->StopCapturingFrames();
		for (int32 Attempt = 0; Grabber->HasOutstandingFrames() && Attempt < 400; ++Attempt)
		{
			FlushRenderingCommands();
			DrainFrames();
			FPlatformProcess::Sleep(0.005f);
		}
		DrainFrames();
		Grabber->Shutdown();
		Grabber.Reset();
	}
	UE::Tasks::Wait(Writes);   // every image is on disk before the summary says so
	Writes.Reset();

	FSlateApplication::SetFixedDeltaTime(SlateFixedDeltaBefore);
	if (IConsoleVariable* SlateFixed = IConsoleManager::Get().FindConsoleVariable(TEXT("Slate.UseFixedDeltaTime")))
	{
		SlateFixed->Set(bSlateFixedBefore);
	}
	FlushLogs();
	const FString Summary = FString::Printf(TEXT("frames_requested=%lld\nframes_saved=%d\nframes_skipped_window_minimised=%d\npngs_saved=%d\nwidth=%d\nheight=%d\nfps=%d\njpeg_quality=%d\ngame_seconds=%.2f\nreal_seconds=%.1f\n"),
		RequestedFrame + 1, FramesSaved, SkippedFrames, PngsSaved, FrameSize.X, FrameSize.Y, Fps, Quality, GameSeconds, FPlatformTime::Seconds() - StartReal);
	FFileHelper::SaveStringToFile(Summary, *(OutDir / TEXT("summary.txt")));
	UE_LOG(LogNexus, Display, TEXT("NEXUS_RECORD: stopped; %d of %lld frames saved (%dx%d)"), FramesSaved, RequestedFrame + 1, FrameSize.X, FrameSize.Y);
}
