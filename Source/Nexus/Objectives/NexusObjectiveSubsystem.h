// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "NexusTypes.h"
#include "NexusObjectiveSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNexusNodeProgress, int32, Activated, int32, Total);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnNexusAllNodesActivated);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNexusStageChanged, ENexusObjectiveStage, NewStage);

/**
 *  The single authoritative owner of mission objective state (ADR-008).
 *  Power nodes register on BeginPlay and report activation; reporting is idempotent per node.
 *  UI and the gateway subscribe to the delegates; nothing polls.
 *  Lives with the world, so restarting the map resets it.
 */
UCLASS()
class UNexusObjectiveSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	static UNexusObjectiveSubsystem* Get(const UObject* WorldContextObject);

	void RegisterPowerNode(AActor* Node);
	void UnregisterPowerNode(AActor* Node);

	/** Counts the node once. Returns true only the first time a registered node reports. */
	bool ReportNodeActivated(AActor* Node);

	/** Story terminal read: moves "find the terminal" to "restore power" */
	void NotifyBriefingRead();

	/** Called by the game mode when the player enters the open gateway */
	void NotifyMissionComplete();

	UFUNCTION(BlueprintPure, Category="Objectives")
	int32 GetActivatedCount() const { return ActivatedNodes.Num(); }

	UFUNCTION(BlueprintPure, Category="Objectives")
	int32 GetTotalCount() const { return RegisteredNodes.Num(); }

	UFUNCTION(BlueprintPure, Category="Objectives")
	bool AreAllNodesActive() const { return RegisteredNodes.Num() > 0 && ActivatedNodes.Num() >= RegisteredNodes.Num(); }

	UFUNCTION(BlueprintPure, Category="Objectives")
	ENexusObjectiveStage GetStage() const { return Stage; }

	UFUNCTION(BlueprintPure, Category="Objectives")
	bool IsNodeActivated(const AActor* Node) const;

	/** The node that came online last (null before the first one). Already set when OnNodeProgress fires for it */
	AActor* GetLastActivatedNode() const { return LastActivatedNode.Get(); }

	/** One powered light at a time may sound its relay: true, and Now is remembered, if the last claim was MinGap ago or more */
	bool TryClaimRelayClunk(double Now, double MinGap);

	/** Human-readable objective line for the HUD */
	FText GetObjectiveText() const;

	UPROPERTY(BlueprintAssignable, Category="Objectives")
	FOnNexusNodeProgress OnNodeProgress;

	UPROPERTY(BlueprintAssignable, Category="Objectives")
	FOnNexusAllNodesActivated OnAllNodesActivated;

	UPROPERTY(BlueprintAssignable, Category="Objectives")
	FOnNexusStageChanged OnStageChanged;

private:

	void SetStage(ENexusObjectiveStage NewStage);

	TSet<TWeakObjectPtr<AActor>> RegisteredNodes;
	TSet<TWeakObjectPtr<AActor>> ActivatedNodes;
	TWeakObjectPtr<AActor> LastActivatedNode;
	ENexusObjectiveStage Stage = ENexusObjectiveStage::FindTerminal;
	bool bAllNodesBroadcast = false;
	double LastRelayClunkTime = -1.0;   // world time; negative = none yet
};
