// NEXUS: Beyond the Future

#include "NexusObjectiveSubsystem.h"
#include "Nexus.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

#define LOCTEXT_NAMESPACE "NexusObjectives"

UNexusObjectiveSubsystem* UNexusObjectiveSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UNexusObjectiveSubsystem>() : nullptr;
}

void UNexusObjectiveSubsystem::RegisterPowerNode(AActor* Node)
{
	if (!Node)
	{
		return;
	}
	RegisteredNodes.Add(Node);
	UE_LOG(LogNexus, Log, TEXT("Objective: registered power node %s (%d total)"), *Node->GetName(), RegisteredNodes.Num());
	OnNodeProgress.Broadcast(GetActivatedCount(), GetTotalCount());
}

void UNexusObjectiveSubsystem::UnregisterPowerNode(AActor* Node)
{
	RegisteredNodes.Remove(Node);
	ActivatedNodes.Remove(Node);
}

bool UNexusObjectiveSubsystem::IsNodeActivated(const AActor* Node) const
{
	return ActivatedNodes.Contains(TWeakObjectPtr<AActor>(const_cast<AActor*>(Node)));
}

bool UNexusObjectiveSubsystem::ReportNodeActivated(AActor* Node)
{
	if (!Node || !RegisteredNodes.Contains(Node))
	{
		UE_LOG(LogNexus, Warning, TEXT("Objective: ignored activation from unregistered actor %s"), *GetNameSafe(Node));
		return false;
	}
	if (ActivatedNodes.Contains(Node))
	{
		UE_LOG(LogNexus, Verbose, TEXT("Objective: duplicate activation from %s ignored"), *Node->GetName());
		return false;
	}

	ActivatedNodes.Add(Node);
	LastActivatedNode = Node;
	UE_LOG(LogNexus, Log, TEXT("Objective: power node %s activated (%d/%d)"), *Node->GetName(), GetActivatedCount(), GetTotalCount());

	if (Stage == ENexusObjectiveStage::FindTerminal)
	{
		SetStage(ENexusObjectiveStage::RestorePower);
	}

	OnNodeProgress.Broadcast(GetActivatedCount(), GetTotalCount());

	if (AreAllNodesActive() && !bAllNodesBroadcast)
	{
		bAllNodesBroadcast = true;
		SetStage(ENexusObjectiveStage::ReachGateway);
		UE_LOG(LogNexus, Log, TEXT("Objective: all power nodes active"));
		OnAllNodesActivated.Broadcast();
	}
	return true;
}

bool UNexusObjectiveSubsystem::TryClaimRelayClunk(double Now, double MinGap)
{
	if (LastRelayClunkTime >= 0.0 && Now - LastRelayClunkTime < MinGap)
	{
		return false;
	}
	LastRelayClunkTime = Now;
	return true;
}

void UNexusObjectiveSubsystem::NotifyBriefingRead()
{
	if (Stage == ENexusObjectiveStage::FindTerminal)
	{
		SetStage(ENexusObjectiveStage::RestorePower);
	}
}

void UNexusObjectiveSubsystem::NotifyMissionComplete()
{
	SetStage(ENexusObjectiveStage::Complete);
}

void UNexusObjectiveSubsystem::SetStage(ENexusObjectiveStage NewStage)
{
	if (NewStage == Stage || static_cast<uint8>(NewStage) < static_cast<uint8>(Stage))
	{
		return; // stages only move forward
	}
	Stage = NewStage;
	UE_LOG(LogNexus, Log, TEXT("Objective: stage -> %s"), *UEnum::GetValueAsString(Stage));
	OnStageChanged.Broadcast(Stage);
}

FText UNexusObjectiveSubsystem::GetObjectiveText() const
{
	switch (Stage)
	{
	case ENexusObjectiveStage::FindTerminal:
		return LOCTEXT("FindTerminal", "Access the district control terminal");
	case ENexusObjectiveStage::RestorePower:
		return FText::Format(LOCTEXT("RestorePower", "Activate all Power Stations ({0} / {1})"), GetActivatedCount(), GetTotalCount());
	case ENexusObjectiveStage::ReachGateway:
		return LOCTEXT("ReachGateway", "The gateway is open. Reach the gateway");
	case ENexusObjectiveStage::Complete:
	default:
		return LOCTEXT("Complete", "Mission complete");
	}
}

#undef LOCTEXT_NAMESPACE
