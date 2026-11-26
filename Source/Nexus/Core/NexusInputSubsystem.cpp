// NEXUS: Beyond the Future

#include "NexusInputSubsystem.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameInstance.h"

namespace
{
	template <typename T>
	T* AddModifier(UInputMappingContext* Owner, FEnhancedActionKeyMapping& Mapping)
	{
		T* Modifier = NewObject<T>(Owner);
		Mapping.Modifiers.Add(Modifier);
		return Modifier;
	}
}

UInputAction* UNexusInputSubsystem::MakeAction(const TCHAR* Name, bool bAxis2D, bool bTriggerWhenPaused)
{
	UInputAction* Action = NewObject<UInputAction>(this, Name);
	Action->ValueType = bAxis2D ? EInputActionValueType::Axis2D : EInputActionValueType::Boolean;
	Action->bTriggerWhenPaused = bTriggerWhenPaused;
	return Action;
}

void UNexusInputSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	MoveAction        = MakeAction(TEXT("IA_Nexus_Move"), true);
	LookAction        = MakeAction(TEXT("IA_Nexus_Look"), true);
	JumpAction        = MakeAction(TEXT("IA_Nexus_Jump"), false);
	SprintAction      = MakeAction(TEXT("IA_Nexus_Sprint"), false);
	DodgeAction       = MakeAction(TEXT("IA_Nexus_Dodge"), false);
	InteractAction    = MakeAction(TEXT("IA_Nexus_Interact"), false);
	AttackAction      = MakeAction(TEXT("IA_Nexus_Attack"), false);
	HeavyAttackAction = MakeAction(TEXT("IA_Nexus_HeavyAttack"), false);
	PauseAction       = MakeAction(TEXT("IA_Nexus_Pause"), false, /*bTriggerWhenPaused*/ true);

	UInputMappingContext* Ctx = NewObject<UInputMappingContext>(this, TEXT("IMC_Nexus_Gameplay"));
	GameplayContext = Ctx;

	// --- Move: WASD (Y forward), left stick
	{
		FEnhancedActionKeyMapping& W = Ctx->MapKey(MoveAction, EKeys::W);
		AddModifier<UInputModifierSwizzleAxis>(Ctx, W)->Order = EInputAxisSwizzle::YXZ;

		FEnhancedActionKeyMapping& S = Ctx->MapKey(MoveAction, EKeys::S);
		AddModifier<UInputModifierSwizzleAxis>(Ctx, S)->Order = EInputAxisSwizzle::YXZ;
		AddModifier<UInputModifierNegate>(Ctx, S);

		FEnhancedActionKeyMapping& A = Ctx->MapKey(MoveAction, EKeys::A);
		AddModifier<UInputModifierNegate>(Ctx, A);

		Ctx->MapKey(MoveAction, EKeys::D);

		FEnhancedActionKeyMapping& Stick = Ctx->MapKey(MoveAction, EKeys::Gamepad_Left2D);
		AddModifier<UInputModifierDeadZone>(Ctx, Stick);
	}

	// --- Look: mouse delta (invert pitch so mouse-up looks up), right stick scaled by delta time
	{
		FEnhancedActionKeyMapping& Mouse = Ctx->MapKey(LookAction, EKeys::Mouse2D);
		UInputModifierNegate* Neg = AddModifier<UInputModifierNegate>(Ctx, Mouse);
		Neg->bX = false; Neg->bY = true; Neg->bZ = false;

		FEnhancedActionKeyMapping& Stick = Ctx->MapKey(LookAction, EKeys::Gamepad_Right2D);
		AddModifier<UInputModifierDeadZone>(Ctx, Stick);
		UInputModifierNegate* StickNeg = AddModifier<UInputModifierNegate>(Ctx, Stick);
		StickNeg->bX = false; StickNeg->bY = true; StickNeg->bZ = false;
		AddModifier<UInputModifierScaleByDeltaTime>(Ctx, Stick);
		AddModifier<UInputModifierScalar>(Ctx, Stick)->Scalar = FVector(160.0, 110.0, 1.0);
	}

	Ctx->MapKey(JumpAction, EKeys::SpaceBar);
	Ctx->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Bottom);

	Ctx->MapKey(SprintAction, EKeys::LeftShift);
	Ctx->MapKey(SprintAction, EKeys::Gamepad_LeftThumbstick);

	Ctx->MapKey(DodgeAction, EKeys::LeftControl);
	Ctx->MapKey(DodgeAction, EKeys::Gamepad_FaceButton_Right);

	Ctx->MapKey(InteractAction, EKeys::E);
	Ctx->MapKey(InteractAction, EKeys::Gamepad_RightShoulder);

	Ctx->MapKey(AttackAction, EKeys::LeftMouseButton);
	Ctx->MapKey(AttackAction, EKeys::Gamepad_FaceButton_Left);

	Ctx->MapKey(HeavyAttackAction, EKeys::RightMouseButton);
	Ctx->MapKey(HeavyAttackAction, EKeys::Gamepad_FaceButton_Top);

	Ctx->MapKey(PauseAction, EKeys::Escape);
	Ctx->MapKey(PauseAction, EKeys::P);
	Ctx->MapKey(PauseAction, EKeys::Gamepad_Special_Right);
}

UNexusInputSubsystem* UNexusInputSubsystem::Get(const UObject* WorldContextObject)
{
	if (const UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContextObject))
	{
		return GI->GetSubsystem<UNexusInputSubsystem>();
	}
	return nullptr;
}
