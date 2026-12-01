// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "InputCoreTypes.h"
#include "Scalability.h"
#include "NexusSaveGame.h"
#include "NexusUIFlowSubsystem.generated.h"

class UWidget;
class UButton;
class UTextBlock;
class APlayerController;

/**
 *  Menu and game-flow QA driver (ADR-021). It presses the real menu buttons the way a player does, then checks
 *  what each press did to the game:
 *    - mouse clicks are sent to Slate as move/down/up at the button's centre, through the same FSlateApplication
 *      entry points the Windows message handler calls (the OS cursor is not moved). Before each click a Slate hit
 *      test confirms the button is the top-most widget under that point.
 *    - keys and gamepad buttons enter through FSlateApplication::OnKeyDown/OnControllerButtonPressed, so they take
 *      the normal route: focused widget first, then the game viewport and Enhanced Input.
 *  It lives in the game instance, so one run crosses map loads (menu -> mission -> restart -> menu -> quit).
 *  It also audits the visible text on each screen: inside the viewport, not clipped, no overlaps, size in pixels.
 *
 *  Command line:  -NexusUIFlow=menus     main/pause menu buttons, settings, controls, restart, main menu, quit
 *                 -NexusUIFlow=replay    two full missions: end screen Play Again and Main Menu, pause quit
 *                 -NexusUIFlow=gameplay  START MISSION, then the live gameplay checks (Dev/NexusGameplayQASubsystem,
 *                                        ADR-023), then pause and quit
 *  Output: Saved/Autopilot/UIFlowResult.txt, lines in BootTrace.txt, screenshots UI_*.png.
 *  Exit code: 0 only when the final Quit button closed the game; 1 a step failed; 3 overall timeout; 4 Quit did not close.
 */
UCLASS()
class UNexusUIFlowSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bRunning; }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual bool IsTickableInEditor() const override { return false; }

private:

	using FProbe = TFunction<bool(FString&)>;

	struct FStep
	{
		FString Name;
		FProbe Action;          // runs once after Settle; false fails the step (reason in the string)
		FProbe Check;           // polled until true; empty = done once the action ran
		float Timeout = 8.0f;   // real seconds for the check
		float Settle = 0.4f;    // real seconds before the action, so layout and paint catch up
		bool bSoft = false;     // a failure is recorded and the run continues (the result is still FAIL)
		int32 FailCode = 1;
	};

	struct FQueuedInput
	{
		FKey Key;
		bool bDown = true;
		double At = 0.0;
	};

	// ---- Flow definition ------------------------------------------------------
	void BuildMenusFlow();
	void BuildReplayFlow();
	void BuildGameplayFlow();
	FStep& Add(const FString& Name, FProbe Action, FProbe Check = nullptr, float Timeout = 8.0f, float Settle = 0.4f);
	void AddShot(const FString& FileName);
	void AddAudit(const FString& Screen);
	void AddQuit(const FString& Name, const FString& ButtonLabel);

	// ---- Actions ----------------------------------------------------------------
	FProbe Click(const FString& Label);
	FProbe Press(const TArray<FKey>& Keys);
	FProbe ClickSlider(int32 IndexFromTop, float Fraction);
	FProbe StartAutopilot(int32 StopAfterNodes);
	FProbe StartGameplayQA();
	FProbe GameplayQAFinished();
	bool ClickWidget(UWidget* Widget, const FVector2D& Uv, FString& Out);
	void QueueKeys(const TArray<FKey>& Keys);
	void SendKey(const FKey& Key, bool bDown);

	// ---- Checks -----------------------------------------------------------------
	FProbe All(TArray<FProbe> Probes);
	FProbe TextShown(const FString& Text);
	FProbe ButtonShown(const FString& Label, float MinOpacity = 0.5f);
	FProbe ButtonGone(const FString& Label);
	FProbe Focused(const FString& Label);
	FProbe SliderFocused(int32 IndexFromTop);
	FProbe NodesAtLeast(int32 Count);
	FProbe MenuReady();
	FProbe DistrictReady();
	FProbe FreshMission();
	FProbe PausedWithMenu();
	FProbe Resumed();
	FProbe NewMapLoaded();
	FProbe EndScreenShown();

	// ---- Widget queries -----------------------------------------------------------
	UWorld* CurrentWorld() const;
	APlayerController* PlayerController() const;
	template<class T> TArray<T*> ShownWidgets() const;
	UButton* FindButton(const FString& Label) const;
	UTextBlock* FindText(const FString& Text) const;
	TArray<class USlider*> SlidersTopDown() const;
	FString FocusedName() const;
	class UNexusGameInstance* GI() const;
	static FString LabelOf(const UButton* Button);
	static float EffectiveOpacity(const UWidget* Widget);
	bool ViewportHasFocus() const;

	// ---- Settings snapshot --------------------------------------------------------
	void TakeSnapshot();
	void RestoreSnapshot();
	bool WindowIsFullscreen() const;
	FIntPoint ViewportSize() const;

	// ---- Reporting ------------------------------------------------------------------
	FString AuditLayout(const FString& Screen, bool& bOk) const;
	FString DrawnPrimitives() const;
	void Record(const FString& Line);
	void WriteResult(const TCHAR* Result);
	void Fail(const FString& Reason, int32 ExitCode);
	double Now() const;
	void HandlePostLoadMap(UWorld* World);

	FString Flow;
	bool bRunning = false;

	/** True while this driver sends its own events, so the watcher below can tell them from real ones */
	bool bSendingSynthetic = false;
	int32 RealInputs = 0;
	/** Records real key presses and mouse clicks reaching the game during a run (someone using the desktop) */
	TSharedPtr<class IInputProcessor> RealInputWatcher;
	bool bFinished = false;
	bool bQuitClicked = false;
	double StartTime = 0.0;
	TArray<FStep> Steps;
	int32 StepIndex = 0;
	double StepStart = 0.0;
	int32 FramesInStep = 0;
	bool bActed = false;
	bool bSnapshotTaken = false;
	bool bSnapshotRestored = false;
	FString ActionDetail;
	// Retrying an action that failed before sending input (a page still settling, ADR-030)
	double ActionRetryUntil = 0.0;
	int32 ActionRetries = 0;
	FString FirstActionFailure;
	int32 Passed = 0;
	int32 SoftFails = 0;
	TArray<FString> Report;
	FString ResultPath;
	FString LastResult = TEXT("RUNNING");
	TArray<FQueuedInput> InputQueue;

	int32 MapLoads = 0;
	int32 MapLoadsAtAction = 0;
	double MarkTime = 0.0;
	FString TerminalAudit;
	bool bTerminalAuditOk = true;
	float ValueBefore = 0.0f;

	struct FSnapshot
	{
		FNexusPlayerSettings Player;
		Scalability::FQualityLevels Quality;
		int32 QualityLevel = 3;
		bool bWindowFullscreen = false;
		FIntPoint Viewport = FIntPoint::ZeroValue;
		int32 SavedWindowMode = 0;
		FIntPoint SavedResolution = FIntPoint::ZeroValue;
	} Snap;
};
