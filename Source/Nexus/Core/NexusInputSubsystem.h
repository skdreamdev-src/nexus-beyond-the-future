// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NexusInputSubsystem.generated.h"

class UInputAction;
class UInputMappingContext;

/**
 *  Builds every Enhanced Input action and the gameplay mapping context in code, once per game instance.
 *  Keeping bindings in one place makes them easy to read, test and document (see docs/CONTROLS.md),
 *  and avoids hand-authored input assets that an automated pipeline cannot reliably edit.
 *
 *  Keyboard/mouse:  WASD move, mouse look, Space jump, Left Shift sprint, Left Ctrl dodge,
 *                   E interact, LMB combo attack, RMB (hold) charged attack, Esc/P pause.
 *  Gamepad:         left stick move, right stick look, A jump, L3 sprint, B dodge,
 *                   RB interact, X combo attack, Y charged attack, Menu pause.
 */
UCLASS()
class UNexusInputSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static UNexusInputSubsystem* Get(const UObject* WorldContextObject);

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> GameplayContext;

	UPROPERTY(Transient) TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SprintAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> DodgeAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> InteractAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> AttackAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> HeavyAttackAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> PauseAction;

private:

	UInputAction* MakeAction(const TCHAR* Name, bool bAxis2D, bool bTriggerWhenPaused = false);
};
