// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NexusTypes.h"
#include "NexusGateway.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UBoxComponent;
class USphereComponent;
class UCameraComponent;
class UAudioComponent;
class UMaterialInstanceDynamic;
class ACharacter;

/**
 *  The monumental energy gateway. Locked until UNexusObjectiveSubsystem reports all nodes active,
 *  then plays an unlock sequence (rings spin up, portal ignites, beacon turns cyan, barrier drops).
 *  Entering the open portal triggers the ending cinematic exactly once.
 *
 *  Local space: +X faces the approaching player, the ring stands in the YZ plane, centered at RingCenterHeight.
 *  The ring stands on a raised threshold platform (top at ThresholdHeight) reached by wide front stairs.
 *  The stairs mesh is visual only; a hidden sloped box provides smooth walkable/navigable collision (project rule).
 */
UCLASS()
class ANexusGateway : public AActor
{
	GENERATED_BODY()

public:

	ANexusGateway();

	UFUNCTION(BlueprintPure, Category="Gateway")
	ENexusGatewayState GetState() const { return State; }

	UFUNCTION(BlueprintPure, Category="Gateway")
	bool IsLocked() const { return State == ENexusGatewayState::Locked; }

	/** Starts the unlock sequence (normally driven by the objective subsystem) */
	UFUNCTION(BlueprintCallable, Category="Gateway")
	void Unlock();

	/** World location an agent should walk to in order to enter the portal */
	FVector GetEntryLocation() const;

	/** Centre of the portal disc (photo framing, ADR-023) */
	FVector GetPortalCenter() const;

	/** Height of the threshold platform top; matches the authored SM_Gate_Base and SM_Gate_Stairs meshes */
	static constexpr float ThresholdHeight = 150.0f;

	UPROPERTY(EditAnywhere, Category="Gateway", meta=(Units="cm"))
	float RingCenterHeight = 720.0f;

	/** Starts already open (decorative use, e.g. the main menu backdrop). Never triggers the ending. */
	UPROPERTY(EditAnywhere, Category="Gateway")
	bool bDecorativeOpen = false;

	UPROPERTY(EditAnywhere, Category="Gateway", meta=(Units="s"))
	float UnlockDuration = 3.5f;

	UPROPERTY(EditAnywhere, Category="Gateway|Ending", meta=(Units="s"))
	float EndingDuration = 9.0f;

	UPROPERTY(EditAnywhere, Category="Gateway|Ending")
	FVector CinematicStart = FVector(1250.0f, 560.0f, 420.0f);

	UPROPERTY(EditAnywhere, Category="Gateway|Ending")
	FVector CinematicEnd = FVector(3000.0f, -1150.0f, 1450.0f);

	UPROPERTY(EditAnywhere, Category="Gateway")
	FLinearColor LockedColor = FLinearColor(1.0f, 0.3f, 0.05f);

	UPROPERTY(EditAnywhere, Category="Gateway")
	FLinearColor OpenColor = FLinearColor(0.06f, 0.32f, 1.0f);

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION()
	void HandleAllNodesActivated();

	UFUNCTION()
	void HandleEntryOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleApproachOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> BaseMesh;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> FrameMesh;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> InnerRingMesh;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> PortalMesh;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> BeaconMesh;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> StairsMesh;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UBoxComponent> StairsRamp;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UPointLightComponent> PortalLight;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UBoxComponent> Barrier;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UBoxComponent> EntryTrigger;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<USphereComponent> ApproachVolume;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UCameraComponent> CinematicCamera;

private:

	void BeginEnding(ACharacter* PlayerCharacter);
	void TickUnlock(float DeltaSeconds);
	void TickEnding(float DeltaSeconds);
	void ApplyPower(float Alpha, float Boost);

	ENexusGatewayState State = ENexusGatewayState::Locked;
	float StateElapsed = 0.0f;
	float InnerRingSpeed = 6.0f;
	float PortalSpeed = 0.05f;   // swirl speed set by ApplyPower
	float PortalPhase = 0.0f;    // integrated swirl phase, the portal material's "Phase"
	float LastLockedMessageTime = -100.0f;
	bool bPlayerVanished = false;
	bool bFadeStarted = false;
	bool bEndScreenShown = false;

	TWeakObjectPtr<ACharacter> EndingCharacter;

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> PortalMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BeaconMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> InnerRingMaterial;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> PortalAudio;
};
