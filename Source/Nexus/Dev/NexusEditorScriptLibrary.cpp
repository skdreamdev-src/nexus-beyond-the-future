// NEXUS: Beyond the Future

#include "NexusEditorScriptLibrary.h"
#include "Nexus.h"
#include "GameFramework/Volume.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"
#include "NavigationData.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"

#if WITH_EDITOR
#include "ActorFactories/ActorFactory.h"
#include "Builders/CubeBuilder.h"
#endif

bool UNexusEditorScriptLibrary::MakeBoxVolume(AVolume* Volume, FVector HalfExtent)
{
#if WITH_EDITOR
	if (!Volume)
	{
		return false;
	}
	UCubeBuilder* Builder = NewObject<UCubeBuilder>();
	Builder->X = HalfExtent.X * 2.0f;
	Builder->Y = HalfExtent.Y * 2.0f;
	Builder->Z = HalfExtent.Z * 2.0f;
	Volume->SetActorScale3D(FVector::OneVector);
	UActorFactory::CreateBrushForVolumeActor(Volume, Builder);

	if (ANavMeshBoundsVolume* NavVolume = Cast<ANavMeshBoundsVolume>(Volume))
	{
		if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Volume->GetWorld()))
		{
			NavSys->OnNavigationBoundsUpdated(NavVolume);
		}
	}
	UE_LOG(LogNexus, Log, TEXT("MakeBoxVolume: %s -> %s"), *Volume->GetName(), *Volume->GetComponentsBoundingBox(true).GetExtent().ToCompactString());
	return true;
#else
	return false;
#endif
}

int32 UNexusEditorScriptLibrary::BuildNavigationNow(UObject* WorldContextObject)
{
#if WITH_EDITOR
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
	{
		UE_LOG(LogNexus, Error, TEXT("BuildNavigationNow: no world"));
		return 0;
	}

	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!NavSys)
	{
		FNavigationSystem::AddNavigationSystemToWorld(*World, FNavigationSystemRunMode::EditorMode);
		NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	}
	if (!NavSys)
	{
		UE_LOG(LogNexus, Error, TEXT("BuildNavigationNow: navigation system unavailable"));
		return 0;
	}

	// Headless editor worlds keep the async-load/initial locks forever (nothing will release them);
	// nothing is loading here, so release them before building
	NavSys->RemoveNavigationBuildLock(ENavigationBuildLock::AsyncLoadLock | ENavigationBuildLock::InitialLock | ENavigationBuildLock::Custom,
		UNavigationSystemV1::ELockRemovalRebuildAction::NoRebuild);

	// Register every bounds volume (script-spawned volumes may have registered before they had a brush)
	for (TActorIterator<ANavMeshBoundsVolume> It(World); It; ++It)
	{
		NavSys->OnNavigationBoundsUpdated(*It);
	}

	// Ensure the default RecastNavMesh exists (it is not placeable from script)
	if (!NavSys->GetDefaultNavDataInstance(FNavigationSystem::Create))
	{
		UE_LOG(LogNexus, Error, TEXT("BuildNavigationNow: could not create default navigation data"));
	}

	NavSys->Build();
	int32 Built = 0;
	for (ANavigationData* NavData : NavSys->NavDataSet)
	{
		if (NavData)
		{
			NavData->EnsureBuildCompletion();
			++Built;
		}
	}
	UE_LOG(LogNexus, Log, TEXT("BuildNavigationNow: built %d navigation data actor(s)"), Built);
	return Built;
#else
	return 0;
#endif
}
