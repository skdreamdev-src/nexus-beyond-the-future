// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "NexusTypes.generated.h"

class UWorld;
class USoundBase;

/** States of the shared security AI state machine (drone and combat robot) */
/** Difficulty levels (ADR-032). Medium is the tuning every check and measurement was made against. */
UENUM(BlueprintType)
enum class ENexusDifficulty : uint8
{
	Easy,
	Medium,
	Hard
};

/**
 *  What a difficulty level changes (ADR-032). Applied live, through the accessors that read it, so a change in the
 *  settings takes effect at once. Two limits keep every level fair: the warning before a security unit attacks is never
 *  shorter than Medium's (EnemyAlertScale >= 1), and units never chase faster than on Medium, which is slower than the
 *  hero jogs (EnemyChaseScale <= 1). The drone's laser telegraph is the same on every level.
 */
struct FNexusDifficultyTuning
{
	float PlayerMaxHPScale = 1.0f;     // the hero's integrity (10 on Medium)
	float RegenDelayScale = 1.0f;      // seconds without damage before integrity regenerates
	float RegenRateScale = 1.0f;       // integrity regenerated per second
	float PlayerDamageScale = 1.0f;    // the hero's strikes against security units
	float EnemyCooldownScale = 1.0f;   // time between a unit's attacks
	float EnemySightScale = 1.0f;      // sight and lose-sight radius
	float EnemyAlertScale = 1.0f;      // the alert telegraph before a chase or attack (never below 1)
	float EnemyChaseScale = 1.0f;      // chase speed (never above 1)
};

namespace NexusDifficulty
{
	/** The tuning of a level */
	const FNexusDifficultyTuning& Tuning(ENexusDifficulty Level);
	/** "EASY" / "MEDIUM" / "HARD" */
	FText Name(ENexusDifficulty Level);
	/** One line for the settings panel */
	FText Description(ENexusDifficulty Level);
	/** The level in effect (the game instance's; Medium without one, e.g. in automation tests) */
	ENexusDifficulty Current(const UObject* WorldContext);
	inline const FNexusDifficultyTuning& CurrentTuning(const UObject* WorldContext) { return Tuning(Current(WorldContext)); }
	/** Parses "Easy" / "Medium" / "Hard" (any case); false if it is none of them */
	bool Parse(const FString& Text, ENexusDifficulty& Out);
	/** Level itself if it is Easy, Medium or Hard; Medium for any other value (an edited or damaged save) */
	ENexusDifficulty Sanitize(ENexusDifficulty Level);
}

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
 *  One level of the campaign (ADR-024). The list lives in Project Settings > NEXUS (DefaultGame.ini), so the menu's
 *  sector select can show every level without loading it. Titles are plain strings: the game is not localised.
 */
USTRUCT(BlueprintType)
struct FNexusCampaignLevel
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	TSoftObjectPtr<UWorld> Map;

	/** Shown on the HUD, the intro banner, the loading card and the sector select ("Research District") */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	FString Title;

	/** Intro banner subtitle when the level starts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	FString Intro;

	/** One line for the sector select and the loading card */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	FString Summary;

	/** The sector's ambience loop (ADR-030); unset = the district loop from DA_NexusGame */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	TSoftObjectPtr<USoundBase> Ambience;

	/** Its 2D volume: the loops differ in loudness (A-weighted), so each sector sets its own */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Campaign")
	float AmbienceVolume = 0.55f;
};

/** What the player controller shows when a level's gateway ending finishes */
USTRUCT(BlueprintType)
struct FNexusLevelResult
{
	GENERATED_BODY()

	/** This level's stats */
	UPROPERTY(BlueprintReadOnly, Category="Campaign")
	FNexusMissionStats Stats;

	/** Sum over the levels played in this run (used on the final screen) */
	UPROPERTY(BlueprintReadOnly, Category="Campaign")
	FNexusMissionStats RunTotals;

	/** Levels played in this run, including this one */
	UPROPERTY(BlueprintReadOnly, Category="Campaign")
	int32 LevelsPlayed = 1;

	/** 0-based index of the level just finished, and the campaign length */
	UPROPERTY(BlueprintReadOnly, Category="Campaign")
	int32 LevelIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category="Campaign")
	int32 LevelCount = 1;

	/** True when this was the last level: the campaign ending, not a sector-cleared screen */
	UPROPERTY(BlueprintReadOnly, Category="Campaign")
	bool bFinal = true;

	UPROPERTY(BlueprintReadOnly, Category="Campaign")
	FString LevelTitle;

	/** Title of the level that NEXT SECTOR opens (empty when final) */
	UPROPERTY(BlueprintReadOnly, Category="Campaign")
	FString NextTitle;

	/** True when this run beat the stored best time for the level */
	UPROPERTY(BlueprintReadOnly, Category="Campaign")
	bool bNewBestTime = false;

	/** The level's best time before this run, in seconds (0 = the level had not been completed before) */
	UPROPERTY(BlueprintReadOnly, Category="Campaign")
	float PreviousBestTime = 0.0f;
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
