// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "NexusTypes.generated.h"

/** States of the shared security AI state machine (drone and combat robot) */
UENUM(BlueprintType)
enum class ENexusAIState : uint8
{
	Idle,
	Patrol,
	Alert,
	Pursue,
	Attack,
	Search,
	Return,
	Dead
};

/** Aggregate threat shown on the HUD */
UENUM(BlueprintType)
enum class ENexusThreatLevel : uint8
{
	None,
	Searching,
	Detected
};

/** Mission objective stages, in order */
UENUM(BlueprintType)
enum class ENexusObjectiveStage : uint8
{
	FindTerminal,
	RestorePower,
	ReachGateway,
	Complete
};

/** Power node lifecycle */
UENUM(BlueprintType)
enum class ENexusPowerNodeState : uint8
{
	Inactive,
	Activating,
	Active
};

/** Gateway lifecycle */
UENUM(BlueprintType)
enum class ENexusGatewayState : uint8
{
	Locked,
	Unlocking,
	Open,
	Ending
};

/** Results shown on the end screen */
USTRUCT(BlueprintType)
struct FNexusMissionStats
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Stats")
	float ElapsedSeconds = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category="Stats")
	int32 NodesActivated = 0;

	UPROPERTY(BlueprintReadOnly, Category="Stats")
	int32 NodesTotal = 0;

	UPROPERTY(BlueprintReadOnly, Category="Stats")
	int32 EnemiesDisabled = 0;

	UPROPERTY(BlueprintReadOnly, Category="Stats")
	int32 LogsFound = 0;

	UPROPERTY(BlueprintReadOnly, Category="Stats")
	int32 LogsTotal = 0;

	UPROPERTY(BlueprintReadOnly, Category="Stats")
	int32 Respawns = 0;
};

/**
 *  A static mesh attached to a skeletal mesh bone (armor plates, gauntlets, robot shells).
 *  Placement is computed at attach time in a skeleton-independent frame, so pieces do not depend
 *  on per-bone axis conventions:
 *   - AlignToBone set:   origin = midpoint between Socket and AlignToBone, +X along the bone, +Z toward the actor's front.
 *   - AlignToBone unset: origin = the Socket position, axes = the actor's (X forward, Z up).
 *  Offset is applied in that frame. LengthScale > 0 scales X to (bone length * LengthScale) for 100 cm unit meshes.
 */
USTRUCT(BlueprintType)
struct FNexusAttachedPiece
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Piece")
	TObjectPtr<class UStaticMesh> Mesh = nullptr;

	/** Bone the piece follows */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Piece")
	FName Socket = NAME_None;

	/** Optional child bone defining the limb direction */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Piece")
	FName AlignToBone = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Piece")
	float LengthScale = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Piece")
	FTransform Offset = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Piece")
	TObjectPtr<class UMaterialInterface> Material = nullptr;
};
