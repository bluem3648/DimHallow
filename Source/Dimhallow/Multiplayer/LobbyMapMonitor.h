#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "LobbyMapMonitor.generated.h"

class ADimhallowCharacter;
class ALobbyLiftActor;
class UCameraComponent;
class ULobbyMapScreenWidget;
class UPointLightComponent;
class UStaticMeshComponent;
class UWidgetComponent;

/**
 *  Old CRT monitor beside the lobby lift, where the host picks the map the party travels to and unlocks new ones
 *  with the room money. Every machine spawns its own copy from ALobbyLiftActor and nothing about it is replicated:
 *  the pick and the unlocks live in ARoomBank, which every machine already sees.
 *
 *  Its screen always shows the room's pick. Pressing the interaction key on it moves the view into the screen and
 *  opens the same screen full size with a mouse cursor; only the host can click through it, the others just read
 *  it. Leaving with Escape or the interaction key brings the view back. Picking closes once the lift departs
 */
UCLASS(NotPlaceable)
class DIMHALLOW_API ALobbyMapMonitor : public AActor, public IInteractable
{
	GENERATED_BODY()

public:

	/** Constructor */
	ALobbyMapMonitor();

	/** Remembers the lift whose departure closes the picking */
	void Setup(ALobbyLiftActor* InLift);

	/** Returns the prompt: picking for the host, reading for the others, nothing once the lift has left */
	virtual FText GetInteractionText_Implementation() const override;

	/** Local: moves the player's view into the screen and opens it full size. Does nothing for other players' characters */
	void BeginLocalUse(ADimhallowCharacter* User);

	/** Local: closes the full size screen and gives the view and controls back */
	void EndLocalUse();

	/** Returns true while the local player is looking into the screen */
	bool IsInUse() const { return UsingCharacter.IsValid(); }

	/** Returns true once picking is closed because the lift has departed */
	bool IsLocked() const;

	/** Closes the screen when its user can no longer use it */
	virtual void Tick(float DeltaSeconds) override;

protected:

	/** Closes the full size screen if the level ends while it is open */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Places the screen and the view on the model */
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Floor of the actor, at the foot of the stand. The screen faces +X */
	UPROPERTY(VisibleAnywhere, Category="Lobby|Map Monitor")
	TObjectPtr<USceneComponent> Root;

	/** Lower crate of the stand */
	UPROPERTY(VisibleAnywhere, Category="Lobby|Map Monitor")
	TObjectPtr<UStaticMeshComponent> StandLower;

	/** Upper crate of the stand, turned a little so the pile looks thrown together */
	UPROPERTY(VisibleAnywhere, Category="Lobby|Map Monitor")
	TObjectPtr<UStaticMeshComponent> StandUpper;

	/** The monitor itself */
	UPROPERTY(VisibleAnywhere, Category="Lobby|Map Monitor")
	TObjectPtr<UStaticMeshComponent> Body;

	/** Picture on the glass */
	UPROPERTY(VisibleAnywhere, Category="Lobby|Map Monitor")
	TObjectPtr<UWidgetComponent> Screen;

	/** Where the view goes while the screen is used */
	UPROPERTY(VisibleAnywhere, Category="Lobby|Map Monitor")
	TObjectPtr<UCameraComponent> ViewCamera;

	/** Faint green glow the screen throws around it */
	UPROPERTY(VisibleAnywhere, Category="Lobby|Map Monitor")
	TObjectPtr<UPointLightComponent> Glow;

	/** Size of the monitor model. 1 is the model as imported, about 81 cm wide */
	UPROPERTY(EditAnywhere, Category="Lobby|Map Monitor", meta = (ClampMin = 0.1, ClampMax = 3))
	float MonitorScale = 0.7f;

	/** Turn of the model so its glass faces +X. The model as imported looks toward +Y */
	UPROPERTY(EditAnywhere, Category="Lobby|Map Monitor", meta = (Units = "deg"))
	float MonitorYaw = -90.0f;

	/** Height of the stand the monitor sits on */
	UPROPERTY(EditAnywhere, Category="Lobby|Map Monitor", meta = (ClampMin = 0, Units = "cm"))
	float StandHeight = 92.0f;

	/** Middle of the glass from the middle of the model, at a MonitorScale of 1. X is toward the viewer */
	UPROPERTY(EditAnywhere, Category="Lobby|Map Monitor", meta = (Units = "cm"))
	FVector ScreenOffset = FVector(37.0f, 0.0f, 8.0f);

	/** Width and height of the glass at a MonitorScale of 1 */
	UPROPERTY(EditAnywhere, Category="Lobby|Map Monitor", meta = (Units = "cm"))
	FVector2D ScreenSize = FVector2D(60.0f, 45.0f);

	/** How far in front of the glass the view stands while the screen is used */
	UPROPERTY(EditAnywhere, Category="Lobby|Map Monitor", meta = (ClampMin = 5, Units = "cm"))
	float ViewDistance = 45.0f;

	/** Seconds the view takes to move into and out of the screen */
	UPROPERTY(EditAnywhere, Category="Lobby|Map Monitor", meta = (ClampMin = 0, Units = "s"))
	float ViewBlendTime = 0.35f;

	/** How much brighter than its widget colours the screen shines, so it reads in the dark lobby */
	UPROPERTY(EditAnywhere, Category="Lobby|Map Monitor", meta = (ClampMin = 0.1, ClampMax = 10))
	float ScreenBrightness = 2.5f;

	/** How bright the screen's glow is */
	UPROPERTY(EditAnywhere, Category="Lobby|Map Monitor", meta = (ClampMin = 0, Units = "cd"))
	float GlowIntensity = 6.0f;

	/** How far the screen's glow reaches */
	UPROPERTY(EditAnywhere, Category="Lobby|Map Monitor", meta = (ClampMin = 0, Units = "cm"))
	float GlowRadius = 260.0f;

private:

	/** Lift whose departure closes the picking */
	TWeakObjectPtr<ALobbyLiftActor> Lift;

	/** Local character looking into the screen */
	TWeakObjectPtr<ADimhallowCharacter> UsingCharacter;

	/** Full size copy of the screen while it is used */
	UPROPERTY(Transient)
	TObjectPtr<ULobbyMapScreenWidget> FullScreen;
};
