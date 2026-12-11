// NEXUS: Beyond the Future

#include "NexusUIFlowSubsystem.h"
#include "NexusGameInstance.h"
#include "NexusPlayerController.h"
#include "NexusMenuGameMode.h"
#include "NexusMainMenuWidget.h"
#include "NexusGameMode.h"
#include "NexusWarmupComponent.h"
#include "NexusAutopilotComponent.h"
#include "NexusGameplayQASubsystem.h"
#include "NexusSyntheticInput.h"
#include "NexusObjectiveSubsystem.h"
#include "NexusPowerNode.h"
#include "NexusGateway.h"
#include "NexusCharacter.h"
#include "Nexus.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Framework/Application/SlateUser.h"
#include "Components/WidgetSwitcher.h"
#include "Components/PrimitiveComponent.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/IInputProcessor.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerStart.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Layout/WidgetPath.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"

namespace
{
	/** Slate font sizes are points at 96 DPI: one point is 4/3 of a pixel at UI scale 1 */
	constexpr float PixelsPerPoint = 96.0f / 72.0f;

	/** Text smaller than this many pixels (em size) on screen is listed in the layout report */
	constexpr float SmallTextPixels = 12.0f;

	const TCHAR* const QualityNames[] = { TEXT("LOW"), TEXT("MEDIUM"), TEXT("HIGH"), TEXT("EPIC") };

	/**
	 *  Sees every key press and mouse click Slate receives. The test window sits on a live desktop and can have the
	 *  keyboard focus, so a key pressed on the PC during a run reaches the game. Those presses are recorded in the
	 *  result, so a failure they cause can be told apart from a game bug.
	 */
	class FRealInputWatcher : public IInputProcessor
	{
	public:
		FRealInputWatcher(const bool& bInSynthetic, TFunction<void(const FString&)> InReport)
			: bSynthetic(bInSynthetic), Report(MoveTemp(InReport)) {}

		virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

		virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
		{
			if (!bSynthetic && !NexusDev::IsSendingSyntheticInput() && !InKeyEvent.IsRepeat())
			{
				Report(FString::Printf(TEXT("key %s"), *InKeyEvent.GetKey().ToString()));
			}
			return false;
		}

		virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
		{
			if (!bSynthetic && !NexusDev::IsSendingSyntheticInput())
			{
				Report(FString::Printf(TEXT("%s at (%.0f, %.0f)"), *MouseEvent.GetEffectingButton().ToString(),
					MouseEvent.GetScreenSpacePosition().X, MouseEvent.GetScreenSpacePosition().Y));
			}
			return false;
		}

		virtual const TCHAR* GetDebugName() const override { return TEXT("NexusRealInputWatcher"); }

	private:
		const bool& bSynthetic;
		TFunction<void(const FString&)> Report;
	};

	FString Short(const FString& In)
	{
		FString Out = In.Replace(TEXT("\n"), TEXT(" / "));
		return Out.Len() > 44 ? Out.Left(42) + TEXT("..") : Out;
	}
}

// ---------------------------------------------------------------------------
// Lifetime
// ---------------------------------------------------------------------------

bool UNexusUIFlowSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	FString Value;
	return FParse::Value(FCommandLine::Get(), TEXT("NexusUIFlow="), Value) && Super::ShouldCreateSubsystem(Outer);
}

void UNexusUIFlowSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FParse::Value(FCommandLine::Get(), TEXT("NexusUIFlow="), Flow);
	ResultPath = FPaths::ProjectSavedDir() / TEXT("Autopilot/UIFlowResult.txt");
	IFileManager::Get().Delete(*ResultPath, false, false, true);
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UNexusUIFlowSubsystem::HandlePostLoadMap);

	if (Flow == TEXT("menus"))
	{
		BuildMenusFlow();
	}
	else if (Flow == TEXT("replay"))
	{
		BuildReplayFlow();
	}
	else if (Flow == TEXT("gameplay"))
	{
		BuildGameplayFlow();
	}
	else
	{
		UE_LOG(LogNexus, Error, TEXT("NEXUS_UIFLOW: unknown flow '%s' (menus, replay, gameplay)"), *Flow);
		return;
	}
	StartTime = FPlatformTime::Seconds();
	StepStart = StartTime;
	bRunning = true;
	if (FSlateApplication::IsInitialized())
	{
		RealInputWatcher = MakeShared<FRealInputWatcher>(bSendingSynthetic, [this](const FString& What)
		{
			++RealInputs;
			Record(TEXT("NOTE  real input from the desktop reached the game: ") + What);
		});
		FSlateApplication::Get().RegisterInputPreProcessor(RealInputWatcher);
	}
	UE_LOG(LogNexus, Display, TEXT("NEXUS_UIFLOW: flow '%s' with %d steps"), *Flow, Steps.Num());
}

void UNexusUIFlowSubsystem::Deinitialize()
{
	if (bQuitClicked && !bFinished)
	{
		// The final step clicked a Quit button and the engine is shutting down normally: that is the pass
		++Passed;
		bFinished = true;
		Record(TEXT("PASS  the game shut down cleanly after the Quit click"));
		WriteResult(TEXT("PASS"));
	}
	else if (bRunning && !bFinished)
	{
		bFinished = true;
		Record(TEXT("FAIL  the game closed before the flow finished"));
		WriteResult(TEXT("FAIL"));
		if (bSnapshotTaken && !bSnapshotRestored)
		{
			RestoreSnapshot();
		}
	}
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
	if (RealInputWatcher.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(RealInputWatcher);
	}
	RealInputWatcher.Reset();
	bRunning = false;
	Super::Deinitialize();
}

TStatId UNexusUIFlowSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UNexusUIFlowSubsystem, STATGROUP_Tickables);
}

void UNexusUIFlowSubsystem::HandlePostLoadMap(UWorld* World)
{
	++MapLoads;
}

double UNexusUIFlowSubsystem::Now() const
{
	return FPlatformTime::Seconds() - GStartTime;
}

UNexusGameInstance* UNexusUIFlowSubsystem::GI() const
{
	return Cast<UNexusGameInstance>(GetGameInstance());
}

template<class T>
TArray<T*> UNexusUIFlowSubsystem::ShownWidgets() const
{
	TArray<T*> Result;
	const UWorld* World = CurrentWorld();
	for (TObjectIterator<T> It; It; ++It)
	{
		T* Widget = *It;
		if (IsValid(Widget) && !Widget->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && Widget->GetWorld() == World
			&& Widget->GetCachedWidget().IsValid() && EffectiveOpacity(Widget) > 0.01f)
		{
			Result.Add(Widget);
		}
	}
	return Result;
}

// ---------------------------------------------------------------------------
// Step runner
// ---------------------------------------------------------------------------

UNexusUIFlowSubsystem::FStep& UNexusUIFlowSubsystem::Add(const FString& Name, FProbe Action, FProbe Check, float Timeout, float Settle)
{
	FStep& Step = Steps.AddDefaulted_GetRef();
	Step.Name = Name;
	Step.Action = MoveTemp(Action);
	Step.Check = MoveTemp(Check);
	Step.Timeout = Timeout;
	Step.Settle = Settle;
	return Step;
}

void UNexusUIFlowSubsystem::Tick(float DeltaTime)
{
	if (!bRunning || bFinished)
	{
		return;
	}
	const double Real = FPlatformTime::Seconds();
	if (Real - StartTime > 900.0)
	{
		Fail(TEXT("overall timeout (15 min)"), 3);
		return;
	}

	// Queued key and button events go out first; checks wait until they are all delivered
	while (InputQueue.Num() > 0 && InputQueue[0].At <= Real)
	{
		const FQueuedInput Input = InputQueue[0];
		InputQueue.RemoveAt(0);
		SendKey(Input.Key, Input.bDown);
	}
	if (InputQueue.Num() > 0 || !Steps.IsValidIndex(StepIndex))
	{
		return;
	}

	FStep& Step = Steps[StepIndex];
	++FramesInStep;
	if (!bActed)
	{
		if (Real - StepStart < Step.Settle)
		{
			return;
		}
		bActed = true;
		StepStart = Real;   // the check timeout counts from the action
		FramesInStep = 0;
		MapLoadsAtAction = MapLoads;
		ActionDetail.Reset();
		if (Step.Action && !Step.Action(ActionDetail))
		{
			// Actions fail before they send any input (widget not found, not laid out, covered), so a retry is safe. A
			// click right after a page change can meet the new page still settling: two one-off failures were seen
			// (Shipping step 16, editor step 65). Try again for up to 1.5 s; a later success reports the first reason.
			if (ActionRetryUntil <= 0.0)
			{
				ActionRetryUntil = Real + 1.5;
				FirstActionFailure = ActionDetail;
			}
			if (Real < ActionRetryUntil)
			{
				++ActionRetries;
				bActed = false;
				StepStart = Real - Step.Settle;   // retry on the next frame, without a second settle wait
				return;
			}
			ActionDetail = FString::Printf(TEXT("%s (still failing after %d retries in 1.5 s)"), *ActionDetail, ActionRetries);
			ActionRetryUntil = 0.0;
			ActionRetries = 0;
			if (Step.bSoft)
			{
				++SoftFails;
				Record(FString::Printf(TEXT("FAIL  %s: %s (run continues)"), *Step.Name, *ActionDetail));
				++StepIndex;
				bActed = false;
				return;
			}
			Fail(FString::Printf(TEXT("%s: %s"), *Step.Name, *ActionDetail), Step.FailCode);
			return;
		}
		if (ActionRetryUntil > 0.0)
		{
			ActionDetail += FString::Printf(TEXT(" (landed after %d retries; first try: %s)"), ActionRetries, *FirstActionFailure);
			ActionRetryUntil = 0.0;
			ActionRetries = 0;
		}
		if (InputQueue.Num() > 0)
		{
			return;
		}
	}

	FString Detail;
	if (!Step.Check || Step.Check(Detail))
	{
		++Passed;
		FString Line = TEXT("PASS  ") + Step.Name;
		for (const FString& Part : { ActionDetail, Detail })
		{
			if (!Part.IsEmpty())
			{
				Line += TEXT(" | ") + Part;
			}
		}
		Record(Line);
		++StepIndex;
		bActed = false;
		StepStart = FPlatformTime::Seconds();
		FramesInStep = 0;
		if (!Steps.IsValidIndex(StepIndex))
		{
			// Flows end with a Quit click; reaching the end without one is still a complete run
			bFinished = true;
			WriteResult(TEXT("PASS"));
			FPlatformMisc::RequestExitWithStatus(false, static_cast<uint8>(SoftFails > 0 ? 1 : 0));
		}
		return;
	}
	if (FPlatformTime::Seconds() - StepStart > Step.Timeout)
	{
		// The frame count tells a stalled game (the desktop session minimised, a GPU hang) from a wrong result
		FString Why = FString::Printf(TEXT("%s (after %.0f s and %d frames)"), Detail.IsEmpty() ? TEXT("timed out") : *Detail,
			FPlatformTime::Seconds() - StepStart, FramesInStep);
		if (!ActionDetail.IsEmpty())
		{
			Why += TEXT("; the action: ") + ActionDetail;   // e.g. where a click landed, to tell a missed click from a dead button
		}
		if (Step.bSoft)
		{
			++SoftFails;
			Record(FString::Printf(TEXT("FAIL  %s: %s (run continues)"), *Step.Name, *Why));
			++StepIndex;
			bActed = false;
			StepStart = FPlatformTime::Seconds();
			FramesInStep = 0;
			return;
		}
		Fail(FString::Printf(TEXT("%s: %s"), *Step.Name, *Why), Step.FailCode);
	}
}

void UNexusUIFlowSubsystem::Record(const FString& Line)
{
	const FString Stamped = FString::Printf(TEXT("[%6.1f s] %s"), Now(), *Line);
	Report.Add(Stamped);
	UE_LOG(LogNexus, Display, TEXT("NEXUS_UIFLOW: %s"), *Line);
	if (UNexusGameInstance* Instance = GI())
	{
		Instance->Trace(TEXT("uiflow: ") + Line);
	}
	WriteResult(bFinished ? nullptr : TEXT("RUNNING"));
}

void UNexusUIFlowSubsystem::WriteResult(const TCHAR* Result)
{
	if (Result)
	{
		LastResult = Result;
	}
	const FString Final = (LastResult == TEXT("PASS") && SoftFails > 0) ? FString(TEXT("FAIL")) : LastResult;
	const FIntPoint Size = ViewportSize();
	const float Scale = GEngine && GEngine->GameViewport ? UWidgetLayoutLibrary::GetViewportScale(GEngine->GameViewport) : 0.0f;
	FString Text = FString::Printf(TEXT("result=%s\nflow=%s\nbuild=%s\nviewport=%dx%d\nui_scale=%.3f\nsteps_passed=%d/%d\nsoft_failures=%d\nreal_inputs_from_desktop=%d\nseconds=%.1f\n--- steps\n"),
		*Final, *Flow, LexToString(FApp::GetBuildConfiguration()), Size.X, Size.Y, Scale, Passed, Steps.Num(), SoftFails, RealInputs, FPlatformTime::Seconds() - StartTime);
	for (const FString& Line : Report)
	{
		Text += Line + TEXT("\n");
	}
	FFileHelper::SaveStringToFile(Text, *ResultPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

void UNexusUIFlowSubsystem::Fail(const FString& Reason, int32 ExitCode)
{
	bFinished = true;
	Record(TEXT("FAIL  ") + Reason);
	if (bSnapshotTaken && !bSnapshotRestored)
	{
		RestoreSnapshot();   // a failed run must not leave the player's settings changed
		Record(TEXT("NOTE  the player's settings were restored from the snapshot"));
	}
	FScreenshotRequest::RequestScreenshot(TEXT("UI_FAIL.png"), true, false);
	WriteResult(TEXT("FAIL"));
	// Give the failure screenshot a moment to be written, then leave with the code
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([ExitCode](float)
	{
		FPlatformMisc::RequestExitWithStatus(false, static_cast<uint8>(ExitCode));
		return false;
	}), 2.0f);
}

// ---------------------------------------------------------------------------
// Flows
// ---------------------------------------------------------------------------

void UNexusUIFlowSubsystem::AddShot(const FString& FileName)
{
	Add(TEXT("screenshot ") + FileName, [this, FileName](FString& Out)
	{
		FScreenshotRequest::RequestScreenshot(FileName, true, false);
		Out = DrawnPrimitives();
		return true;
	}, nullptr, 8.0f, 0.8f);
}

void UNexusUIFlowSubsystem::AddAudit(const FString& Screen)
{
	Add(TEXT("layout: ") + Screen, [this, Screen](FString& Out)
	{
		bool bOk = true;
		Out = AuditLayout(Screen, bOk);
		return bOk;
	}, nullptr, 8.0f, 0.6f).bSoft = true;
}

void UNexusUIFlowSubsystem::AddQuit(const FString& Name, const FString& ButtonLabel)
{
	FStep& Step = Add(Name, [this, ButtonLabel](FString& Out)
	{
		// The verdict is written before the click: a working Quit ends the process. Deinitialize then confirms
		// the clean shutdown, and the launcher checks the exit code.
		bQuitClicked = true;
		Record(FString::Printf(TEXT("ACT   clicking %s; the game should close now"), *ButtonLabel));
		if (!ClickWidget(FindButton(ButtonLabel), FVector2D(0.5f, 0.5f), Out))
		{
			bQuitClicked = false;
			Out = FString::Printf(TEXT("button \"%s\": %s"), *ButtonLabel, *Out);
			return false;
		}
		return true;
	}, [](FString& Out)
	{
		Out = TEXT("the game was still running 15 s after the click");
		return false;
	}, 15.0f);
	Step.FailCode = 4;
}

void UNexusUIFlowSubsystem::BuildMenusFlow()
{
	Add(TEXT("boot: main menu up, backdrop warmed up, NEW GAME focused"), nullptr, MenuReady(), 90.0f);
	Add(TEXT("snapshot the player's settings (restored before the mission)"), [this](FString& Out)
	{
		TakeSnapshot();
		const TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
		const FVector2D WindowPos = Window.IsValid() ? FVector2D(Window->GetPositionInScreen()) : FVector2D::ZeroVector;
		Out = FString::Printf(TEXT("volume %.2f, sensitivity %.2f, invert %d, quality %s, window %s %dx%d at (%.0f, %.0f)"),
			Snap.Player.MasterVolume, Snap.Player.LookSensitivity, Snap.Player.bInvertLookY ? 1 : 0, QualityNames[FMath::Clamp(Snap.QualityLevel, 0, 3)],
			Snap.bWindowFullscreen ? TEXT("fullscreen") : TEXT("windowed"), Snap.Viewport.X, Snap.Viewport.Y, WindowPos.X, WindowPos.Y);
		return true;
	});
	AddShot(TEXT("UI_01_MainMenu.png"));
	AddAudit(TEXT("main menu"));

	// ---- Mouse: settings -----------------------------------------------------------
	Add(TEXT("main menu: click SETTINGS opens the settings panel"), Click(TEXT("SETTINGS")),
		All({ TextShown(TEXT("Master volume")), ButtonGone(TEXT("NEW GAME")) }));
	AddShot(TEXT("UI_02_Settings.png"));
	AddAudit(TEXT("settings (main menu)"));

	auto VolumeNear = [this](float Target)
	{
		return FProbe([this, Target](FString& Out)
		{
			const float Value = GI()->GetPlayerSettings().MasterVolume;
			const UNexusSaveGame* Saved = Cast<UNexusSaveGame>(UGameplayStatics::LoadGameFromSlot(UNexusGameInstance::GetSettingsSlot(), 0));
			const FString Label = FText::AsPercent(Value).ToString();
			Out = FString::Printf(TEXT("volume %.2f, label \"%s\" %s, saved %.2f"), Value, *Label, FindText(Label) ? TEXT("shown") : TEXT("missing"),
				Saved ? Saved->Settings.MasterVolume : -1.0f);
			return FMath::Abs(Value - Target) <= 0.06f && FindText(Label) && Saved && FMath::IsNearlyEqual(Saved->Settings.MasterVolume, Value, 0.001f);
		});
	};
	Add(TEXT("settings: click the volume slider at 25%"), ClickSlider(0, 0.25f), VolumeNear(0.25f));
	Add(TEXT("settings: click the volume slider at 75%"), ClickSlider(0, 0.75f), VolumeNear(0.75f));
	Add(TEXT("settings: click the sensitivity slider at 50% (range 0.2-3.0)"), ClickSlider(1, 0.5f), [this](FString& Out)
	{
		const float Value = GI()->GetPlayerSettings().LookSensitivity;
		const FString Label = FString::Printf(TEXT("%.2fx"), Value);
		Out = FString::Printf(TEXT("sensitivity %.2f, label \"%s\" %s"), Value, *Label, FindText(Label) ? TEXT("shown") : TEXT("missing"));
		return FMath::Abs(Value - 1.6f) <= 0.15f && FindText(Label) != nullptr;
	});
	auto InvertIs = [this](bool bExpected)
	{
		return FProbe([this, bExpected](FString& Out)
		{
			const bool bValue = GI()->GetPlayerSettings().bInvertLookY;
			const TArray<UCheckBox*> Boxes = ShownWidgets<UCheckBox>();
			const bool bBox = Boxes.Num() > 0 && Boxes[0]->IsChecked();
			Out = FString::Printf(TEXT("invert %d, checkbox %d"), bValue ? 1 : 0, bBox ? 1 : 0);
			return bValue == bExpected && bBox == bExpected;
		});
	};
	// Boxes in panel order: 0 = Invert look Y, 1 = Vibration
	auto ClickCheckbox = [this](int32 Index)
	{
		return FProbe([this, Index](FString& Out)
		{
			const TArray<UCheckBox*> Boxes = ShownWidgets<UCheckBox>();
			return ClickWidget(Boxes.IsValidIndex(Index) ? Boxes[Index] : nullptr, FVector2D(0.5f, 0.5f), Out);
		});
	};
	Add(TEXT("settings: click Invert look Y"), ClickCheckbox(0), [this, InvertIs](FString& Out) { return InvertIs(!Snap.Player.bInvertLookY)(Out); });
	Add(TEXT("settings: click Invert look Y again"), ClickCheckbox(0), [this, InvertIs](FString& Out) { return InvertIs(Snap.Player.bInvertLookY)(Out); });
	// Vibration: the setting, its checkbox and the saved slot all agree after each click
	auto VibrationIs = [this](bool bExpected)
	{
		return FProbe([this, bExpected](FString& Out)
		{
			const bool bValue = GI()->GetPlayerSettings().bVibration;
			const TArray<UCheckBox*> Boxes = ShownWidgets<UCheckBox>();
			const bool bBox = Boxes.Num() > 1 && Boxes[1]->IsChecked();
			const UNexusSaveGame* Saved = Cast<UNexusSaveGame>(UGameplayStatics::LoadGameFromSlot(UNexusGameInstance::GetSettingsSlot(), 0));
			Out = FString::Printf(TEXT("vibration %d, checkbox %d, saved %d"), bValue ? 1 : 0, bBox ? 1 : 0, Saved ? (Saved->Settings.bVibration ? 1 : 0) : -1);
			return bValue == bExpected && bBox == bExpected && Saved && Saved->Settings.bVibration == bExpected;
		});
	};
	Add(TEXT("settings: click Vibration"), ClickCheckbox(1), [this, VibrationIs](FString& Out) { return VibrationIs(!Snap.Player.bVibration)(Out); });
	Add(TEXT("settings: click Vibration again"), ClickCheckbox(1), [this, VibrationIs](FString& Out) { return VibrationIs(Snap.Player.bVibration)(Out); });

	// Through the settings panel: a label alone is ambiguous since "MEDIUM" is also a difficulty (ADR-032)
	auto SettingsPanel = [this]() -> UNexusSettingsPanel*
	{
		const TArray<UNexusSettingsPanel*> Panels = ShownWidgets<UNexusSettingsPanel>();
		return Panels.Num() > 0 ? Panels[0] : nullptr;
	};
	auto QualityButton = [SettingsPanel]() -> UButton*
	{
		const UNexusSettingsPanel* Panel = SettingsPanel();
		return Panel ? Panel->GetQualityButton() : nullptr;
	};
	auto DifficultyButton = [SettingsPanel]() -> UButton*
	{
		const UNexusSettingsPanel* Panel = SettingsPanel();
		return Panel ? Panel->GetDifficultyButton() : nullptr;
	};
	// Difficulty: three presses go round Easy -> Medium -> Hard and back to where the player had it. Each press must change
	// the label, the saved setting and what the game applies (the hero's integrity scale)
	for (int32 Press = 1; Press <= 3; ++Press)
	{
		Add(FString::Printf(TEXT("settings: click Difficulty (%d of 3, cycles back to the start)"), Press), [DifficultyButton, this](FString& Out)
		{
			return ClickWidget(DifficultyButton(), FVector2D(0.5f, 0.5f), Out);
		}, [this, Press, DifficultyButton](FString& Out)
		{
			const ENexusDifficulty Expected = static_cast<ENexusDifficulty>((static_cast<int32>(Snap.Player.Difficulty) + Press) % 3);
			const UButton* Button = DifficultyButton();
			const FString Label = Button ? LabelOf(Button) : TEXT("?");
			const UNexusSaveGame* Saved = Cast<UNexusSaveGame>(UGameplayStatics::LoadGameFromSlot(UNexusGameInstance::GetSettingsSlot(), 0));
			const bool bSaved = Saved && Saved->Settings.Difficulty == Expected;
			const ENexusDifficulty Live = GI()->GetDifficulty();
			Out = FString::Printf(TEXT("difficulty %s, label %s, saved %s, integrity scale %.1f"), *NexusDifficulty::Name(Live).ToString(), *Label,
				bSaved ? TEXT("yes") : TEXT("no"), NexusDifficulty::CurrentTuning(this).PlayerMaxHPScale);
			return Live == Expected && Label == NexusDifficulty::Name(Expected).ToString() && bSaved;
		}, 8.0f);
	}
	for (int32 Press = 1; Press <= 4; ++Press)
	{
		Add(FString::Printf(TEXT("settings: click Graphics quality (%d of 4, cycles back to the start)"), Press), [QualityButton, this](FString& Out)
		{
			return ClickWidget(QualityButton(), FVector2D(0.5f, 0.5f), Out);
		}, [this, Press, QualityButton](FString& Out)
		{
			const int32 Expected = (Snap.QualityLevel + Press) % 4;
			const Scalability::FQualityLevels Live = Scalability::GetQualityLevels();
			const UButton* Button = QualityButton();
			const FString Label = Button ? LabelOf(Button) : TEXT("?");
			Out = FString::Printf(TEXT("setting %d, live shadows %d textures %d, label %s"), GI()->GetGraphicsQuality(), Live.ShadowQuality, Live.TextureQuality, *Label);
			return GI()->GetGraphicsQuality() == Expected && Live.ShadowQuality == Expected && Live.TextureQuality == Expected && Label == QualityNames[Expected];
		}, 10.0f);
		if (Press == 1)
		{
			// One frame at the next quality level, with a draw count: the backdrop must stay visible
			Add(TEXT("settings: the menu backdrop still draws after a quality change"), nullptr, [this](FString& Out)
			{
				Out = DrawnPrimitives();
				return !Out.StartsWith(TEXT("0 of"));
			}, 20.0f, 2.0f).bSoft = true;
			AddShot(TEXT("UI_03_QualityChanged.png"));
		}
	}

	auto DisplayButton = [this]() -> UButton*
	{
		UButton* Button = FindButton(TEXT("WINDOWED"));
		return Button ? Button : FindButton(TEXT("FULLSCREEN"));
	};
	auto DisplayMatches = [this, DisplayButton](bool bExpectFullscreen, bool bExpectSnapSize)
	{
		return FProbe([this, DisplayButton, bExpectFullscreen, bExpectSnapSize](FString& Out)
		{
			const bool bFull = WindowIsFullscreen();
			const UButton* Button = DisplayButton();
			const FString Label = Button ? LabelOf(Button) : TEXT("?");
			const FIntPoint Size = ViewportSize();
			Out = FString::Printf(TEXT("window %s %dx%d, label %s"), bFull ? TEXT("fullscreen") : TEXT("windowed"), Size.X, Size.Y, *Label);
			return bFull == bExpectFullscreen && Label == (bFull ? TEXT("FULLSCREEN") : TEXT("WINDOWED")) && (!bExpectSnapSize || Size == Snap.Viewport);
		});
	};
	Add(TEXT("settings: the Display mode label matches the window"), nullptr,
		[this, DisplayMatches](FString& Out) { return DisplayMatches(Snap.bWindowFullscreen, true)(Out); }).bSoft = true;
	Add(TEXT("settings: click Display mode switches the window mode"), [this, DisplayButton](FString& Out)
	{
		return ClickWidget(DisplayButton(), FVector2D(0.5f, 0.5f), Out);
	}, [this, DisplayMatches](FString& Out) { return DisplayMatches(!Snap.bWindowFullscreen, false)(Out); }, 10.0f, 0.4f).bSoft = true;
	Add(TEXT("settings: click Display mode again restores the window and its size"), [this, DisplayButton](FString& Out)
	{
		return ClickWidget(DisplayButton(), FVector2D(0.5f, 0.5f), Out);
	}, [this, DisplayMatches](FString& Out) { return DisplayMatches(Snap.bWindowFullscreen, true)(Out); }, 10.0f, 1.5f).bSoft = true;

	Add(TEXT("keyboard: Escape leaves settings, focus back on NEW GAME"), Press({ EKeys::Escape }),
		All({ ButtonShown(TEXT("NEW GAME")), Focused(TEXT("NEW GAME")) }), 8.0f, 1.0f);

	// ---- Mouse: controls --------------------------------------------------------------
	Add(TEXT("main menu: click CONTROLS opens the controls list"), Click(TEXT("CONTROLS")), TextShown(TEXT("KEYBOARD / MOUSE")));
	AddShot(TEXT("UI_04_Controls.png"));
	AddAudit(TEXT("controls (main menu)"));
	Add(TEXT("controls: click BACK returns to the main buttons"), Click(TEXT("BACK")),
		All({ ButtonShown(TEXT("NEW GAME")), Focused(TEXT("NEW GAME")) }));

	// ---- Gamepad and keyboard navigation ------------------------------------------------
	Add(TEXT("gamepad: D-pad down moves focus to SELECT SECTOR"), Press({ EKeys::Gamepad_DPad_Down }), Focused(TEXT("SELECT SECTOR")));
	Add(TEXT("gamepad: D-pad down moves focus to SETTINGS"), Press({ EKeys::Gamepad_DPad_Down }), Focused(TEXT("SETTINGS")));
	AddShot(TEXT("UI_05_GamepadFocus.png"));
	Add(TEXT("gamepad: D-pad down moves focus to CONTROLS"), Press({ EKeys::Gamepad_DPad_Down }), Focused(TEXT("CONTROLS")));
	Add(TEXT("gamepad: D-pad up moves focus back to SETTINGS"), Press({ EKeys::Gamepad_DPad_Up }), Focused(TEXT("SETTINGS")));
	Add(TEXT("gamepad: A opens settings with the volume slider focused"), Press({ EKeys::Gamepad_FaceButton_Bottom }),
		All({ TextShown(TEXT("Master volume")), SliderFocused(0) }));
	Add(TEXT("gamepad: A (grab slider), D-pad right, A (release) raises the volume one step"), [this](FString& Out)
	{
		ValueBefore = GI()->GetPlayerSettings().MasterVolume;
		QueueKeys({ EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_FaceButton_Bottom });
		return true;
	}, [this](FString& Out)
	{
		const float Value = GI()->GetPlayerSettings().MasterVolume;
		Out = FString::Printf(TEXT("volume %.2f -> %.2f"), ValueBefore, Value);
		return FMath::IsNearlyEqual(Value, FMath::Min(ValueBefore + 0.05f, 1.0f), 0.011f);
	});
	Add(TEXT("gamepad: B leaves settings, focus back on NEW GAME"), Press({ EKeys::Gamepad_FaceButton_Right }),
		All({ ButtonShown(TEXT("NEW GAME")), Focused(TEXT("NEW GAME")) }));
	Add(TEXT("keyboard: Down, Down, Down, Enter opens the controls list"), Press({ EKeys::Down, EKeys::Down, EKeys::Down, EKeys::Enter }), TextShown(TEXT("KEYBOARD / MOUSE")));
	Add(TEXT("keyboard: Escape returns to the main buttons"), Press({ EKeys::Escape }), ButtonShown(TEXT("NEW GAME")));

	// ---- Sector select (ADR-024): with no progress only sector 1 is open ------------------
	Add(TEXT("main menu: click SELECT SECTOR opens the sector list, sector 1 focused"), Click(TEXT("SELECT SECTOR")), [this](FString& Out)
	{
		TArray<FString> Problems;
		const int32 Count = GI()->GetLevelCount();
		const FString First = FString::Printf(TEXT("01   %s"), *GI()->GetLevels()[0].Title.ToUpper());
		const UButton* FirstButton = FindButton(*First);
		if (!FirstButton || !FirstButton->GetIsEnabled() || !FirstButton->HasKeyboardFocus())
		{
			Problems.Add(FString::Printf(TEXT("%s: shown %d, enabled %d, focus on %s"), *First, FirstButton ? 1 : 0,
				FirstButton && FirstButton->GetIsEnabled() ? 1 : 0, *FocusedName()));
		}
		int32 Locked = 0;
		for (int32 i = 1; i < Count; ++i)
		{
			const UButton* Btn = FindButton(*FString::Printf(TEXT("%02d   LOCKED"), i + 1));
			if (!Btn || Btn->GetIsEnabled())
			{
				Problems.Add(FString::Printf(TEXT("sector %d not shown as locked"), i + 1));
			}
			else
			{
				++Locked;
			}
		}
		Out = Problems.Num() > 0 ? FString::Join(Problems, TEXT("; ")) : FString::Printf(TEXT("%d sectors listed, sector 1 open and focused, %d locked"), Count, Locked);
		return Problems.Num() == 0;
	});
	AddShot(TEXT("UI_05b_SectorSelect.png"));
	AddAudit(TEXT("sector select"));
	Add(TEXT("sector select: Escape returns to the main buttons, NEW GAME focused"), Press({ EKeys::Escape }),
		All({ ButtonShown(TEXT("NEW GAME")), Focused(TEXT("NEW GAME")) }), 8.0f, 1.0f);
	Add(TEXT("restore the player's settings from the snapshot"), [this](FString& Out)
	{
		RestoreSnapshot();
		Out = FString::Printf(TEXT("volume %.2f, sensitivity %.2f, invert %d, quality %s, saved window mode %d %dx%d"),
			GI()->GetPlayerSettings().MasterVolume, GI()->GetPlayerSettings().LookSensitivity, GI()->GetPlayerSettings().bInvertLookY ? 1 : 0,
			QualityNames[FMath::Clamp(GI()->GetGraphicsQuality(), 0, 3)], Snap.SavedWindowMode, Snap.SavedResolution.X, Snap.SavedResolution.Y);
		return true;
	});

	// ---- Mission, pause menu, restart ---------------------------------------------------
	Add(TEXT("main menu: click NEW GAME loads the district"), Click(TEXT("NEW GAME")), All({ NewMapLoaded(), DistrictReady() }), 120.0f);
	Add(TEXT("district: fresh start state"), nullptr, FreshMission(), 8.0f, 1.0f);
	AddShot(TEXT("UI_06_Arrival.png"));
	AddAudit(TEXT("HUD at the arrival platform"));
	// The briefing terminal panel is only open while the hero stands at the terminal: audit it the moment it appears
	Add(TEXT("district: autopilot reads the briefing terminal; its panel opens"), StartAutopilot(1), [this](FString& Out)
	{
		if (!FindText(TEXT("NEXUS DISTRICT NETWORK // TERMINAL")))
		{
			Out = TEXT("terminal panel not open");
			return false;
		}
		FScreenshotRequest::RequestScreenshot(TEXT("UI_06b_Terminal.png"), true, false);
		TerminalAudit = AuditLayout(TEXT("briefing terminal"), bTerminalAuditOk);
		Out = TEXT("terminal panel open");
		return true;
	}, 120.0f);
	Add(TEXT("layout: briefing terminal (measured while it was open)"), [this](FString& Out)
	{
		Out = TerminalAudit;
		return bTerminalAuditOk;
	}, nullptr, 8.0f, 0.0f).bSoft = true;
	Add(TEXT("district: autopilot restores the first power station"), nullptr, NodesAtLeast(1), 200.0f);

	Add(TEXT("keyboard: Escape pauses the game"), Press({ EKeys::Escape }), PausedWithMenu(), 8.0f, 1.0f);
	AddShot(TEXT("UI_07_Pause.png"));
	AddAudit(TEXT("pause menu"));
	Add(TEXT("pause: click SETTINGS opens settings, the game stays paused"), Click(TEXT("SETTINGS")),
		All({ TextShown(TEXT("Master volume")), FProbe([this](FString& Out)
		{
			const bool bPaused = CurrentWorld() && CurrentWorld()->IsPaused();
			Out = bPaused ? TEXT("still paused") : TEXT("NOT paused");
			return bPaused;
		}) }));
	AddAudit(TEXT("settings (pause menu)"));
	Add(TEXT("pause settings: Escape returns to the pause buttons, still paused"), Press({ EKeys::Escape }), PausedWithMenu());
	Add(TEXT("pause: click CONTROLS opens the controls list"), Click(TEXT("CONTROLS")), TextShown(TEXT("KEYBOARD / MOUSE")));
	Add(TEXT("pause controls: gamepad B returns to the pause buttons, still paused"), Press({ EKeys::Gamepad_FaceButton_Right }), PausedWithMenu());
	Add(TEXT("pause: Escape resumes the game"), Press({ EKeys::Escape }), Resumed());
	Add(TEXT("keyboard: P pauses the game"), Press({ EKeys::P }), PausedWithMenu(), 8.0f, 1.0f);
	Add(TEXT("pause: click RESUME resumes the game"), Click(TEXT("RESUME")), Resumed());
	Add(TEXT("gamepad: Menu button pauses the game"), Press({ EKeys::Gamepad_Special_Right }), PausedWithMenu(), 8.0f, 1.0f);
	Add(TEXT("pause: click RESTART SECTOR reloads the district"), Click(TEXT("RESTART SECTOR")), All({ NewMapLoaded(), DistrictReady() }), 120.0f);
	Add(TEXT("district after restart: fresh run state"), nullptr, FreshMission(), 8.0f, 1.0f);
	AddShot(TEXT("UI_08_AfterRestart.png"));
	Add(TEXT("keyboard: Escape pauses the game"), Press({ EKeys::Escape }), PausedWithMenu(), 8.0f, 1.0f);
	Add(TEXT("pause: click MAIN MENU returns to the main menu"), Click(TEXT("MAIN MENU")), All({ NewMapLoaded(), MenuReady() }), 120.0f);
	AddShot(TEXT("UI_09_BackToMenu.png"));
	AddQuit(TEXT("main menu: click QUIT closes the game"), TEXT("QUIT"));
}

void UNexusUIFlowSubsystem::BuildReplayFlow()
{
	// With a campaign (ADR-024) the first level ends on SECTOR 1 / N SECURED: NEXT SECTOR, REPLAY SECTOR, MAIN MENU.
	// A one-level game ends on SIGNAL RESTORED: PLAY AGAIN, MAIN MENU.
	const bool bCampaign = GI() && GI()->GetLevelCount() > 1;
	const TCHAR* Primary = bCampaign ? TEXT("NEXT SECTOR") : TEXT("PLAY AGAIN");
	const TCHAR* Replay = bCampaign ? TEXT("REPLAY SECTOR") : TEXT("PLAY AGAIN");

	Add(TEXT("boot: main menu up, backdrop warmed up, NEW GAME focused"), nullptr, MenuReady(), 90.0f);
	Add(TEXT("main menu: click NEW GAME loads the district"), Click(TEXT("NEW GAME")), All({ NewMapLoaded(), DistrictReady() }), 120.0f);
	Add(TEXT("district: autopilot plays the whole level to its end screen"), StartAutopilot(0), EndScreenShown(), 300.0f);
	AddShot(TEXT("UI_R1_EndScreen.png"));
	AddAudit(TEXT("end screen"));
	Add(FString::Printf(TEXT("end screen: %s focused, cursor shown"), Primary), nullptr, All({ Focused(Primary), FProbe([this](FString& Out)
	{
		const APlayerController* PC = PlayerController();
		Out = PC && PC->ShouldShowMouseCursor() ? TEXT("cursor shown") : TEXT("cursor hidden");
		return PC && PC->ShouldShowMouseCursor();
	}) }));
	Add(FString::Printf(TEXT("end screen: click %s reloads the district"), Replay), [this, Replay](FString& Out)
	{
		MarkTime = FPlatformTime::Seconds();
		return ClickWidget(FindButton(Replay), FVector2D(0.5f, 0.5f), Out);
	}, All({ NewMapLoaded(), DistrictReady() }), 120.0f);
	Add(TEXT("district after the replay: fresh run state (gateway locked, no stations)"), nullptr, FreshMission(), 8.0f, 1.0f);
	AddShot(TEXT("UI_R2_AfterPlayAgain.png"));
	Add(TEXT("district: autopilot completes the level a second time"), StartAutopilot(0), EndScreenShown(), 300.0f);
	Add(TEXT("end screen: the second run's stats are its own"), nullptr, [this](FString& Out)
	{
		const ANexusGameMode* GM = CurrentWorld() ? CurrentWorld()->GetAuthGameMode<ANexusGameMode>() : nullptr;
		if (!GM)
		{
			Out = TEXT("no mission game mode");
			return false;
		}
		const FNexusMissionStats Stats = GM->GetStats();
		const double Since = FPlatformTime::Seconds() - MarkTime;
		Out = FString::Printf(TEXT("mission time %.1f s (%.1f s of real time since the replay), stations %d/%d, units disabled %d, logs %d/%d, reboots %d"),
			Stats.ElapsedSeconds, Since, Stats.NodesActivated, Stats.NodesTotal, Stats.EnemiesDisabled, Stats.LogsFound, Stats.LogsTotal, Stats.Respawns);
		return Stats.NodesActivated == Stats.NodesTotal && Stats.NodesTotal > 0 && Stats.ElapsedSeconds <= Since + 1.0;
	});
	// The second completion compares with the first (ADR-030): a slower run lists the stored best time, a faster one
	// says "(new best)"; the stats block must say one of them, and still fit
	Add(TEXT("end screen: the second run shows the best time or a new best"), nullptr, [this](FString& Out)
	{
		for (UTextBlock* Block : ShownWidgets<UTextBlock>())
		{
			const FString Shown = Block->GetText().ToString();
			if (Shown.StartsWith(TEXT("Sector time")))
			{
				const int32 Best = Shown.Find(TEXT("Best time"));
				const bool bNew = Shown.Contains(TEXT("(new best)"));
				Out = bNew ? TEXT("\"(new best)\" shown") : Best != INDEX_NONE ? TEXT("\"") + Shown.Mid(Best).Left(Shown.Mid(Best).Find(TEXT("\n"))) + TEXT("\" shown")
				                                                  : TEXT("neither the best time nor a new best is shown: ") + Shown.Replace(TEXT("\n"), TEXT(" / "));
				return bNew || Best != INDEX_NONE;
			}
		}
		Out = TEXT("no stats text on screen");
		return false;
	}, 8.0f, 0.5f);
	AddShot(TEXT("UI_R1b_SecondEndScreen.png"));
	AddAudit(TEXT("end screen (second run)"));
	if (bCampaign)
	{
		Add(TEXT("end screen: D-pad down moves focus to REPLAY SECTOR"), Press({ EKeys::Gamepad_DPad_Down }), Focused(TEXT("REPLAY SECTOR")));
	}
	Add(TEXT("end screen: D-pad down moves focus to MAIN MENU"), Press({ EKeys::Gamepad_DPad_Down }), Focused(TEXT("MAIN MENU")));
	Add(TEXT("end screen: gamepad A on MAIN MENU returns to the main menu"), Press({ EKeys::Gamepad_FaceButton_Bottom }), All({ NewMapLoaded(), MenuReady() }), 120.0f);
	AddShot(TEXT("UI_R3_BackToMenu.png"));
	if (bCampaign)
	{
		// Progress was saved when sector 1 was secured: CONTINUE is offered and opens sector 2
		Add(TEXT("main menu: click CONTINUE opens sector 2"), Click(TEXT("CONTINUE")), All({ NewMapLoaded(), DistrictReady(), FProbe([this](FString& Out)
		{
			Out = FString::Printf(TEXT("campaign level %d/%d (%s)"), GI()->GetCurrentLevelIndex() + 1, GI()->GetLevelCount(),
				GI()->GetCurrentLevel() ? *GI()->GetCurrentLevel()->Title : TEXT("none"));
			return GI()->GetCurrentLevelIndex() == 1;
		}) }), 120.0f);
		Add(TEXT("sector 2: fresh run state"), nullptr, FreshMission(), 8.0f, 1.0f);
		AddShot(TEXT("UI_R4_Sector2.png"));
		AddAudit(TEXT("HUD in sector 2"));
	}
	else
	{
		Add(TEXT("main menu: click NEW GAME loads the district again"), Click(TEXT("NEW GAME")), All({ NewMapLoaded(), DistrictReady() }), 120.0f);
		Add(TEXT("district: fresh run state"), nullptr, FreshMission(), 8.0f, 1.0f);
	}
	Add(TEXT("keyboard: Escape pauses the game"), Press({ EKeys::Escape }), PausedWithMenu(), 8.0f, 1.0f);
	AddQuit(TEXT("pause: click QUIT TO DESKTOP closes the game"), TEXT("QUIT TO DESKTOP"));
}

void UNexusUIFlowSubsystem::BuildGameplayFlow()
{
	// A player's start (menu, NEW GAME), then the live gameplay acceptance checks of ADR-023 in the district
	Add(TEXT("boot: main menu up, backdrop warmed up, NEW GAME focused"), nullptr, MenuReady(), 90.0f);
	Add(TEXT("main menu: click NEW GAME loads the district"), Click(TEXT("NEW GAME")), All({ NewMapLoaded(), DistrictReady() }), 120.0f);
	Add(TEXT("district: live gameplay checks (interaction prompt, patrols, detection and fairness, search and return, stall recovery)"),
		StartGameplayQA(), GameplayQAFinished(), 600.0f);
	Add(TEXT("gameplay checks: verdict"), [this](FString& Out)
	{
		const UNexusGameplayQASubsystem* QA = CurrentWorld() ? CurrentWorld()->GetSubsystem<UNexusGameplayQASubsystem>() : nullptr;
		Out = QA ? QA->GetSummary() : TEXT("no gameplay QA in this world");
		return QA && QA->HasPassed();
	});
	AddShot(TEXT("UI_G1_AfterGameplayChecks.png"));
	Add(TEXT("keyboard: Escape pauses the game"), Press({ EKeys::Escape }), PausedWithMenu(), 8.0f, 1.0f);
	AddQuit(TEXT("pause: click QUIT TO DESKTOP closes the game"), TEXT("QUIT TO DESKTOP"));
}

// ---------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::Click(const FString& Label)
{
	return [this, Label](FString& Out)
	{
		if (ClickWidget(FindButton(Label), FVector2D(0.5f, 0.5f), Out))
		{
			return true;
		}
		Out = FString::Printf(TEXT("button \"%s\": %s"), *Label, *Out);
		return false;
	};
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::Press(const TArray<FKey>& Keys)
{
	return [this, Keys](FString& Out)
	{
		QueueKeys(Keys);
		return true;
	};
}

TArray<USlider*> UNexusUIFlowSubsystem::SlidersTopDown() const
{
	TArray<USlider*> Sliders = ShownWidgets<USlider>();
	Sliders.Sort([](const USlider& A, const USlider& B)
	{
		return A.GetCachedGeometry().GetAbsolutePosition().Y < B.GetCachedGeometry().GetAbsolutePosition().Y;
	});
	return Sliders;
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::ClickSlider(int32 IndexFromTop, float Fraction)
{
	return [this, IndexFromTop, Fraction](FString& Out)
	{
		const TArray<USlider*> Sliders = SlidersTopDown();
		return ClickWidget(Sliders.IsValidIndex(IndexFromTop) ? Sliders[IndexFromTop] : nullptr, FVector2D(Fraction, 0.5f), Out);
	};
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::StartAutopilot(int32 StopAfterNodes)
{
	return [this, StopAfterNodes](FString& Out)
	{
		APlayerController* PC = PlayerController();
		UNexusAutopilotComponent* Autopilot = PC ? PC->FindComponentByClass<UNexusAutopilotComponent>() : nullptr;
		if (!Autopilot)
		{
			Out = TEXT("no autopilot on the player controller");
			return false;
		}
		Autopilot->BeginRun(StopAfterNodes);
		return true;
	};
}

bool UNexusUIFlowSubsystem::ClickWidget(UWidget* Widget, const FVector2D& Uv, FString& Out)
{
	if (!Widget)
	{
		Out = TEXT("not found on screen");
		return false;
	}
	if (EffectiveOpacity(Widget) < 0.5f)
	{
		Out = TEXT("not visible");
		return false;
	}
	const TSharedPtr<SWidget> Slate = Widget->GetCachedWidget();
	if (!Slate.IsValid() || !GEngine || !GEngine->GameViewport)
	{
		Out = TEXT("no Slate widget or game viewport");
		return false;
	}
	// Tick-space geometry is in desktop coordinates, like mouse events and the hit test. (Paint-space geometry is
	// relative to the window: the first version of this driver used it and clicked beside every button.)
	const FGeometry& Geometry = Slate->GetTickSpaceGeometry();
	const FVector2D LocalSize(Geometry.GetLocalSize());
	if (LocalSize.X < 1.0 || LocalSize.Y < 1.0)
	{
		Out = TEXT("not laid out yet");
		return false;
	}
	const FVector2D Position(Geometry.LocalToAbsolute(LocalSize * Uv));

	// A player can only click what is on top: hit-test first, the same way Slate routes the real click
	FSlateApplication& App = FSlateApplication::Get();
	const FWidgetPath Path = App.LocateWindowUnderMouse(Position, App.GetInteractiveTopLevelWindows());
	if (!Path.IsValid() || !Path.ContainsWidget(Slate.Get()))
	{
		// Name the UMG widget that is on top, with its owner and rectangle, so the report says what to fix
		FString Top = Path.IsValid() ? Path.GetLastWidget()->ToString() : FString(TEXT("nothing"));
		if (Path.IsValid())
		{
			for (TObjectIterator<UWidget> It; It; ++It)
			{
				if (IsValid(*It) && It->GetCachedWidget() == Path.GetLastWidget())
				{
					const FSlateRect Rect = Path.GetLastWidget()->GetTickSpaceGeometry().GetLayoutBoundingRect();
					const UUserWidget* Owner = It->GetTypedOuter<UUserWidget>();
					Top = FString::Printf(TEXT("%s %s in %s, rect (%.0f, %.0f)-(%.0f, %.0f), visibility %d, opacity %.2f"), *It->GetClass()->GetName(), *It->GetName(),
						Owner ? *Owner->GetClass()->GetName() : TEXT("?"), Rect.Left, Rect.Top, Rect.Right, Rect.Bottom,
						static_cast<int32>(It->GetVisibility()), EffectiveOpacity(*It));
					break;
				}
			}
		}
		Out = FString::Printf(TEXT("covered: the top widget at (%.0f, %.0f) is %s"), Position.X, Position.Y, *Top);
		return false;
	}

	// A widget holding the mouse capture receives the click instead of the button under the cursor: name it
	FString CaptorNote;
	if (const TSharedPtr<FSlateUser> User = App.GetCursorUser())
	{
		if (const TSharedPtr<SWidget> Captor = User->GetCursorCaptor())
		{
			CaptorNote = FString::Printf(TEXT("; the mouse was captured by %s"), *Captor->GetTypeAsString());
		}
	}

	const TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow();
	const TSharedPtr<FGenericWindow> NativeWindow = Window.IsValid() ? Window->GetNativeWindow() : nullptr;
	TGuardValue<bool> Synthetic(bSendingSynthetic, true);
	App.ProcessMouseMoveEvent(FPointerEvent(App.GetUserIndexForMouse(), FSlateApplicationBase::CursorPointerIndex, Position,
		FVector2D(App.GetLastCursorPos()), TSet<FKey>(), EKeys::Invalid, 0.0f, FModifierKeysState()));
	App.OnMouseDown(NativeWindow, EMouseButtons::Left, Position);
	App.OnMouseUp(EMouseButtons::Left, Position);
	Out = FString::Printf(TEXT("clicked at (%.0f, %.0f)%s"), Position.X, Position.Y, *CaptorNote);
	return true;
}

void UNexusUIFlowSubsystem::QueueKeys(const TArray<FKey>& Keys)
{
	// Down, then up 0.12 s later; consecutive keys 0.35 s apart, so every press spans several frames
	double At = FPlatformTime::Seconds() + 0.05;
	for (const FKey& Key : Keys)
	{
		InputQueue.Add({ Key, true, At });
		InputQueue.Add({ Key, false, At + 0.12 });
		At += 0.35;
	}
}

void UNexusUIFlowSubsystem::SendKey(const FKey& Key, bool bDown)
{
	FSlateApplication& App = FSlateApplication::Get();
	TGuardValue<bool> Synthetic(bSendingSynthetic, true);
	if (Key.IsGamepadKey())
	{
		const IPlatformInputDeviceMapper& Mapper = IPlatformInputDeviceMapper::Get();
		if (bDown)
		{
			App.OnControllerButtonPressed(Key.GetFName(), Mapper.GetPrimaryPlatformUser(), Mapper.GetDefaultInputDevice(), false);
		}
		else
		{
			App.OnControllerButtonReleased(Key.GetFName(), Mapper.GetPrimaryPlatformUser(), Mapper.GetDefaultInputDevice(), false);
		}
		return;
	}
	const uint32* KeyCode = nullptr;
	const uint32* CharCode = nullptr;
	FInputKeyManager::Get().GetCodesFromKey(Key, KeyCode, CharCode);
	const int32 Code = KeyCode ? static_cast<int32>(*KeyCode) : 0;
	const uint32 Char = CharCode ? *CharCode : 0;
	if (bDown)
	{
		App.OnKeyDown(Code, Char, false);
	}
	else
	{
		App.OnKeyUp(Code, Char, false);
	}
}

// ---------------------------------------------------------------------------
// Checks
// ---------------------------------------------------------------------------

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::All(TArray<FProbe> Probes)
{
	return [Probes](FString& Out)
	{
		TArray<FString> Parts;
		bool bOk = true;
		for (const FProbe& Probe : Probes)
		{
			if (!Probe)
			{
				continue;
			}
			FString Part;
			bOk &= Probe(Part);
			if (!Part.IsEmpty())
			{
				Parts.Add(Part);
			}
		}
		Out = FString::Join(Parts, TEXT("; "));
		return bOk;
	};
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::TextShown(const FString& Text)
{
	return [this, Text](FString& Out)
	{
		const bool bShown = FindText(Text) != nullptr;
		Out = FString::Printf(TEXT("\"%s\" %s"), *Text, bShown ? TEXT("shown") : TEXT("not shown"));
		return bShown;
	};
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::ButtonShown(const FString& Label, float MinOpacity)
{
	return [this, Label, MinOpacity](FString& Out)
	{
		const UButton* Button = FindButton(Label);
		const float Opacity = Button ? EffectiveOpacity(Button) : 0.0f;
		Out = Button ? FString::Printf(TEXT("%s shown (opacity %.2f)"), *Label, Opacity) : FString::Printf(TEXT("%s not shown"), *Label);
		return Opacity >= MinOpacity;
	};
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::ButtonGone(const FString& Label)
{
	return [this, Label](FString& Out)
	{
		const bool bGone = FindButton(Label) == nullptr;
		Out = FString::Printf(TEXT("%s %s"), *Label, bGone ? TEXT("hidden") : TEXT("still shown"));
		return bGone;
	};
}

FString UNexusUIFlowSubsystem::FocusedName() const
{
	const TSharedPtr<SWidget> Focus = FSlateApplication::Get().GetKeyboardFocusedWidget();
	if (!Focus.IsValid())
	{
		return TEXT("nothing");
	}
	for (UButton* Button : ShownWidgets<UButton>())
	{
		if (Button->GetCachedWidget() == Focus)
		{
			return LabelOf(Button);
		}
	}
	if (GEngine && GEngine->GameViewport && GEngine->GameViewport->GetGameViewportWidget() == Focus)
	{
		return TEXT("the game viewport");
	}
	return Focus->GetTypeAsString();
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::Focused(const FString& Label)
{
	return [this, Label](FString& Out)
	{
		const UButton* Button = FindButton(Label);
		const bool bFocused = Button && Button->HasKeyboardFocus();
		Out = FString::Printf(TEXT("focus on %s"), *FocusedName());
		return bFocused;
	};
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::SliderFocused(int32 IndexFromTop)
{
	return [this, IndexFromTop](FString& Out)
	{
		const TArray<USlider*> Sliders = SlidersTopDown();
		const bool bFocused = Sliders.IsValidIndex(IndexFromTop) && Sliders[IndexFromTop]->HasKeyboardFocus();
		Out = FString::Printf(TEXT("focus on %s"), bFocused ? TEXT("the volume slider") : *FocusedName());
		return bFocused;
	};
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::NodesAtLeast(int32 Count)
{
	return [this, Count](FString& Out)
	{
		const UNexusObjectiveSubsystem* Objectives = CurrentWorld() ? CurrentWorld()->GetSubsystem<UNexusObjectiveSubsystem>() : nullptr;
		const int32 Active = Objectives ? Objectives->GetActivatedCount() : -1;
		Out = FString::Printf(TEXT("stations online %d/%d"), Active, Objectives ? Objectives->GetTotalCount() : -1);
		return Active >= Count;
	};
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::MenuReady()
{
	return [this](FString& Out)
	{
		UWorld* World = CurrentWorld();
		const ANexusMenuPlayerController* PC = Cast<ANexusMenuPlayerController>(PlayerController());
		if (!World || !PC)
		{
			Out = TEXT("main menu not loaded");
			return false;
		}
		const UNexusWarmupComponent* Warmup = PC->FindComponentByClass<UNexusWarmupComponent>();
		if (Warmup && !Warmup->IsSceneReady())
		{
			Out = TEXT("menu backdrop still warming up");
			return false;
		}
		if (PC->GetMenuWidget() && PC->GetMenuWidget()->IsWarmupBackdropShown())
		{
			Out = TEXT("warm-up still image still cross-fading to the live scene");
			return false;
		}
		// With saved progress the menu offers CONTINUE and focuses it; otherwise NEW GAME has the focus (ADR-024)
		const TCHAR* Expected = GI()->HasProgress() ? TEXT("CONTINUE") : TEXT("NEW GAME");
		const UButton* Start = FindButton(Expected);
		TArray<FString> Problems;
		if (!Start)
		{
			Problems.Add(FString::Printf(TEXT("%s not shown"), Expected));
		}
		else if (!Start->HasKeyboardFocus())
		{
			Problems.Add(FString::Printf(TEXT("focus on %s, not %s"), *FocusedName(), Expected));
		}
		if (!PC->ShouldShowMouseCursor())
		{
			Problems.Add(TEXT("mouse cursor hidden"));
		}
		if (World->IsPaused())
		{
			Problems.Add(TEXT("world paused"));
		}
		Out = Problems.Num() > 0 ? FString::Join(Problems, TEXT("; "))
			: FString::Printf(TEXT("%s, warm-up %.1f s, %s"), *World->GetMapName(), Warmup ? Warmup->GetWarmupSeconds() : 0.0f, *DrawnPrimitives());
		return Problems.Num() == 0;
	};
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::StartGameplayQA()
{
	return [this](FString& Out)
	{
		UNexusGameplayQASubsystem* QA = CurrentWorld() ? CurrentWorld()->GetSubsystem<UNexusGameplayQASubsystem>() : nullptr;
		if (!QA)
		{
			Out = TEXT("no gameplay QA subsystem in the district world");
			return false;
		}
		QA->Begin(false);
		return true;
	};
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::GameplayQAFinished()
{
	return [this](FString& Out)
	{
		const UNexusGameplayQASubsystem* QA = CurrentWorld() ? CurrentWorld()->GetSubsystem<UNexusGameplayQASubsystem>() : nullptr;
		Out = QA ? QA->GetSummary() : TEXT("no gameplay QA subsystem");
		return QA && QA->IsFinished();
	};
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::DistrictReady()
{
	return [this](FString& Out)
	{
		UWorld* World = CurrentWorld();
		const ANexusPlayerController* PC = Cast<ANexusPlayerController>(PlayerController());
		if (!World || !PC || !PC->GetPawn())
		{
			Out = TEXT("district not loaded");
			return false;
		}
		const UNexusWarmupComponent* Warmup = PC->FindComponentByClass<UNexusWarmupComponent>();
		if (Warmup && !Warmup->IsSceneReady())
		{
			Out = TEXT("district still warming up");
			return false;
		}
		Out = FString::Printf(TEXT("%s, warm-up %.1f s"), *World->GetMapName(), Warmup ? Warmup->GetWarmupSeconds() : 0.0f);
		return true;
	};
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::FreshMission()
{
	return [this](FString& Out)
	{
		UWorld* World = CurrentWorld();
		const ANexusPlayerController* PC = Cast<ANexusPlayerController>(PlayerController());
		const ANexusCharacter* Hero = PC ? Cast<ANexusCharacter>(PC->GetPawn()) : nullptr;
		const UNexusObjectiveSubsystem* Objectives = World ? World->GetSubsystem<UNexusObjectiveSubsystem>() : nullptr;
		const ANexusGameMode* GM = World ? World->GetAuthGameMode<ANexusGameMode>() : nullptr;
		if (!World || !PC || !Hero || !Objectives || !GM)
		{
			Out = TEXT("mission not running");
			return false;
		}
		TArray<FString> Problems;
		const int32 Total = Objectives->GetTotalCount();
		if (Objectives->GetActivatedCount() != 0 || Total <= 0)
		{
			Problems.Add(FString::Printf(TEXT("stations %d/%d"), Objectives->GetActivatedCount(), Objectives->GetTotalCount()));
		}
		if (Objectives->GetStage() != ENexusObjectiveStage::FindTerminal)
		{
			Problems.Add(TEXT("objective is past the briefing"));
		}
		int32 Nodes = 0;
		for (TActorIterator<ANexusPowerNode> It(World); It; ++It)
		{
			++Nodes;
			if (Objectives->IsNodeActivated(*It))
			{
				Problems.Add(It->GetName() + TEXT(" already active"));
			}
		}
		int32 Gates = 0;
		for (TActorIterator<ANexusGateway> It(World); It; ++It)
		{
			++Gates;
			if (!It->IsLocked())
			{
				Problems.Add(TEXT("gateway not locked"));
			}
		}
		const FNexusMissionStats Stats = GM->GetStats();
		if (GM->IsMissionComplete() || Stats.EnemiesDisabled != 0 || Stats.Respawns != 0 || Stats.LogsFound != 0 || Stats.ElapsedSeconds > 20.0f)
		{
			Problems.Add(FString::Printf(TEXT("stats carried over: complete %d, units %d, reboots %d, logs %d, time %.1f s"),
				GM->IsMissionComplete() ? 1 : 0, Stats.EnemiesDisabled, Stats.Respawns, Stats.LogsFound, Stats.ElapsedSeconds));
		}
		float StartDistance = TNumericLimits<float>::Max();
		for (TActorIterator<APlayerStart> It(World); It; ++It)
		{
			StartDistance = FMath::Min(StartDistance, static_cast<float>(FVector::Dist(It->GetActorLocation(), Hero->GetActorLocation())));
		}
		if (Hero->IsDead() || StartDistance > 400.0f)
		{
			Problems.Add(FString::Printf(TEXT("hero %s, %.0f cm from the player start"), Hero->IsDead() ? TEXT("dead") : TEXT("alive"), StartDistance));
		}
		if (World->IsPaused() || PC->ShouldShowMouseCursor() || !ViewportHasFocus() || PC->IsInCinematic())
		{
			Problems.Add(FString::Printf(TEXT("input: paused %d, cursor %d, focus on %s, cinematic %d"), World->IsPaused() ? 1 : 0,
				PC->ShouldShowMouseCursor() ? 1 : 0, *FocusedName(), PC->IsInCinematic() ? 1 : 0));
		}
		const FString PowerText = FString::Printf(TEXT("POWER 0/%d"), Total);
		if (!FindText(*PowerText))
		{
			Problems.Add(FString::Printf(TEXT("HUD does not show %s"), *PowerText));
		}
		for (const TCHAR* Leftover : { TEXT("RESUME"), TEXT("PLAY AGAIN"), TEXT("NEXT SECTOR") })
		{
			if (FindButton(Leftover))
			{
				Problems.Add(FString::Printf(TEXT("%s still on screen"), Leftover));
			}
		}
		Out = Problems.Num() > 0 ? FString::Join(Problems, TEXT("; "))
			: FString::Printf(TEXT("%s: stations 0/%d (%d nodes inactive), %d gateway locked, briefing unread, time %.1f s, no units/reboots/logs counted, hero %.0f cm from the start, HUD %s, game input"),
				*World->GetMapName(), Total, Nodes, Gates, Stats.ElapsedSeconds, StartDistance, *PowerText);
		return Problems.Num() == 0;
	};
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::PausedWithMenu()
{
	return [this](FString& Out)
	{
		const UWorld* World = CurrentWorld();
		const APlayerController* PC = PlayerController();
		const UButton* Resume = FindButton(TEXT("RESUME"));
		TArray<FString> Problems;
		if (!World || !World->IsPaused())
		{
			Problems.Add(TEXT("not paused"));
		}
		if (!FindText(TEXT("PAUSED")) || !Resume)
		{
			Problems.Add(TEXT("pause menu not shown"));
		}
		else if (!Resume->HasKeyboardFocus())
		{
			Problems.Add(FString::Printf(TEXT("focus on %s, not RESUME"), *FocusedName()));
		}
		if (!PC || !PC->ShouldShowMouseCursor())
		{
			Problems.Add(TEXT("cursor hidden"));
		}
		Out = Problems.Num() > 0 ? FString::Join(Problems, TEXT("; ")) : FString(TEXT("paused, pause menu shown, RESUME focused, cursor shown"));
		return Problems.Num() == 0;
	};
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::Resumed()
{
	return [this](FString& Out)
	{
		const UWorld* World = CurrentWorld();
		const APlayerController* PC = PlayerController();
		TArray<FString> Problems;
		if (!World || World->IsPaused())
		{
			Problems.Add(TEXT("still paused"));
		}
		if (FindButton(TEXT("RESUME")))
		{
			Problems.Add(TEXT("pause menu still shown"));
		}
		if (!PC || PC->ShouldShowMouseCursor())
		{
			Problems.Add(TEXT("cursor shown"));
		}
		if (!ViewportHasFocus())
		{
			Problems.Add(FString::Printf(TEXT("focus on %s, not the game"), *FocusedName()));
		}
		Out = Problems.Num() > 0 ? FString::Join(Problems, TEXT("; ")) : FString(TEXT("running, menu gone, cursor hidden, game has input focus"));
		return Problems.Num() == 0;
	};
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::NewMapLoaded()
{
	return [this](FString& Out)
	{
		if (MapLoads > MapLoadsAtAction)
		{
			return true;
		}
		Out = TEXT("no map load yet");
		return false;
	};
}

UNexusUIFlowSubsystem::FProbe UNexusUIFlowSubsystem::EndScreenShown()
{
	return [this](FString& Out)
	{
		// A level that is not the last shows SECTOR n / N SECURED with NEXT SECTOR; the last shows SIGNAL RESTORED (ADR-024)
		const bool bFinal = GI()->IsFinalLevel();
		const TCHAR* PrimaryLabel = bFinal ? TEXT("PLAY AGAIN") : TEXT("NEXT SECTOR");
		const FString Header = bFinal ? FString(TEXT("SIGNAL RESTORED"))
			: FString::Printf(TEXT("SECTOR %d / %d SECURED"), GI()->GetCurrentLevelIndex() + 1, GI()->GetLevelCount());
		const UButton* Primary = FindButton(PrimaryLabel);
		const float Opacity = Primary ? EffectiveOpacity(Primary) : 0.0f;
		const bool bShown = Opacity >= 0.99f && FindText(*Header) != nullptr;
		Out = bShown ? FString::Printf(TEXT("end screen fully shown (%s)"), *Header)
			: FString::Printf(TEXT("end screen not shown (%s opacity %.2f, '%s' %s)"), PrimaryLabel, Opacity, *Header, FindText(*Header) ? TEXT("shown") : TEXT("missing"));
		return bShown;
	};
}

// ---------------------------------------------------------------------------
// Widget queries
// ---------------------------------------------------------------------------

UWorld* UNexusUIFlowSubsystem::CurrentWorld() const
{
	return GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
}

APlayerController* UNexusUIFlowSubsystem::PlayerController() const
{
	return GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(CurrentWorld()) : nullptr;
}

float UNexusUIFlowSubsystem::EffectiveOpacity(const UWidget* Widget)
{
	float Opacity = 1.0f;
	const UWidget* Child = nullptr;
	const UWidget* Current = Widget;
	for (int32 Guard = 0; Current && Guard < 64; ++Guard)
	{
		if (!Current->IsVisible())
		{
			return 0.0f;
		}
		Opacity *= Current->GetRenderOpacity();
		if (const UWidgetSwitcher* Switcher = Cast<UWidgetSwitcher>(Current); Switcher && Child && Switcher->GetActiveWidget() != Child)
		{
			return 0.0f;
		}
		Child = Current;
		if (const UPanelWidget* Parent = Current->GetParent())
		{
			Current = Parent;
			continue;
		}
		// Root of a user widget's tree: carry on from the user widget that owns the tree
		const UUserWidget* Owner = Current->GetTypedOuter<UUserWidget>();
		if (Owner && Owner != Current && Owner->WidgetTree && Owner->WidgetTree->RootWidget == Current)
		{
			Current = Owner;
			continue;
		}
		const UUserWidget* Top = Cast<UUserWidget>(Current);
		return Top && Top->IsInViewport() ? Opacity : 0.0f;
	}
	return 0.0f;
}

FString UNexusUIFlowSubsystem::LabelOf(const UButton* Button)
{
	const UTextBlock* Label = Button ? Cast<UTextBlock>(Button->GetContent()) : nullptr;
	return Label ? Label->GetText().ToString() : FString();
}

UButton* UNexusUIFlowSubsystem::FindButton(const FString& Label) const
{
	for (UButton* Button : ShownWidgets<UButton>())
	{
		if (LabelOf(Button) == Label)
		{
			return Button;
		}
	}
	return nullptr;
}

UTextBlock* UNexusUIFlowSubsystem::FindText(const FString& Text) const
{
	for (UTextBlock* Block : ShownWidgets<UTextBlock>())
	{
		if (Block->GetText().ToString() == Text)
		{
			return Block;
		}
	}
	return nullptr;
}

bool UNexusUIFlowSubsystem::ViewportHasFocus() const
{
	const TSharedPtr<SWidget> Focus = FSlateApplication::Get().GetKeyboardFocusedWidget();
	return GEngine && GEngine->GameViewport && Focus.IsValid() && GEngine->GameViewport->GetGameViewportWidget() == Focus;
}

// ---------------------------------------------------------------------------
// Settings snapshot
// ---------------------------------------------------------------------------

bool UNexusUIFlowSubsystem::WindowIsFullscreen() const
{
	const TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
	return Window.IsValid() && Window->GetWindowMode() != EWindowMode::Windowed;
}

FIntPoint UNexusUIFlowSubsystem::ViewportSize() const
{
	return GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport ? GEngine->GameViewport->Viewport->GetSizeXY() : FIntPoint::ZeroValue;
}

void UNexusUIFlowSubsystem::TakeSnapshot()
{
	bSnapshotTaken = true;
	Snap.Player = GI()->GetPlayerSettings();
	Snap.Quality = Scalability::GetQualityLevels();
	Snap.QualityLevel = GI()->GetGraphicsQuality();
	Snap.bWindowFullscreen = WindowIsFullscreen();
	Snap.Viewport = ViewportSize();
	if (const UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
	{
		Snap.SavedWindowMode = static_cast<int32>(Settings->GetFullscreenMode());
		Snap.SavedResolution = Settings->GetScreenResolution();
	}
}

void UNexusUIFlowSubsystem::RestoreSnapshot()
{
	// The test leaves the player's saved preferences exactly as it found them. The live window is already back
	// (the Display mode step toggles twice), so only the saved values are written here, without applying them.
	bSnapshotRestored = true;
	GI()->SetPlayerSettings(Snap.Player);
	if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
	{
		Settings->SetFullscreenMode(EWindowMode::ConvertIntToWindowMode(Snap.SavedWindowMode));
		Settings->SetScreenResolution(Snap.SavedResolution);
		Settings->SaveSettings();
	}
	Scalability::SetQualityLevels(Snap.Quality, true);
	Scalability::SaveState(GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
	{
		Settings->LoadSettings(true);
	}
}

// ---------------------------------------------------------------------------
// Reporting
// ---------------------------------------------------------------------------

FString UNexusUIFlowSubsystem::DrawnPrimitives() const
{
	int32 Visible = 0, Drawn = 0;
	if (UWorld* World = CurrentWorld())
	{
		for (TActorIterator<AActor> It(World); It; ++It)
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
	}
	return FString::Printf(TEXT("%d of %d visible primitives drawn in the last 0.5 s"), Drawn, Visible);
}

FString UNexusUIFlowSubsystem::AuditLayout(const FString& Screen, bool& bOk) const
{
	bOk = true;
	const TSharedPtr<SViewport> ViewportWidget = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetGameViewportWidget() : nullptr;
	if (!ViewportWidget.IsValid())
	{
		bOk = false;
		return TEXT("no game viewport");
	}
	const FSlateRect View = ViewportWidget->GetPaintSpaceGeometry().GetLayoutBoundingRect();

	struct FBox
	{
		FString Text;
		FSlateRect Rect;   // the layout box Slate gave the text
		FSlateRect Ink;    // the part the glyphs fill, assuming left-aligned text
		float EmPixels = 0.0f;
	};
	TArray<FBox> Boxes;
	TArray<FString> Outside, Clipped, Overlaps, Crowded, Small;
	for (UTextBlock* Block : ShownWidgets<UTextBlock>())
	{
		const FString Text = Block->GetText().ToString();
		const TSharedPtr<SWidget> Slate = Block->GetCachedWidget();
		if (Text.TrimStartAndEnd().IsEmpty() || !Slate.IsValid())
		{
			continue;
		}
		const FGeometry& Geometry = Slate->GetPaintSpaceGeometry();
		const FVector2D Allotted(Geometry.GetLocalSize());
		if (Allotted.X < 1.0 || Allotted.Y < 1.0)
		{
			continue;
		}
		FBox& Box = Boxes.AddDefaulted_GetRef();
		Box.Text = Short(Text);
		Box.Rect = Geometry.GetLayoutBoundingRect();
		Box.EmPixels = Block->GetFont().Size * PixelsPerPoint * Geometry.Scale;
		const FVector2D Desired(Slate->GetDesiredSize());
		Box.Ink = FSlateRect(Box.Rect.Left, Box.Rect.Top, Box.Rect.Left + FMath::Min(Desired.X, Allotted.X) * Geometry.Scale, Box.Rect.Bottom);
		if (Desired.X > Allotted.X + 1.0 || Desired.Y > Allotted.Y + 1.0)
		{
			Clipped.Add(FString::Printf(TEXT("\"%s\" needs %.0fx%.0f, has %.0fx%.0f"), *Box.Text, Desired.X, Desired.Y, Allotted.X, Allotted.Y));
		}
		if (Box.Rect.Left < View.Left - 1.0f || Box.Rect.Top < View.Top - 1.0f || Box.Rect.Right > View.Right + 1.0f || Box.Rect.Bottom > View.Bottom + 1.0f)
		{
			Outside.Add(FString::Printf(TEXT("\"%s\""), *Box.Text));
		}
		if (Box.EmPixels < SmallTextPixels)
		{
			Small.AddUnique(FString::Printf(TEXT("\"%s\" %.1f px"), *Box.Text, Box.EmPixels));
		}
	}
	for (int32 A = 0; A < Boxes.Num(); ++A)
	{
		for (int32 B = A + 1; B < Boxes.Num(); ++B)
		{
			const FSlateRect RA = Boxes[A].Rect.InsetBy(FMargin(1.0f));
			const FSlateRect RB = Boxes[B].Rect.InsetBy(FMargin(1.0f));
			if (FSlateRect::DoRectanglesIntersect(RA, RB))
			{
				Overlaps.Add(FString::Printf(TEXT("\"%s\" / \"%s\""), *Boxes[A].Text, *Boxes[B].Text));
				continue;
			}
			// Same line, side by side: the glyphs of the left text must stop a little before the right text starts
			const FBox& Left = Boxes[A].Rect.Left <= Boxes[B].Rect.Left ? Boxes[A] : Boxes[B];
			const FBox& Right = &Left == &Boxes[A] ? Boxes[B] : Boxes[A];
			const float SharedHeight = FMath::Min(Left.Rect.Bottom, Right.Rect.Bottom) - FMath::Max(Left.Rect.Top, Right.Rect.Top);
			const float MinHeight = FMath::Min(Left.Rect.Bottom - Left.Rect.Top, Right.Rect.Bottom - Right.Rect.Top);
			const float Gap = Right.Rect.Left - Left.Ink.Right;
			// 0.6 em: about two word spaces. A column gap narrower than that reads as one phrase ("KEYBOARD / MOUSE GAMEPAD")
			if (SharedHeight > 0.5f * MinHeight && Left.Rect.Right <= Right.Rect.Left + 1.0f && Gap < 0.6f * FMath::Min(Left.EmPixels, Right.EmPixels))
			{
				Crowded.Add(FString::Printf(TEXT("\"%s\" / \"%s\" (%.1f px apart)"), *Left.Text, *Right.Text, Gap));
			}
		}
	}
	const FBox* Smallest = nullptr;
	for (const FBox& Box : Boxes)
	{
		if (!Smallest || Box.EmPixels < Smallest->EmPixels)
		{
			Smallest = &Box;
		}
	}
	bOk = Outside.Num() == 0 && Clipped.Num() == 0 && Overlaps.Num() == 0 && Crowded.Num() == 0;
	auto List = [](const TArray<FString>& Items) { return Items.Num() == 0 ? FString(TEXT("none")) : FString::Join(Items, TEXT(", ")); };
	const FIntPoint Size = ViewportSize();
	return FString::Printf(TEXT("%dx%d, UI scale %.3f: %d texts; smallest %.1f px (\"%s\"); under %.0f px: %s; outside the screen: %s; clipped: %s; overlapping: %s; crowded: %s"),
		Size.X, Size.Y, UWidgetLayoutLibrary::GetViewportScale(GEngine->GameViewport), Boxes.Num(), Smallest ? Smallest->EmPixels : 0.0f,
		Smallest ? *Smallest->Text : TEXT(""), SmallTextPixels, *List(Small), *List(Outside), *List(Clipped), *List(Overlaps), *List(Crowded));
}
