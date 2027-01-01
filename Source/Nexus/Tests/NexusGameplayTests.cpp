// NEXUS: Beyond the Future
// Automated tests. Run headless:
//   UnrealEditor-Cmd.exe Nexus.uproject -ExecCmds="Automation RunTests Nexus;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "NexusObjectiveSubsystem.h"
#include "NexusPowerNode.h"
#include "NexusGateway.h"
#include "NexusAIStateLogic.h"
#include "NexusCharacter.h"
#include "NexusHealthPickup.h"
#include "NexusHubReactor.h"
#include "NexusPoweredLight.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NexusDeveloperSettings.h"
#include "NexusGameInstance.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include <limits>

namespace NexusTest
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	/** Minimal game world with play begun, destroyed on scope exit */
	struct FScopedGameWorld
	{
		UWorld* World = nullptr;

		FScopedGameWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("NexusTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			// No game mode in a bare test world: dispatch BeginPlay directly so spawned actors initialize
			World->GetWorldSettings()->NotifyBeginPlay();
		}

		~FScopedGameWorld()
		{
			if (World)
			{
				GEngine->DestroyWorldContext(World);
				World->DestroyWorld(false);
			}
		}

		template <typename T>
		T* Spawn(const FVector& Location = FVector::ZeroVector)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			return World->SpawnActor<T>(T::StaticClass(), FTransform(Location), Params);
		}
	};
}

// ---------------------------------------------------------------------------
// Pickups
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusHealthPackTest, "Nexus.Pickups.HealthPackHealsOnce", NexusTest::Flags)
bool FNexusHealthPackTest::RunTest(const FString& Parameters)
{
	NexusTest::FScopedGameWorld W;
	// ANexusCharacter is abstract: spawn the configured hero Blueprint (BP_NexusHero)
	UClass* HeroClass = GetDefault<UNexusDeveloperSettings>()->HeroClass.LoadSynchronous();
	if (!TestNotNull(TEXT("Hero class configured"), HeroClass))
	{
		return false;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ANexusCharacter* Hero = W.World->SpawnActor<ANexusCharacter>(HeroClass, FTransform(FVector(0, 0, 200)), Params);
	ANexusHealthPickup* First = W.Spawn<ANexusHealthPickup>(FVector(5000, 0, 0));
	ANexusHealthPickup* Second = W.Spawn<ANexusHealthPickup>(FVector(-5000, 0, 0));
	if (!TestNotNull(TEXT("Hero spawned"), Hero) || !TestNotNull(TEXT("Pickups spawned"), First) || !Second)
	{
		return false;
	}
	const float Max = Hero->GetMaxHP();
	TestEqual(TEXT("Hero starts at full health"), Hero->GetCurrentHP(), Max);

	TestFalse(TEXT("Full health: pack is left in place"), First->TryConsume(Hero));
	TestFalse(TEXT("Not consumed at full health"), First->IsConsumed());

	Hero->ApplyDamage(5.0f, nullptr, Hero->GetActorLocation(), FVector::ZeroVector);
	TestEqual(TEXT("Damaged to max - 5"), Hero->GetCurrentHP(), Max - 5.0f);

	TestTrue(TEXT("Injured: pack is used"), First->TryConsume(Hero));
	TestEqual(TEXT("Healed by HealAmount"), Hero->GetCurrentHP(), Max - 5.0f + First->HealAmount);
	TestTrue(TEXT("Pack consumed"), First->IsConsumed());

	// Still injured (max - 1): a consumed pack must not heal again
	// (a single hit is used because the hero has 0.6 s of post-hit invulnerability)
	const float Injured = Hero->GetCurrentHP();
	TestTrue(TEXT("Hero still injured"), Injured < Max);
	TestFalse(TEXT("A consumed pack never heals again"), First->TryConsume(Hero));
	TestEqual(TEXT("Health unchanged by a consumed pack"), Hero->GetCurrentHP(), Injured);

	TestTrue(TEXT("Second pack used while injured"), Second->TryConsume(Hero));
	TestEqual(TEXT("Healing caps at max"), Hero->GetCurrentHP(), Max);
	TestFalse(TEXT("Second pack is consumed too"), Second->TryConsume(Hero));
	return true;
}

// A health pack's glow beats when the hero is badly hurt, stronger the lower the health, and rests otherwise
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusHealthPackBeaconTest, "Nexus.Pickups.HealthPackCallsWhenHurt", NexusTest::Flags)
bool FNexusHealthPackBeaconTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Full health: no call"), ANexusHealthPickup::ComputeBeaconUrgency(1.0f, 0.5f), 0.0f);
	TestEqual(TEXT("Just above the threshold: no call"), ANexusHealthPickup::ComputeBeaconUrgency(0.51f, 0.5f), 0.0f);
	TestEqual(TEXT("At the threshold: a quarter"), ANexusHealthPickup::ComputeBeaconUrgency(0.5f, 0.5f), 0.25f);
	TestTrue(TEXT("Lower health calls louder"), ANexusHealthPickup::ComputeBeaconUrgency(0.1f, 0.5f) > ANexusHealthPickup::ComputeBeaconUrgency(0.4f, 0.5f));
	TestEqual(TEXT("Dead: no call"), ANexusHealthPickup::ComputeBeaconUrgency(0.0f, 0.5f), 0.0f);
	TestEqual(TEXT("Threshold 0 switches it off"), ANexusHealthPickup::ComputeBeaconUrgency(0.1f, 0.0f), 0.0f);

	NexusTest::FScopedGameWorld W;
	ANexusHealthPickup* Pack = W.Spawn<ANexusHealthPickup>();
	UPointLightComponent* Glow = Pack ? Pack->FindComponentByClass<UPointLightComponent>() : nullptr;
	if (!TestNotNull(TEXT("Pack has a glow"), Glow))
	{
		return false;
	}
	const float Resting = Glow->Intensity;
	const auto Run = [Pack, Glow](float HealthFraction, float Seconds, float& OutMin, float& OutMax)
	{
		OutMin = TNumericLimits<float>::Max();
		OutMax = 0.0f;
		for (float T = 0.0f; T < Seconds; T += 0.02f)
		{
			Pack->UpdateBeacon(HealthFraction, 0.02f);
			OutMin = FMath::Min(OutMin, Glow->Intensity);
			OutMax = FMath::Max(OutMax, Glow->Intensity);
		}
	};
	float Min = 0.0f, Max = 0.0f;
	Run(1.0f, 2.0f, Min, Max);
	TestEqual(TEXT("Full health: glow rests"), Max, Resting);

	Run(0.4f, 4.0f, Min, Max);
	const float HurtPeak = Max;
	TestTrue(TEXT("Hurt: glow beats above resting"), HurtPeak > Resting * 1.3f);
	Run(0.1f, 4.0f, Min, Max);
	TestTrue(TEXT("Nearly dead: glow beats brighter"), Max > HurtPeak * 1.2f);
	TestTrue(TEXT("Never brighter than the peak scale"), Max <= Resting * Pack->BeaconPeakScale + 0.01f);
	TestTrue(TEXT("Never dimmer than resting"), Min >= Resting - 0.01f);

	Run(1.0f, 4.0f, Min, Max);
	TestEqual(TEXT("Healed: glow settles back to resting"), Glow->Intensity, Resting);
	return true;
}

// The hero's suit lights surge when a health pack heals, ease back to normal, and a new hit takes over from the surge
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusSuitHealSurgeTest, "Nexus.Player.SuitSurgesWhenHealed", NexusTest::Flags)
bool FNexusSuitHealSurgeTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Starts at the peak"), ANexusCharacter::ComputeSuitSurge(0.7f, 0.7f, 1.8f), 1.8f);
	TestEqual(TEXT("Half way: a quarter of the surge is left"), ANexusCharacter::ComputeSuitSurge(0.35f, 0.7f, 1.8f), 1.2f);
	TestEqual(TEXT("Over: normal"), ANexusCharacter::ComputeSuitSurge(0.0f, 0.7f, 1.8f), 1.0f);
	TestEqual(TEXT("Duration 0 switches it off"), ANexusCharacter::ComputeSuitSurge(0.5f, 0.0f, 1.8f), 1.0f);

	NexusTest::FScopedGameWorld W;
	UClass* HeroClass = GetDefault<UNexusDeveloperSettings>()->HeroClass.LoadSynchronous();
	if (!TestNotNull(TEXT("Hero class configured"), HeroClass))
	{
		return false;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ANexusCharacter* Hero = W.World->SpawnActor<ANexusCharacter>(HeroClass, FTransform(FVector(0, 0, 200)), Params);
	ANexusHealthPickup* First = W.Spawn<ANexusHealthPickup>(FVector(5000, 0, 0));
	ANexusHealthPickup* Second = W.Spawn<ANexusHealthPickup>(FVector(-5000, 0, 0));
	if (!TestNotNull(TEXT("Hero spawned"), Hero) || !TestNotNull(TEXT("Pickups spawned"), First) || !Second)
	{
		return false;
	}
	TestTrue(TEXT("Hero has suit lights"), Hero->GetNumSuitLights() > 0);

	const auto Run = [Hero](float Seconds, float& OutMin, float& OutMax)
	{
		OutMin = TNumericLimits<float>::Max();
		OutMax = 0.0f;
		for (float T = 0.0f; T < Seconds; T += 0.02f)
		{
			static_cast<AActor*>(Hero)->Tick(0.02f);
			OutMin = FMath::Min(OutMin, Hero->GetSuitLightScale());
			OutMax = FMath::Max(OutMax, Hero->GetSuitLightScale());
		}
	};
	float Min = 0.0f, Max = 0.0f;
	Hero->ApplyHealing(4.0f, nullptr);
	Run(1.0f, Min, Max);
	TestEqual(TEXT("Nothing to heal: no surge"), Max, 1.0f);

	// One hit only: the test world's clock stands still, so the post-hit invulnerability never ends
	Hero->ApplyDamage(Hero->GetMaxHP() * 0.9f, nullptr, Hero->GetActorLocation(), FVector::ZeroVector);
	Run(0.1f, Min, Max);
	TestTrue(TEXT("Hit: the lights stutter"), Min < 0.5f);

	TestTrue(TEXT("Pack used"), First->TryConsume(Hero));
	Run(0.1f, Min, Max);
	TestTrue(TEXT("Healed: the surge replaces the stutter"), Min > 1.0f);
	TestTrue(TEXT("Healed: close to the 1.8x peak, never above"), Max > 1.7f && Max <= 1.8f + KINDA_SMALL_NUMBER);
	Run(1.0f, Min, Max);
	TestEqual(TEXT("The surge settles back to normal"), Hero->GetSuitLightScale(), 1.0f);
	TestTrue(TEXT("It never dips below normal"), Min >= 1.0f);

	TestTrue(TEXT("Second pack used"), Second->TryConsume(Hero));
	Run(0.1f, Min, Max);
	TestTrue(TEXT("A second heal surges again"), Max > 1.7f);
	return true;
}

// ---------------------------------------------------------------------------
// Objectives
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusNodeCountsOnceTest, "Nexus.Objectives.NodeActivationCountsOnce", NexusTest::Flags)
bool FNexusNodeCountsOnceTest::RunTest(const FString& Parameters)
{
	NexusTest::FScopedGameWorld W;
	UNexusObjectiveSubsystem* Objectives = W.World->GetSubsystem<UNexusObjectiveSubsystem>();
	if (!TestNotNull(TEXT("Objective subsystem exists"), Objectives))
	{
		return false;
	}

	ANexusPowerNode* A = W.Spawn<ANexusPowerNode>(FVector(0, 0, 0));
	ANexusPowerNode* B = W.Spawn<ANexusPowerNode>(FVector(1000, 0, 0));
	ANexusPowerNode* C = W.Spawn<ANexusPowerNode>(FVector(2000, 0, 0));
	TestEqual(TEXT("Three nodes registered"), Objectives->GetTotalCount(), 3);
	TestEqual(TEXT("Starts at 0/3"), Objectives->GetActivatedCount(), 0);
	TestTrue(TEXT("Inactive node can be used"), A->CanInteract(nullptr));

	A->ActivateImmediately(nullptr);
	TestEqual(TEXT("1/3 after first node"), Objectives->GetActivatedCount(), 1);
	TestFalse(TEXT("Active node can no longer be used"), A->CanInteract(nullptr));

	// Repeated input / re-entry must not double count
	A->Interact(nullptr);
	A->ActivateImmediately(nullptr);
	TestFalse(TEXT("Duplicate report rejected"), Objectives->ReportNodeActivated(A));
	TestEqual(TEXT("Still 1/3 after repeats"), Objectives->GetActivatedCount(), 1);
	TestFalse(TEXT("Not complete at 1/3"), Objectives->AreAllNodesActive());

	B->ActivateImmediately(nullptr);
	C->ActivateImmediately(nullptr);
	TestEqual(TEXT("3/3"), Objectives->GetActivatedCount(), 3);
	TestTrue(TEXT("All nodes active"), Objectives->AreAllNodesActive());
	TestEqual(TEXT("Stage advanced to ReachGateway"), Objectives->GetStage(), ENexusObjectiveStage::ReachGateway);

	// Unregistered actors cannot fake progress
	AActor* Stranger = W.Spawn<AActor>();
	TestFalse(TEXT("Unregistered actor ignored"), Objectives->ReportNodeActivated(Stranger));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusStageOrderTest, "Nexus.Objectives.StagesOnlyMoveForward", NexusTest::Flags)
bool FNexusStageOrderTest::RunTest(const FString& Parameters)
{
	NexusTest::FScopedGameWorld W;
	UNexusObjectiveSubsystem* Objectives = W.World->GetSubsystem<UNexusObjectiveSubsystem>();
	TestEqual(TEXT("Initial stage"), Objectives->GetStage(), ENexusObjectiveStage::FindTerminal);
	Objectives->NotifyBriefingRead();
	TestEqual(TEXT("Briefing -> RestorePower"), Objectives->GetStage(), ENexusObjectiveStage::RestorePower);
	Objectives->NotifyBriefingRead();
	TestEqual(TEXT("Re-reading keeps stage"), Objectives->GetStage(), ENexusObjectiveStage::RestorePower);
	Objectives->NotifyMissionComplete();
	TestEqual(TEXT("Complete"), Objectives->GetStage(), ENexusObjectiveStage::Complete);
	Objectives->NotifyBriefingRead();
	TestEqual(TEXT("Cannot move backwards"), Objectives->GetStage(), ENexusObjectiveStage::Complete);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusPowerNodeActivationSkippedNodeOrderTest, "Nexus.Objectives.AnyOrderActivation", NexusTest::Flags)
bool FNexusPowerNodeActivationSkippedNodeOrderTest::RunTest(const FString& Parameters)
{
	NexusTest::FScopedGameWorld W;
	UNexusObjectiveSubsystem* Objectives = W.World->GetSubsystem<UNexusObjectiveSubsystem>();
	ANexusPowerNode* A = W.Spawn<ANexusPowerNode>(FVector(0, 0, 0));
	ANexusPowerNode* B = W.Spawn<ANexusPowerNode>(FVector(500, 0, 0));
	ANexusPowerNode* C = W.Spawn<ANexusPowerNode>(FVector(900, 0, 0));
	C->ActivateImmediately(nullptr);
	A->ActivateImmediately(nullptr);
	TestEqual(TEXT("Activating out of order counts"), Objectives->GetActivatedCount(), 2);
	TestEqual(TEXT("Activating a node skips the terminal stage"), Objectives->GetStage(), ENexusObjectiveStage::RestorePower);
	B->ActivateImmediately(nullptr);
	TestTrue(TEXT("Complete in any order"), Objectives->AreAllNodesActive());
	return true;
}

// ---------------------------------------------------------------------------
// Powered lights
// ---------------------------------------------------------------------------

// Daily 2026-12-18: the power spreads out from the restored station, so near lights come on before far ones
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusPowerWaveTest, "Nexus.World.PowerWaveReachesNearLightsFirst", NexusTest::Flags)
bool FNexusPowerWaveTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("at the station: no delay"), ANexusPoweredLight::ComputeWaveDelay(0.0f, 4000.0f, 2.0f), 0.0f);
	TestEqual(TEXT("20 m at 40 m/s"), ANexusPoweredLight::ComputeWaveDelay(2000.0f, 4000.0f, 2.0f), 0.5f);
	TestEqual(TEXT("far lights are capped"), ANexusPoweredLight::ComputeWaveDelay(50000.0f, 4000.0f, 2.0f), 2.0f);
	TestEqual(TEXT("speed 0: no wave"), ANexusPoweredLight::ComputeWaveDelay(2000.0f, 0.0f, 2.0f), 0.0f);

	// The district's third station lights lamps 79-109 m away: with the defaults they must still ripple, not hit the cap together
	const ANexusPoweredLight* Defaults = GetDefault<ANexusPoweredLight>();
	const float Nearest = ANexusPoweredLight::ComputeWaveDelay(7900.0f, Defaults->PowerWaveSpeed, Defaults->MaxPowerWaveDelay);
	const float Furthest = ANexusPoweredLight::ComputeWaveDelay(10900.0f, Defaults->PowerWaveSpeed, Defaults->MaxPowerWaveDelay);
	TestTrue(TEXT("defaults: 109 m is within the wave's reach"), Furthest < Defaults->MaxPowerWaveDelay);
	TestTrue(TEXT("defaults: 79 m and 109 m start visibly apart"), Furthest - Nearest > 0.4f);

	NexusTest::FScopedGameWorld W;
	ANexusPowerNode* Node = W.Spawn<ANexusPowerNode>(FVector::ZeroVector);
	ANexusPowerNode* Second = W.Spawn<ANexusPowerNode>(FVector(0, 9000, 0));
	ANexusPoweredLight* Near = W.Spawn<ANexusPoweredLight>(FVector(1500, 0, 0));    // 0.25 s
	ANexusPoweredLight* Far = W.Spawn<ANexusPoweredLight>(FVector(10900, 0, 0));    // 1.82 s
	if (!TestNotNull(TEXT("Nodes spawned"), Node) || !Second || !TestNotNull(TEXT("Lights spawned"), Near) || !Far)
	{
		return false;
	}
	const UPointLightComponent* NearLight = Near->FindComponentByClass<UPointLightComponent>();
	const UPointLightComponent* FarLight = Far->FindComponentByClass<UPointLightComponent>();
	auto Advance = [Near, Far](float Seconds)
	{
		for (AActor* Light : { static_cast<AActor*>(Near), static_cast<AActor*>(Far) })
		{
			if (Light->IsActorTickEnabled())
			{
				Light->Tick(Seconds);
			}
		}
	};

	TestFalse(TEXT("dark before any station is restored"), NearLight->IsVisible() || FarLight->IsVisible());
	Node->ActivateImmediately(nullptr);
	Advance(0.2f);
	TestFalse(TEXT("0.2 s: the wave has reached neither light"), NearLight->IsVisible() || FarLight->IsVisible());
	Advance(1.3f);
	TestEqual(TEXT("1.5 s: the near light is at full power"), NearLight->Intensity, Near->PoweredIntensity);
	TestFalse(TEXT("1.5 s: the far light is still dark"), FarLight->IsVisible());
	Advance(1.6f);
	TestEqual(TEXT("3.1 s: the far light is at full power"), FarLight->Intensity, Far->PoweredIntensity);
	TestTrue(TEXT("both lights are on"), NearLight->IsVisible() && FarLight->IsVisible());

	Second->ActivateImmediately(nullptr);
	TestFalse(TEXT("the next station does not restart lights that are on"), Near->IsActorTickEnabled() || Far->IsActorTickEnabled());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusRelayClunkTest, "Nexus.World.RelayClunksAreSpacedOut", NexusTest::Flags)
bool FNexusRelayClunkTest::RunTest(const FString& Parameters)
{
	NexusTest::FScopedGameWorld W;
	UNexusObjectiveSubsystem* Objectives = W.World->GetSubsystem<UNexusObjectiveSubsystem>();
	if (!TestNotNull(TEXT("Objective subsystem"), Objectives))
	{
		return false;
	}
	TestTrue(TEXT("the first clunk plays, even at time 0"), Objectives->TryClaimRelayClunk(0.0, 0.08));
	TestFalse(TEXT("a second light in the same frame stays silent"), Objectives->TryClaimRelayClunk(0.0, 0.08));
	TestFalse(TEXT("0.05 s later: still too soon"), Objectives->TryClaimRelayClunk(0.05, 0.08));
	TestTrue(TEXT("0.1 s later: plays (a refused light does not extend the gap)"), Objectives->TryClaimRelayClunk(0.1, 0.08));
	TestFalse(TEXT("the gap restarts from the last clunk"), Objectives->TryClaimRelayClunk(0.15, 0.08));
	return true;
}

// ---------------------------------------------------------------------------
// Hub reactor
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusHubReactorTest, "Nexus.World.HubReactorFollowsPower", NexusTest::Flags)
bool FNexusHubReactorTest::RunTest(const FString& Parameters)
{
	// Pure mapping: dim until every station is active, full only at 3/3
	const float Dormant = 0.1f;
	TestEqual(TEXT("No stations registered stays dormant"), ANexusHubReactor::LevelForProgress(0, 0, Dormant), Dormant);
	TestEqual(TEXT("0/3 is dormant"), ANexusHubReactor::LevelForProgress(0, 3, Dormant), Dormant);
	TestTrue(TEXT("1/3 is brighter than dormant"), ANexusHubReactor::LevelForProgress(1, 3, Dormant) > Dormant);
	TestTrue(TEXT("2/3 is brighter than 1/3"), ANexusHubReactor::LevelForProgress(2, 3, Dormant) > ANexusHubReactor::LevelForProgress(1, 3, Dormant));
	TestTrue(TEXT("2/3 stays at half power or less"), ANexusHubReactor::LevelForProgress(2, 3, Dormant) <= 0.5f + KINDA_SMALL_NUMBER);
	TestEqual(TEXT("3/3 is full power"), ANexusHubReactor::LevelForProgress(3, 3, Dormant), 1.0f);
	TestEqual(TEXT("Single-station map: 1/1 is full power"), ANexusHubReactor::LevelForProgress(1, 1, Dormant), 1.0f);

	// Wired to the objective subsystem through its progress delegate
	NexusTest::FScopedGameWorld W;
	ANexusPowerNode* A = W.Spawn<ANexusPowerNode>(FVector(0, 0, 0));
	ANexusPowerNode* B = W.Spawn<ANexusPowerNode>(FVector(500, 0, 0));
	ANexusPowerNode* C = W.Spawn<ANexusPowerNode>(FVector(1000, 0, 0));
	ANexusHubReactor* Reactor = W.Spawn<ANexusHubReactor>(FVector(3000, 0, 0));
	if (!TestNotNull(TEXT("Reactor spawned"), Reactor))
	{
		return false;
	}
	TestEqual(TEXT("Dormant before any station"), Reactor->GetTargetLevel(), Reactor->DormantLevel);
	A->ActivateImmediately(nullptr);
	const float AfterOne = Reactor->GetTargetLevel();
	TestTrue(TEXT("Steps up after the first station"), AfterOne > Reactor->DormantLevel);
	B->ActivateImmediately(nullptr);
	const float AfterTwo = Reactor->GetTargetLevel();
	TestTrue(TEXT("Steps up again after the second station"), AfterTwo > AfterOne);
	TestTrue(TEXT("Still dim at 2/3"), AfterTwo < 1.0f);
	C->ActivateImmediately(nullptr);
	TestEqual(TEXT("Full power at 3/3"), Reactor->GetTargetLevel(), 1.0f);
	return true;
}

// ---------------------------------------------------------------------------
// Gateway
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusGatewayLockTest, "Nexus.Gateway.LockedUntilAllNodesActive", NexusTest::Flags)
bool FNexusGatewayLockTest::RunTest(const FString& Parameters)
{
	NexusTest::FScopedGameWorld W;
	ANexusPowerNode* A = W.Spawn<ANexusPowerNode>(FVector(0, 0, 0));
	ANexusPowerNode* B = W.Spawn<ANexusPowerNode>(FVector(500, 0, 0));
	ANexusPowerNode* C = W.Spawn<ANexusPowerNode>(FVector(1000, 0, 0));
	ANexusGateway* Gate = W.Spawn<ANexusGateway>(FVector(5000, 0, 0));

	TestTrue(TEXT("Locked at 0/3"), Gate->IsLocked());
	A->ActivateImmediately(nullptr);
	B->ActivateImmediately(nullptr);
	TestTrue(TEXT("Locked at 2/3"), Gate->IsLocked());
	C->ActivateImmediately(nullptr);
	TestFalse(TEXT("Unlocking after 3/3"), Gate->IsLocked());
	TestEqual(TEXT("Gateway is in the unlock sequence"), Gate->GetState(), ENexusGatewayState::Unlocking);

	Gate->Unlock(); // second request must be ignored
	TestEqual(TEXT("Unlock is idempotent"), Gate->GetState(), ENexusGatewayState::Unlocking);
	return true;
}

// ---------------------------------------------------------------------------
// AI decision logic (pure function)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusAIStateLogicTest, "Nexus.AI.StateTransitions", NexusTest::Flags)
bool FNexusAIStateLogicTest::RunTest(const FString& Parameters)
{
	FNexusAITuning T;
	T.AlertDuration = 0.9f;
	T.ReacquireAlertDuration = 0.35f;
	T.LoseTargetGrace = 1.5f;
	T.SearchDuration = 6.0f;
	T.AttackRange = 200.0f;
	T.LeashRadius = 3000.0f;

	auto Base = []()
	{
		FNexusAIDecisionInput In;
		In.bHasPatrolRoute = true;
		return In;
	};

	// Patrol -> Alert on sight
	{
		FNexusAIDecisionInput In = Base();
		In.Current = ENexusAIState::Patrol;
		TestEqual(TEXT("Patrol stays without target"), NexusDecideNextAIState(In, T), ENexusAIState::Patrol);
		In.bHasTarget = In.bTargetVisible = true;
		TestEqual(TEXT("Patrol -> Alert when player seen"), NexusDecideNextAIState(In, T), ENexusAIState::Alert);
	}
	// Alert telegraph duration is respected, then Pursue (or Search if lost)
	{
		FNexusAIDecisionInput In = Base();
		In.Current = ENexusAIState::Alert;
		In.bHasTarget = In.bTargetVisible = true;
		In.TimeInState = 0.5f;
		TestEqual(TEXT("Alert holds during telegraph"), NexusDecideNextAIState(In, T), ENexusAIState::Alert);
		In.TimeInState = 1.0f;
		TestEqual(TEXT("Alert -> Pursue after telegraph"), NexusDecideNextAIState(In, T), ENexusAIState::Pursue);
		In.bTargetVisible = false;
		TestEqual(TEXT("Alert -> Search if lost during telegraph"), NexusDecideNextAIState(In, T), ENexusAIState::Search);
		In.bRecentlyAware = true;
		In.bTargetVisible = true;
		In.TimeInState = 0.4f;
		TestEqual(TEXT("Re-acquire uses the short telegraph"), NexusDecideNextAIState(In, T), ENexusAIState::Pursue);
	}
	// Pursue -> Attack only when in range, visible and ready
	{
		FNexusAIDecisionInput In = Base();
		In.Current = ENexusAIState::Pursue;
		In.bHasTarget = In.bTargetVisible = true;
		In.DistanceToTarget = 500.0f;
		TestEqual(TEXT("Pursue while out of range"), NexusDecideNextAIState(In, T), ENexusAIState::Pursue);
		In.DistanceToTarget = 150.0f;
		TestEqual(TEXT("Pursue -> Attack in range"), NexusDecideNextAIState(In, T), ENexusAIState::Attack);
		In.bAttackReady = false;
		TestEqual(TEXT("No attack during cooldown"), NexusDecideNextAIState(In, T), ENexusAIState::Pursue);
	}
	// Losing the player
	{
		FNexusAIDecisionInput In = Base();
		In.Current = ENexusAIState::Pursue;
		In.bHasTarget = true;
		In.bTargetVisible = false;
		In.TimeSinceTargetSeen = 1.0f;
		TestEqual(TEXT("Brief occlusion keeps pursuing"), NexusDecideNextAIState(In, T), ENexusAIState::Pursue);
		In.TimeSinceTargetSeen = 2.0f;
		TestEqual(TEXT("Pursue -> Search after grace"), NexusDecideNextAIState(In, T), ENexusAIState::Search);
		In.TimeSinceTargetSeen = 0.5f;
		In.bMoveFailed = true;
		TestEqual(TEXT("Path failure while unseen -> Search"), NexusDecideNextAIState(In, T), ENexusAIState::Search);
	}
	// Leash
	{
		FNexusAIDecisionInput In = Base();
		In.Current = ENexusAIState::Pursue;
		In.bHasTarget = In.bTargetVisible = true;
		In.DistanceToTarget = 800.0f;
		In.DistanceFromHome = 3500.0f;
		TestEqual(TEXT("Leash forces Return"), NexusDecideNextAIState(In, T), ENexusAIState::Return);
		// Returning from the leash edge, a sighting is ignored until the unit is back inside 80 % of the leash (ADR-023)
		In.Current = ENexusAIState::Return;
		In.DistanceFromHome = 2900.0f;
		TestEqual(TEXT("Return ignores a sighting near the leash edge"), NexusDecideNextAIState(In, T), ENexusAIState::Return);
		In.DistanceFromHome = 2500.0f;
		TestEqual(TEXT("Return ignores a sighting beyond 80 % of the leash"), NexusDecideNextAIState(In, T), ENexusAIState::Return);
		In.DistanceFromHome = 2300.0f;
		TestEqual(TEXT("Return -> Alert once well inside the leash"), NexusDecideNextAIState(In, T), ENexusAIState::Alert);
	}
	// Attack resolves back to Pursue
	{
		FNexusAIDecisionInput In = Base();
		In.Current = ENexusAIState::Attack;
		In.bHasTarget = true;
		In.bAttackInProgress = true;
		TestEqual(TEXT("Attack holds while in progress"), NexusDecideNextAIState(In, T), ENexusAIState::Attack);
		In.bAttackInProgress = false;
		TestEqual(TEXT("Attack -> Pursue when done"), NexusDecideNextAIState(In, T), ENexusAIState::Pursue);
		In.bHasTarget = false;
		TestEqual(TEXT("Attack -> Return if target gone"), NexusDecideNextAIState(In, T), ENexusAIState::Return);
	}
	// Search -> Return -> Patrol recovery
	{
		FNexusAIDecisionInput In = Base();
		In.Current = ENexusAIState::Search;
		In.TimeInState = 3.0f;
		TestEqual(TEXT("Search continues"), NexusDecideNextAIState(In, T), ENexusAIState::Search);
		In.TimeInState = 6.5f;
		TestEqual(TEXT("Search -> Return on timeout"), NexusDecideNextAIState(In, T), ENexusAIState::Return);
		In.TimeInState = 1.0f;
		In.bMoveFailed = true;
		TestEqual(TEXT("Search -> Return if unreachable"), NexusDecideNextAIState(In, T), ENexusAIState::Return);

		In = Base();
		In.Current = ENexusAIState::Return;
		TestEqual(TEXT("Return continues"), NexusDecideNextAIState(In, T), ENexusAIState::Return);
		In.bReachedDestination = true;
		TestEqual(TEXT("Return -> Patrol on arrival"), NexusDecideNextAIState(In, T), ENexusAIState::Patrol);
		In.bReachedDestination = false;
		In.bMoveFailed = true;
		TestEqual(TEXT("Return -> Patrol even if path fails (no permanent stuck state)"), NexusDecideNextAIState(In, T), ENexusAIState::Patrol);
		In.bHasPatrolRoute = false;
		TestEqual(TEXT("Units without a route go Idle"), NexusDecideNextAIState(In, T), ENexusAIState::Idle);
	}
	// Death overrides everything
	{
		FNexusAIDecisionInput In = Base();
		In.Current = ENexusAIState::Attack;
		In.bAttackInProgress = true;
		In.bIsDead = true;
		TestEqual(TEXT("Dead from any state"), NexusDecideNextAIState(In, T), ENexusAIState::Dead);
		In.bIsDead = false;
		In.Current = ENexusAIState::Dead;
		TestEqual(TEXT("Dead is terminal"), NexusDecideNextAIState(In, T), ENexusAIState::Dead);
	}
	return true;
}

// ADR-030: the 3D resolution on high-DPI displays keeps the pixel count of the DPI-unaware build in fullscreen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusRenderScaleTest, "Nexus.Settings.RenderScaleFollowsDPI", NexusTest::Flags)
bool FNexusRenderScaleTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("100 % display: no change"), UNexusGameInstance::ComputeRenderScale(true, 1.0f, 100.0f), 0.0f);
	TestEqual(TEXT("125 %, fullscreen, Epic: 80 % (1536x864 of 1920x1080)"), UNexusGameInstance::ComputeRenderScale(true, 1.25f, 100.0f), 80.0f);
	TestEqual(TEXT("125 %, window: the preset's 100 %"), UNexusGameInstance::ComputeRenderScale(false, 1.25f, 100.0f), 100.0f);
	TestTrue(TEXT("150 %, fullscreen, Medium (71 %): 47.3 %"), FMath::IsNearlyEqual(UNexusGameInstance::ComputeRenderScale(true, 1.5f, 71.0f), 71.0f / 1.5f, 0.01f));
	TestEqual(TEXT("A project-default preset (0) counts as 100 %"), UNexusGameInstance::ComputeRenderScale(true, 2.0f, 0.0f), 50.0f);
	TestEqual(TEXT("Never below 25 %"), UNexusGameInstance::ComputeRenderScale(true, 3.0f, 50.0f), 25.0f);
	return true;
}

// ADR-032: Easy is easier than Medium is easier than Hard, and no level breaks the fairness limits
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusDifficultyTableTest, "Nexus.Settings.DifficultyTable", NexusTest::Flags)
bool FNexusDifficultyTableTest::RunTest(const FString& Parameters)
{
	const FNexusDifficultyTuning& E = NexusDifficulty::Tuning(ENexusDifficulty::Easy);
	const FNexusDifficultyTuning& M = NexusDifficulty::Tuning(ENexusDifficulty::Medium);
	const FNexusDifficultyTuning& H = NexusDifficulty::Tuning(ENexusDifficulty::Hard);
	TestTrue(TEXT("Medium is the tuning the checks were made against"), M.PlayerMaxHPScale == 1.0f && M.PlayerDamageScale == 1.0f && M.EnemyCooldownScale == 1.0f
		&& M.EnemySightScale == 1.0f && M.EnemyAlertScale == 1.0f && M.EnemyChaseScale == 1.0f && M.RegenDelayScale == 1.0f && M.RegenRateScale == 1.0f);
	TestTrue(TEXT("integrity: Easy > Medium > Hard (16 / 10 / 6 from 10)"), FMath::RoundToInt(10.0f * E.PlayerMaxHPScale) == 16 && FMath::RoundToInt(10.0f * H.PlayerMaxHPScale) == 6);
	TestTrue(TEXT("strikes: Easy > Medium > Hard"), E.PlayerDamageScale > M.PlayerDamageScale && M.PlayerDamageScale > H.PlayerDamageScale);
	TestTrue(TEXT("regeneration: sooner and faster on Easy, later and slower on Hard"), E.RegenDelayScale < 1.0f && E.RegenRateScale > 1.0f && H.RegenDelayScale > 1.0f && H.RegenRateScale < 1.0f);
	TestTrue(TEXT("units attack less often on Easy, more often on Hard"), E.EnemyCooldownScale > 1.0f && H.EnemyCooldownScale < 1.0f);
	TestTrue(TEXT("units see less far on Easy, further on Hard"), E.EnemySightScale < 1.0f && H.EnemySightScale > 1.0f);
	for (const FNexusDifficultyTuning* T : { &E, &M, &H })
	{
		TestTrue(TEXT("fair: the alert telegraph is never shorter than Medium's"), T->EnemyAlertScale >= 1.0f);
		TestTrue(TEXT("fair: units never chase faster than on Medium"), T->EnemyChaseScale <= 1.0f);
	}
	ENexusDifficulty Parsed = ENexusDifficulty::Medium;
	TestTrue(TEXT("parse hard"), NexusDifficulty::Parse(TEXT("hard"), Parsed) && Parsed == ENexusDifficulty::Hard);
	TestTrue(TEXT("parse Easy"), NexusDifficulty::Parse(TEXT("Easy"), Parsed) && Parsed == ENexusDifficulty::Easy);
	TestFalse(TEXT("parse rejects other words"), NexusDifficulty::Parse(TEXT("nightmare"), Parsed));
	return true;
}

// Daily 2026-12-13: Vibration off in Settings stops every rumble (all four go through PlayRumble's ShouldRumble gate).
// Uses a local settings struct, so the owner's saved settings slot is never touched
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusVibrationGateTest, "Nexus.Settings.VibrationGatesRumble", NexusTest::Flags)
bool FNexusVibrationGateTest::RunTest(const FString& Parameters)
{
	FNexusPlayerSettings Settings;
	TestTrue(TEXT("Vibration is on by default"), Settings.bVibration);
	TestTrue(TEXT("default settings: rumble plays"), UNexusGameInstance::ShouldRumble(&Settings));
	Settings.bVibration = false;
	TestFalse(TEXT("Vibration off: no rumble"), UNexusGameInstance::ShouldRumble(&Settings));
	Settings.bVibration = true;
	TestTrue(TEXT("Vibration on again: rumble plays"), UNexusGameInstance::ShouldRumble(&Settings));
	TestTrue(TEXT("no game instance (bare world): rumble plays"), UNexusGameInstance::ShouldRumble(nullptr));
	TestFalse(TEXT("no controller: nothing sent"), UNexusGameInstance::PlayRumble(nullptr, 0.4f, 0.25f, false, true, false, true));
	return true;
}

// Daily 2026-12-14: Look sensitivity scales both axes and Invert look Y flips only the pitch (the character's DoLook
// calls ComputeLookInput). Uses a local settings struct, so the owner's saved settings slot is never touched
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusLookInputTest, "Nexus.Settings.LookSensitivityAndInvert", NexusTest::Flags)
bool FNexusLookInputTest::RunTest(const FString& Parameters)
{
	const FVector2D Raw(2.0f, -0.5f);
	auto LookIs = [this, &Raw](const TCHAR* What, const FNexusPlayerSettings* S, const FVector2D& Expected)
	{
		const FVector2D Got = UNexusGameInstance::ComputeLookInput(S, Raw);
		TestTrue(FString::Printf(TEXT("%s (got %s, expected %s)"), What, *Got.ToString(), *Expected.ToString()), Got.Equals(Expected, 1e-4f));
	};
	FNexusPlayerSettings Settings;
	TestTrue(TEXT("sensitivity is 1x by default"), FMath::IsNearlyEqual(Settings.LookSensitivity, 1.0f));
	TestFalse(TEXT("Invert look Y is off by default"), Settings.bInvertLookY);
	LookIs(TEXT("default settings: look input unchanged"), &Settings, Raw);
	Settings.LookSensitivity = 2.5f;
	LookIs(TEXT("2.5x: both axes scaled"), &Settings, FVector2D(5.0f, -1.25f));
	Settings.bInvertLookY = true;
	LookIs(TEXT("2.5x inverted: pitch flipped, yaw kept"), &Settings, FVector2D(5.0f, 1.25f));
	Settings.LookSensitivity = 1.0f;
	LookIs(TEXT("1x inverted: only the pitch sign changes"), &Settings, FVector2D(2.0f, 0.5f));
	LookIs(TEXT("no game instance (bare world): look input unchanged"), nullptr, Raw);
	// Daily 2026-12-15: a value from an edited or old save is clamped where it is applied (non-finite -> 1x)
	// Daily 2026-12-17: the range is the Settings slider's, 0.2-3.0x (Min/MaxLookSensitivity)
	TestTrue(TEXT("the sensitivity range is 0.2-3.0x"), FMath::IsNearlyEqual(UNexusGameInstance::MinLookSensitivity, 0.2f) && FMath::IsNearlyEqual(UNexusGameInstance::MaxLookSensitivity, 3.0f));
	Settings.bInvertLookY = false;
	Settings.LookSensitivity = 0.0f;
	LookIs(TEXT("0x from a save: clamped to 0.2x, the camera still turns"), &Settings, FVector2D(0.4f, -0.1f));
	Settings.LookSensitivity = -3.0f;
	LookIs(TEXT("negative from a save: clamped to 0.2x, never reversed"), &Settings, FVector2D(0.4f, -0.1f));
	Settings.LookSensitivity = 50.0f;
	LookIs(TEXT("50x from a save: clamped to 3x"), &Settings, FVector2D(6.0f, -1.5f));
	Settings.LookSensitivity = 4.0f;
	LookIs(TEXT("4x (the old upper clamp) from a save: clamped to 3x, the slider's end"), &Settings, FVector2D(6.0f, -1.5f));
	TestTrue(TEXT("ClampLookSensitivity keeps the slider's ends"), FMath::IsNearlyEqual(UNexusGameInstance::ClampLookSensitivity(0.2f), 0.2f) && FMath::IsNearlyEqual(UNexusGameInstance::ClampLookSensitivity(3.0f), 3.0f));
	Settings.LookSensitivity = std::numeric_limits<float>::quiet_NaN();
	LookIs(TEXT("NaN from a save: falls back to 1x"), &Settings, Raw);
	TestTrue(TEXT("ClampLookSensitivity keeps an in-range value"), FMath::IsNearlyEqual(UNexusGameInstance::ClampLookSensitivity(2.5f), 2.5f));
	TestTrue(TEXT("ClampLookSensitivity: infinity falls back to 1x"), FMath::IsNearlyEqual(UNexusGameInstance::ClampLookSensitivity(std::numeric_limits<float>::infinity()), 1.0f));
	return true;
}

// Daily 2026-12-16: Master volume from an edited or old save is kept in 0-1 where it is set, loaded and applied
// (ClampMasterVolume); a non-finite value falls back to the default. Pure rule: the settings slot is never touched
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusMasterVolumeClampTest, "Nexus.Settings.MasterVolumeClamp", NexusTest::Flags)
bool FNexusMasterVolumeClampTest::RunTest(const FString& Parameters)
{
	auto VolumeIs = [this](const TCHAR* What, float In, float Expected)
	{
		const float Got = UNexusGameInstance::ClampMasterVolume(In);
		TestTrue(FString::Printf(TEXT("%s (got %.3f, expected %.3f)"), What, Got, Expected), FMath::IsNearlyEqual(Got, Expected));
	};
	const float Default = FNexusPlayerSettings().MasterVolume;
	TestTrue(TEXT("Master volume is 0.8 by default"), FMath::IsNearlyEqual(Default, 0.8f));
	VolumeIs(TEXT("the default is kept"), Default, Default);
	VolumeIs(TEXT("0 (muted) is kept"), 0.0f, 0.0f);
	VolumeIs(TEXT("1 (full) is kept"), 1.0f, 1.0f);
	VolumeIs(TEXT("0.35 is kept"), 0.35f, 0.35f);
	VolumeIs(TEXT("negative from a save: muted, never inverted"), -0.5f, 0.0f);
	VolumeIs(TEXT("7 from a save: full, never over-driven"), 7.0f, 1.0f);
	VolumeIs(TEXT("NaN from a save: the default"), std::numeric_limits<float>::quiet_NaN(), Default);
	VolumeIs(TEXT("infinity from a save: the default"), std::numeric_limits<float>::infinity(), Default);
	VolumeIs(TEXT("minus infinity from a save: the default"), -std::numeric_limits<float>::infinity(), Default);
	return true;
}

// Daily 2026-12-24: a Difficulty byte that is no level (edited or damaged save) becomes Medium when settings are loaded or
// set. The table and the labels already treated it as Medium, but the Settings button counted on from the raw byte, so
// its first press could seem to do nothing (3 shows MEDIUM, and one press on is Medium again)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusDifficultySanitizeTest, "Nexus.Settings.DifficultySanitize", NexusTest::Flags)
bool FNexusDifficultySanitizeTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Medium is the default"), FNexusPlayerSettings().Difficulty == ENexusDifficulty::Medium);
	for (int32 Byte = 0; Byte <= 255; ++Byte)
	{
		const ENexusDifficulty Raw = static_cast<ENexusDifficulty>(Byte);
		const ENexusDifficulty Expected = Byte <= 2 ? Raw : ENexusDifficulty::Medium;
		const ENexusDifficulty Got = NexusDifficulty::Sanitize(Raw);
		if (Got != Expected)
		{
			AddError(FString::Printf(TEXT("byte %d gave %d, expected %d"), Byte, static_cast<int32>(Got), static_cast<int32>(Expected)));
		}
		// The rule must agree with what the table and the label already show for the raw byte
		if (&NexusDifficulty::Tuning(Raw) != &NexusDifficulty::Tuning(Got) || !NexusDifficulty::Name(Raw).EqualTo(NexusDifficulty::Name(Got)))
		{
			AddError(FString::Printf(TEXT("byte %d: the tuning or the name differs from the sanitized level's"), Byte));
		}
	}
	return true;
}

// Daily 2026-12-25: progress from an edited or damaged save is repaired on load (SanitizeProgress). The level indices were
// already clamped where they are read, but a NaN best time could never be beaten or replaced. Uses a transient save
// object: the progress slot is never touched
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusProgressSanitizeTest, "Nexus.Settings.ProgressSanitize", NexusTest::Flags)
bool FNexusProgressSanitizeTest::RunTest(const FString& Parameters)
{
	UNexusProgressSave* Save = NewObject<UNexusProgressSave>();
	TestEqual(TEXT("a new save needs no repair"), UNexusGameInstance::SanitizeProgress(*Save), 0);

	Save->HighestUnlocked = 3;
	Save->ContinueLevel = 2;
	Save->BestTimes = { 88.5f, 0.0f, 120.0f };
	Save->bCampaignComplete = true;
	TestEqual(TEXT("a normal save needs no repair"), UNexusGameInstance::SanitizeProgress(*Save), 0);
	TestTrue(TEXT("a normal save is unchanged"), Save->HighestUnlocked == 3 && Save->ContinueLevel == 2 && Save->bCampaignComplete
		&& Save->BestTimes == TArray<float>({ 88.5f, 0.0f, 120.0f }));

	Save->ContinueLevel = 9;
	TestEqual(TEXT("CONTINUE past the highest unlocked level: one repair"), UNexusGameInstance::SanitizeProgress(*Save), 1);
	TestEqual(TEXT("CONTINUE stops at the highest unlocked level"), Save->ContinueLevel, 3);

	Save->HighestUnlocked = 99;
	TestEqual(TEXT("an index above the campaign's length is left to the getters"), UNexusGameInstance::SanitizeProgress(*Save), 0);
	TestEqual(TEXT("and is kept"), Save->HighestUnlocked, 99);

	Save->HighestUnlocked = -4;
	Save->ContinueLevel = -1;
	const float NaN = std::numeric_limits<float>::quiet_NaN();
	const float Inf = std::numeric_limits<float>::infinity();
	Save->BestTimesEasy = { NaN, 70.0f };
	Save->BestTimes = { 88.5f, -5.0f };
	Save->BestTimesHard = { Inf, -Inf, 95.0f };
	TestEqual(TEXT("two indices and four times repaired"), UNexusGameInstance::SanitizeProgress(*Save), 6);
	TestTrue(TEXT("negative indices become 0"), Save->HighestUnlocked == 0 && Save->ContinueLevel == 0);
	TestTrue(TEXT("Easy: NaN becomes never completed, the good time is kept"), Save->BestTimesEasy == TArray<float>({ 0.0f, 70.0f }));
	TestTrue(TEXT("Medium: a negative time becomes never completed"), Save->BestTimes == TArray<float>({ 88.5f, 0.0f }));
	TestTrue(TEXT("Hard: infinities become never completed"), Save->BestTimesHard == TArray<float>({ 0.0f, 0.0f, 95.0f }));
	TestEqual(TEXT("a repaired save needs no second repair"), UNexusGameInstance::SanitizeProgress(*Save), 0);
	return true;
}

// Daily 2026-12-26: forgiving jumps. The hero really walks off a platform and lands in a ticking world: a jump just after
// the edge still works, one well after it does not, and one just before landing happens on landing
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNexusForgivingJumpTest, "Nexus.Player.ForgivingJump", NexusTest::Flags)
bool FNexusForgivingJumpTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("inside the window"), ANexusCharacter::IsWithinJumpWindow(10.1, 10.0, 0.12f));
	TestFalse(TEXT("after the window"), ANexusCharacter::IsWithinJumpWindow(10.2, 10.0, 0.12f));
	TestFalse(TEXT("a window of 0 is off"), ANexusCharacter::IsWithinJumpWindow(10.0, 10.0, 0.0f));

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UClass* HeroClass = GetDefault<UNexusDeveloperSettings>()->HeroClass.LoadSynchronous();   // the C++ class is abstract
	if (!TestNotNull(TEXT("engine cube"), Cube) || !TestNotNull(TEXT("hero class"), HeroClass))
	{
		return false;
	}
	NexusTest::FScopedGameWorld Scope;
	auto AddBox = [&](const FVector& Location, const FVector& Scale)
	{
		AStaticMeshActor* Box = Scope.Spawn<AStaticMeshActor>(Location);
		Box->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Box->GetStaticMeshComponent()->SetStaticMesh(Cube);
		Box->SetActorScale3D(Scale);
	};
	AddBox(FVector(0, 0, -50), FVector(40, 40, 1));    // floor, top at 0
	AddBox(FVector(0, 0, 150), FVector(4, 4, 3));      // platform, top at 300, edge at X 200

	const float Step = 1.0f / 60.0f;
	// Walks a fresh hero off the platform; presses jump PressDelay s after the edge, or (if negative) once the feet are
	// PressHeight above the floor, and lets go one frame later. Returns whether the hero then rose.
	// By dodge or knockback he leaves the platform from just before the edge instead of walking off it
	enum class EExit { Walk, Dodge, DodgeWithoutRule, Knockback };
	auto Run = [&](float PressDelay, float PressHeight, const TCHAR* Name, EExit Exit = EExit::Walk)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ANexusCharacter* Hero = Scope.World->SpawnActor<ANexusCharacter>(HeroClass, FTransform(FVector(120, 0, 393)), Params);
		if (!TestNotNull(TEXT("hero spawned"), Hero))
		{
			return false;
		}
		UCharacterMovementComponent* Move = Hero->GetCharacterMovement();
		Move->bRunPhysicsWithNoController = true;
		Move->SetMovementMode(MOVE_Falling);   // without a controller the movement mode is never set
		if (Exit == EExit::DodgeWithoutRule)
		{
			// The no-grace rule looks back over the dodge's invulnerability time: 0 switches the rule off
			const FFloatProperty* Window = FindFProperty<FFloatProperty>(HeroClass, TEXT("DodgeInvulnerabilityTime"));
			if (!TestNotNull(TEXT("DodgeInvulnerabilityTime property"), Window))
			{
				Hero->Destroy();
				return false;
			}
			Window->SetPropertyValue_InContainer(Hero, 0.0f);
		}
		bool bWalked = false, bLeft = false, bPressed = false, bReleased = false, bRose = false, bPushed = false;
		float SinceEdge = 0.0f;
		for (int32 Frame = 0; Frame < 240; ++Frame)
		{
			if (!bLeft)
			{
				Hero->AddMovementInput(FVector::ForwardVector, 1.0f, true);
			}
			if (Exit != EExit::Walk && !bPushed && Move->IsMovingOnGround() && Hero->GetActorLocation().X >= 160.0)
			{
				bPushed = true;
				if (Exit == EExit::Knockback)
				{
					Hero->LaunchCharacter(FVector(900, 0, 250), true, true);   // slower upwards than the 300 cm/s of bRose
				}
				else
				{
					Hero->DoDodge();
				}
			}
			if (bPressed && !bReleased)
			{
				Hero->JumpReleased();
				bReleased = true;
			}
			const float Feet = Hero->GetActorLocation().Z - 90.0f;
			if (bLeft && !bPressed && (PressDelay >= 0.0f ? SinceEdge >= PressDelay : Feet <= PressHeight))
			{
				Hero->JumpPressed();
				bPressed = true;
			}
			Scope.World->Tick(LEVELTICK_All, Step);
			++GFrameCounter;
			bWalked |= Move->IsMovingOnGround();
			if (bLeft) { SinceEdge += Step; }
			// A dodge or knockback is in the air while still over the platform: that is not off the edge yet
			bLeft |= bWalked && Move->IsFalling() && (Exit == EExit::Walk || (bPushed && Hero->GetActorLocation().X > 200.0));
			bRose |= bPressed && Move->Velocity.Z > 300.0;
		}
		TestTrue(FString::Printf(TEXT("%s: left the edge as planned and pressed jump"), Name), bLeft && bPressed && bPushed == (Exit != EExit::Walk));
		TestTrue(FString::Printf(TEXT("%s: ended on the floor"), Name), Move->IsMovingOnGround() && Hero->GetActorLocation().Z < 100.0);
		Hero->Destroy();
		return bRose;
	};
	TestTrue(TEXT("0.05 s after the edge: jumps"), Run(0.05f, 0.0f, TEXT("ledge grace")));
	TestFalse(TEXT("0.25 s after the edge: no jump"), Run(0.25f, 0.0f, TEXT("too late")));
	TestTrue(TEXT("40 cm above the floor: jumps on landing"), Run(-1.0f, 40.0f, TEXT("landing buffer")));
	// Daily 2026-12-27: only walking off earns the grace. The control run shows that the dodge rule is what stops the jump
	TestFalse(TEXT("0.03 s after a dodge off the edge: no jump"), Run(0.03f, 0.0f, TEXT("dodge"), EExit::Dodge));
	TestTrue(TEXT("the same dodge with the rule off: jumps"), Run(0.03f, 0.0f, TEXT("dodge without the rule"), EExit::DodgeWithoutRule));
	TestFalse(TEXT("0.03 s after a knockback off the edge: no jump"), Run(0.03f, 0.0f, TEXT("knockback"), EExit::Knockback));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
