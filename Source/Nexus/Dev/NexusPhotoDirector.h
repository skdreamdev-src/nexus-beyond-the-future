// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/SlateWrapperTypes.h"
#include "NexusPhotoDirector.generated.h"

class ACameraActor;

/**
 *  Portfolio stills from the running game (ADR-023). The autopilot asks for a photo at story moments: arrival, the
 *  briefing, each station powering up, the first fight with each unit, a drone charging its laser, the open gateway and
 *  the ending. The director then freezes time (global time dilation, so the camera still updates), hides the HUD, frames
 *  the player and the subject with its own camera (line of sight checked; otherwise the gameplay camera), renders the
 *  frame at a fixed size with HighResShot and lets time run again. In effect a photo mode: the scene is the real game
 *  state at that moment.
 *  Command line (with -NexusAutopilot): -NexusPhotos=1920x1080. Files: Saved/Screenshots/<platform>/Photo_<nn>_<tag>.png
 */
UCLASS(ClassGroup=(Nexus))
class UNexusPhotoDirector : public UActorComponent
{
	GENERATED_BODY()

public:

	UNexusPhotoDirector();

	enum class EFraming : uint8
	{
		OverShoulder,   // behind the player, looking where the player looks
		Pair,           // the player and the subject side by side
		Shoulder,       // behind the player, looking past them at the subject
		HeroFront,      // three-quarter front of the player
		Gateway         // the player small against a large subject, from behind
	};

	/** Size for HighResShot, e.g. "1920x1080" */
	void SetSize(const FString& InSize) { Size = InSize; }

	/** Queues a photo Delay game seconds from now; a tag is only photographed once */
	void Request(const FString& Tag, AActor* Subject, EFraming Framing, float Delay);

	int32 GetPhotosTaken() const { return Index; }

protected:

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	enum class EPhase : uint8 { Idle, Settling, Capturing };

	struct FRequest
	{
		FString Tag;
		TWeakObjectPtr<AActor> Subject;
		EFraming Framing = EFraming::Pair;
		float At = 0.0f;
	};

	bool Compose(const FRequest& Photo, FVector& OutLocation, FRotator& OutRotation, float& OutFov) const;
	/** Where to aim at a subject: the portal centre, an interactable's focus point, a drone's hovering body */
	FVector FocusPoint(const AActor* Subject) const;
	bool Clear(const FVector& From, const FVector& To, const AActor* IgnoreA, const AActor* IgnoreB) const;
	void Begin(const FRequest& Photo);
	void End();

	TArray<FRequest> Queue;
	TSet<FString> Seen;
	FString Size = TEXT("1920x1080");
	EPhase Phase = EPhase::Idle;
	int32 Frames = 0;
	int32 Index = 0;
	float Clock = 0.0f;
	FString CurrentName;
	bool bOwnCamera = false;
	ESlateVisibility HUDVisibility = ESlateVisibility::SelfHitTestInvisible;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;

	/** The view target before the photo (restored afterwards) */
	UPROPERTY(Transient)
	TObjectPtr<AActor> PreviousViewTarget;
};
