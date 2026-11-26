// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NexusPoseDriver.generated.h"

class ACharacter;
class UAnimMontage;

/**
 *  Dev tool for visual QA of combat poses (L_PoseStage). Plays a montage on a placed character and freezes it at
 *  a strike frame: the trigger time of the montage's Nth DoAttackTrace notify, plus an optional offset (negative
 *  for the wind-up). The showcase director then captures the frozen poses, so armour clipping in attacks can be
 *  checked from fixed cameras.
 *
 *  It also measures armour clearance: every pair of attached armour pieces is tested as oriented bounding boxes
 *  (separating-axis test), once in the idle pose and again at the frozen frame. Pairs whose interpenetration grows
 *  by more than ClearanceTolerance are logged as NEXUS_POSE_CLIP lines. Boxes are conservative for rounded
 *  pieces, so a reported pair is a candidate to look at, not proof of visible clipping.
 */
UCLASS()
class ANexusPoseDriver : public AActor
{
	GENERATED_BODY()

public:

	ANexusPoseDriver();

	/** Character to pose (its own anim blueprint must have a slot for the montage) */
	UPROPERTY(EditAnywhere, Category="Pose")
	TObjectPtr<ACharacter> Subject;

	UPROPERTY(EditAnywhere, Category="Pose")
	TObjectPtr<UAnimMontage> Montage;

	/** Which DoAttackTrace notify to freeze on (0 = first strike). Below 0: use FreezeTime instead. */
	UPROPERTY(EditAnywhere, Category="Pose")
	int32 StrikeIndex = 0;

	/** Seconds added to the strike time; negative values show the wind-up */
	UPROPERTY(EditAnywhere, Category="Pose")
	float TimeOffset = 0.0f;

	/** Montage position used when StrikeIndex is below 0 */
	UPROPERTY(EditAnywhere, Category="Pose")
	float FreezeTime = 0.0f;

	/** Name used in the log */
	UPROPERTY(EditAnywhere, Category="Pose")
	FString PoseLabel;

	/** Extra interpenetration (cm) a piece pair may gain over the idle pose before it is reported */
	UPROPERTY(EditAnywhere, Category="Pose")
	float ClearanceTolerance = 1.5f;

	/** Montage position of the Nth DoAttackTrace notify, or a negative value if there is none */
	static float StrikeTime(const UAnimMontage* InMontage, int32 Index);

protected:

	virtual void BeginPlay() override;

private:

	void ApplyPose();
	void CheckClearance();
	/** Interpenetration depth (cm) of every armour piece pair on the subject, keyed "meshA@boneA | meshB@boneB" */
	TMap<FString, float> MeasurePairs() const;

	TMap<FString, float> IdleDepths;
};
