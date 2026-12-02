// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/SkinnedMeshComponent.h"
#include "GameFramework/Actor.h"
#include "WellGhost.generated.h"

class ADimhallowCharacter;
class AWellWinchActor;
class ULocalLightComponent;
class UPointLightComponent;
class UPostProcessComponent;
class USkeletalMeshComponent;
class USoundBase;

/** What the well's ghost is doing */
UENUM()
enum class EWellGhostPhase : uint8
{
	/** Laugh, lights flickering faster and faster, then a short blackout. The ghost can't be seen yet */
	Reveal,
	/** Floats above the well in the red light for a moment */
	Appear,
	/** Flies after the nearest player, as far as the rope on its neck lets it */
	Hunt,
	/** Has caught a player and holds its face up to theirs */
	Grab,
	/** Flies head first into the well with the player upside down in its arms */
	Dive,
	/** Gone; the player hangs from the rope at the bottom of the well until they are wound up or die */
	Hang,
	/** Flies back over the well and sinks into it, never to come out again */
	Return
};

/**
 *  The ghost of someone hanged with the well's rope. Spawned by AWellHauntActor once the noise near the well wakes it.
 *  It flies straight through anything, but the rope round its neck still runs over the well's pulley, so it can only go
 *  LeashLength from there; pulling past that yanks it back with a choke.
 *  The server moves it and replicates where it is; every machine runs the reveal's flicker and blackout from the replicated phase start
 */
UCLASS()
class DIMHALLOW_API AWellGhost : public AActor
{
	GENERATED_BODY()

	/** Root at the ghost's face, which is where a caught player's view is turned to */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Root;

	/** The ghost's body, chest at the root */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USkeletalMeshComponent> Mesh;

	/** Red light down in the well, lit when the ghost appears */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UPointLightComponent> WellLight;

	/** Light in front of the ghost's face while it holds a player, so they see the face in the dark. Only lit where that player's view is shown */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UPointLightComponent> FaceLight;

	/** Blobs of black water pouring from the screaming mouth, moved by code on every machine */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<class UInstancedStaticMeshComponent> VomitBlobs;

	/** Black drops stuck to the caught player's own screen; fixed to their camera, only filled where their view is shown */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<class UInstancedStaticMeshComponent> ScreenDrops;

	/** Darkens the edges of the hanging player's own screen. Only switched on where that player's view is shown */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UPostProcessComponent> HangVignette;

	/** Electric crackle while the lights flicker during the reveal. Cut dead at the blackout */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<class UAudioComponent> FlickerAudio;

	/** Chase music with the softer heartbeat, heard while the ghost is further off. Not placed in the world */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<class UAudioComponent> ChaseSoftAudio;

	/** The same chase music with the pounding heartbeat, faded in as the ghost closes in. Plays in step with the soft one */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<class UAudioComponent> ChaseHeavyAudio;

	/** Hollow underwater echo around the player hanging at the bottom of the well */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<class UAudioComponent> HangEchoAudio;

public:

	/** Constructor */
	AWellGhost();

	/** Seconds the lights flicker before the blackout. They flicker faster and faster */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Reveal", meta = (ClampMin = 0.1, Units = "s"))
	float FlickerDuration = 4.0f;

	/** How far through the flicker the crank is torn out of the player's hands and the rope starts to run out */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Reveal", meta = (ClampMin = 0, ClampMax = 1))
	float ReleaseAtFraction = 0.5f;

	/** Seconds of darkness after the flicker */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Reveal", meta = (ClampMin = 0, Units = "s"))
	float BlackoutDuration = 0.5f;

	/** Lights within this distance of the well flicker, flashlights included */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Reveal", meta = (ClampMin = 0, Units = "cm"))
	float FlickerRadius = 2000.0f;

	/** Brightness left in a flickering light while it is off */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Reveal", meta = (ClampMin = 0, ClampMax = 1))
	float FlickerLow = 0.05f;

	/** Seconds the ghost floats folded over above the well before it straightens up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Reveal", meta = (ClampMin = 0, Units = "s"))
	float AppearDuration = 0.25f;

	/** Seconds the ghost takes to rise out of the well in the flickering light. It is all the way out when the blackout starts, before the red light comes on */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Reveal", meta = (ClampMin = 0, Units = "s"))
	float EmergeTime = 0.6f;

	/** How far below the well's origin the ghost starts rising from */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Reveal", meta = (ClampMin = 0, Units = "cm"))
	float EmergeDepth = 400.0f;

	/** Height above the well's origin the ghost appears at */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Reveal", meta = (Units = "cm"))
	float AppearHeight = 240.0f;

	/** Woman crying at the start of the reveal */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> LaughSound;

	/** Pitch of the laugh */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound", meta = (ClampMin = 0.1))
	float LaughPitch = 1.0f;

	/** Short choke when the rope yanks the ghost back */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> ChokeSound;

	/** Pitch of the choke */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound", meta = (ClampMin = 0.1))
	float ChokePitch = 1.3f;

	/** Switch click of a lit flashlight going out or coming back while the ghost flickers the lights */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> FlashlightClickSound;

	/** Shortest gap between two clicks of the same flashlight, so the fast flicker doesn't rattle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound", meta = (ClampMin = 0, Units = "s"))
	float FlashlightClickMinInterval = 0.12f;

	/** Volume of the flashlight click */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound", meta = (ClampMin = 0))
	float FlashlightClickVolume = 1.0f;

	/** Flying speed while chasing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hunt", meta = (ClampMin = 0, Units = "cm/s"))
	float FlySpeed = 1300.0f;

	/** Distance from the pulley the rope lets the ghost's neck go */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hunt", meta = (ClampMin = 0, Units = "cm"))
	float LeashLength = 1800.0f;

	/** How far the rope yanks the ghost back when it pulls past the end */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hunt", meta = (ClampMin = 0, Units = "cm"))
	float ChokeYank = 150.0f;

	/** Seconds the ghost hangs choking after a yank */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hunt", meta = (ClampMin = 0, Units = "s"))
	float ChokeDuration = 0.9f;

	/** Least seconds between two chokes. In between, the ghost strains at the end of the rope */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hunt", meta = (ClampMin = 0, Units = "s"))
	float ChokeCooldown = 2.5f;

	/** While chasing and grabbing, lights (flashlights included) within this distance of the ghost flicker. Farther away they are fine again */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hunt", meta = (ClampMin = 0, Units = "cm"))
	float ChaseFlickerRadius = 1200.0f;

	/** Seconds each on/off step of the chase flicker lasts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hunt", meta = (ClampMin = 0.01, Units = "s"))
	float ChaseFlickerInterval = 0.08f;

	/** Chance a light is off during a step, at the edge of ChaseFlickerRadius */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hunt", meta = (ClampMin = 0, ClampMax = 1))
	float ChaseFlickerChanceFar = 0.15f;

	/** Chance a light is off during a step, right at the ghost */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hunt", meta = (ClampMin = 0, ClampMax = 1))
	float ChaseFlickerChanceNear = 0.6f;

	/** Distance from a player's chest at which the ghost catches them */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hunt", meta = (ClampMin = 0, Units = "cm"))
	float CatchRadius = 90.0f;

	/** Height above a player's origin the ghost's face flies at */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hunt", meta = (Units = "cm"))
	float ChaseHeight = 80.0f;

	/** The ghost goes back into the well once nobody has been within this distance of it for LeaveTime */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hunt", meta = (ClampMin = 0, Units = "cm"))
	float LeaveRadius = 2100.0f;

	/** Seconds with nobody near the well before the ghost goes back */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hunt", meta = (ClampMin = 0, Units = "s"))
	float LeaveTime = 30.0f;

	/** Pose held while floating above the well, and while going back into it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Animation")
	TObjectPtr<class UAnimSequenceBase> AppearAnimation;

	/** Straightening up from the folded pose into the still one, after AppearDuration */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Animation")
	TObjectPtr<class UAnimSequenceBase> RiseAnimation;

	/** How much faster than recorded the ghost straightens up and lifts its head */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Animation", meta = (ClampMin = 0.1))
	float RisePlayRate = 3.0f;

	/** Still, upright pose held after straightening up, before the chase */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Animation")
	TObjectPtr<class UAnimSequenceBase> IdleAnimation;

	/** Seconds the ghost holds still, upright, before it gives chase */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Reveal", meta = (ClampMin = 0, Units = "s"))
	float IdleHoldTime = 0.15f;

	/** How far the mouth gapes while rising out of the well and straightening up (MouthOpen morph target, 0..1) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Face", meta = (ClampMin = 0, ClampMax = 1))
	float MouthOpenReveal = 1.0f;

	/** How far the mouth stays open while it holds still, before the chase */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Face", meta = (ClampMin = 0, ClampMax = 1))
	float MouthOpenIdle = 0.25f;

	/** How far the mouth hangs open while chasing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Face", meta = (ClampMin = 0, ClampMax = 1))
	float MouthOpenChase = 0.6f;

	/** How far the mouth gapes while holding a player in front of its face */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Face", meta = (ClampMin = 0, ClampMax = 1))
	float MouthOpenGrab = 1.0f;

	/** How much the open mouth trembles while chasing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Face", meta = (ClampMin = 0, ClampMax = 1))
	float MouthTremble = 0.15f;

	/** How quickly the mouth follows to the wanted opening */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Face", meta = (ClampMin = 0))
	float MouthSpeed = 10.0f;

	/** Angle off the face at which the eyes are rolled all the way to the side of their sockets */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Face", meta = (ClampMin = 1, ClampMax = 90, Units = "deg"))
	float EyeMaxAngle = 35.0f;

	/** How quickly the eyes turn to the player they watch */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Face", meta = (ClampMin = 0))
	float EyeTrackSpeed = 12.0f;

	/** Eyes follow the nearest player within this distance; the held player while it holds one */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Face", meta = (ClampMin = 0, Units = "cm"))
	float EyeWatchRadius = 3000.0f;

	/** Loop played while chasing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Animation")
	TObjectPtr<class UAnimSequenceBase> ChaseAnimation;

	/** Pose held while holding the caught player, the dive included */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Animation")
	TObjectPtr<class UAnimSequenceBase> GrabAnimation;

	/** Motion the caught player's body loops while held in the ghost's hands: kicking and trying to prise its arms off */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Animation")
	TObjectPtr<class UAnimSequenceBase> HeldStruggleAnimation;

	/** Seconds the ghost just stares at the caught player, mouth shut and face blank, before its head starts to turn and it sets off for the well */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0, Units = "s"))
	float GrabStareTime = 0.35f;

	/** Seconds the head takes to roll over sideways, twitching, while it flies off; then it screams */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0, Units = "s"))
	float GrabTiltTime = 0.45f;

	/** How far the head rolls over sideways while holding a player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = -180, ClampMax = 180, Units = "deg"))
	float HeadTiltAngle = 30.0f;

	/** Size of the sudden jerks laid over the head roll */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0, Units = "deg"))
	float HeadTwitchAngle = 5.0f;

	/** How many times a second the head jerks to a new angle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0))
	float HeadTwitchRate = 13.0f;

	/** How quickly the head rolls back upright once the hold is over */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0))
	float HeadRecoverSpeed = 6.0f;

	/** How quickly the mouth tears open at the scream */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0))
	float MouthSnapSpeed = 40.0f;

	/** Seconds the blood tears take to run all the way down once the ghost has caught someone */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0.01, Units = "s"))
	float TearsFlowTime = 1.6f;

	/** Brightness of the blue light under the ghost's chin once it screams. Kept low enough that the pale face stays blue instead of washing out white */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0, Units = "cd"))
	float FaceLightIntensity = 3.0f;

	/** Brightness of the white flashes that strobe with the blue once it screams */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0, Units = "cd"))
	float FaceLightFlashIntensity = 6.0f;

	/** Brightness of the light under the ghost's chin while it only stares, barely enough to make out the face */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0, Units = "cd"))
	float FaceLightStareIntensity = 0.7f;

	/** Colour of the light on the ghost's face: a cold blue */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch")
	FLinearColor FaceLightColor = FLinearColor(0.25f, 0.55f, 1.0f);

	/** Colour of the flashes that strobe with the blue once it screams */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch")
	FLinearColor FaceLightFlashColor = FLinearColor(1.0f, 1.0f, 1.0f);

	/** How many times a second the light may jump between blue and white once it screams; the jumps are uneven */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0))
	float FaceLightStrobeRate = 14.0f;

	/** Share of the strobe steps that flash white; the rest stay blue */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0, ClampMax = 1))
	float FaceLightFlashShare = 0.4f;

	/** Reach of the light on the ghost's face */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0, Units = "cm"))
	float FaceLightRadius = 120.0f;

	/** How far in front of the ghost's head bone the face light sits, so it is in front of the chin */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (Units = "cm"))
	float FaceLightForward = 30.0f;

	/** How far below the ghost's head bone the face light sits, so it lights the face from under the chin */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (Units = "cm"))
	float FaceLightBelow = 20.0f;

	/** How far above the mouth the caught player's view is aimed, so the whole face stays in view while the head rolls */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (Units = "cm"))
	float ViewAimAboveMouth = 5.0f;

	/** Where the mouth is from the head bone: X along the face, Y up the head */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Vomit", meta = (Units = "cm"))
	FVector2D MouthOffset = FVector2D(12.0f, 5.5f);

	/** Seconds the black water pours from the mouth after the scream, the dive included */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Vomit", meta = (ClampMin = 0, Units = "s"))
	float VomitPourTime = 0.8f;

	/** Blobs of black water poured out of the mouth each second while it screams */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Vomit", meta = (ClampMin = 0))
	float VomitRate = 50.0f;

	/** Speed the black water leaves the mouth at */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Vomit", meta = (ClampMin = 0, Units = "cm/s"))
	float VomitSpeed = 90.0f;

	/** How widely the blobs scatter from the line out of the mouth, 0 is a straight stream */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Vomit", meta = (ClampMin = 0, ClampMax = 1))
	float VomitSpread = 0.3f;

	/** Size of a blob of black water */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Vomit", meta = (ClampMin = 0, Units = "cm"))
	float VomitSize = 1.1f;

	/** Seconds a blob lasts before it is gone */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Vomit", meta = (ClampMin = 0.05, Units = "s"))
	float VomitLife = 0.8f;

	/** Splatters of blood that hit the caught player's own screen at the scream */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Vomit", meta = (ClampMin = 0, ClampMax = 40))
	int32 ScreenDropCount = 5;

	/** How far in front of the caught player's eyes the splatters sit; must be past the camera's near clip */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Vomit", meta = (ClampMin = 10, Units = "cm"))
	float ScreenDropDistance = 14.0f;

	/** Width of the largest splatter, flecks included, at that distance */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Vomit", meta = (ClampMin = 0, Units = "cm"))
	float ScreenDropSize = 11.0f;

	/** How fast the splatters creep down the screen */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Vomit", meta = (ClampMin = 0, Units = "cm/s"))
	float ScreenDropSlide = 0.35f;

	/** Seconds over which the splatters land one after another */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Vomit", meta = (ClampMin = 0, Units = "s"))
	float ScreenDropSpread = 0.15f;

	/** Flat card a splatter is drawn on */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Vomit")
	TObjectPtr<class UStaticMesh> ScreenBloodMesh;

	/** See-through blood splatters, four to an atlas; each card's custom data picks one */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Vomit")
	TObjectPtr<class UMaterialInterface> ScreenBloodMaterial;

	/** Shape of a blob of black water */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Vomit")
	TObjectPtr<class UStaticMesh> VomitMesh;

	/** Glossy black of the water */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Vomit")
	TObjectPtr<class UMaterialInterface> VomitMaterial;

	/** How much nearer the ghost's face the caught player is held than its hands alone would put them */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0, Units = "cm"))
	float FaceCloseIn = 10.0f;

	/** Seconds the caught player takes to be pulled from where they stood into the ghost's hands. 0 puts them there at once */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0, Units = "s"))
	float GrabPullTime = 0.0f;

	/** How far back the held player is tipped, away from the ghost */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float GrabLeanBack = 25.0f;

	/** How far in front of its wrists the ghost's palms close */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (Units = "cm"))
	float PalmReach = 6.0f;

	/** How far below the top of the player's upper arms the ghost's hands close */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (Units = "cm"))
	float GripDrop = 7.0f;

	/** Speed of the dive into the well */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 1, Units = "cm/s"))
	float DiveSpeed = 900.0f;

	/** Height above the well's origin the dive goes over before turning straight down */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (Units = "cm"))
	float DiveRise = 400.0f;

	/** How far the dive takes the ghost below the depth the player will hang at, so the player it holds gets there */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0, Units = "cm"))
	float VictimTrail = 110.0f;

	/** Once the caught player's eyes are this far below the top of the well during the dive, they look down at the bottom */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (Units = "cm"))
	float LookDownDepth = 0.0f;

	/** The caught player's screen goes black once their middle is this far below the well's origin */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (Units = "cm"))
	float BlackoutDepth = 650.0f;

	/** Scream when the held ghost tears its mouth open in the caught player's face */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> JumpscareSound;

	/** How far the ghost's own sounds carry. Its chase music is heard by distance instead */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound", meta = (ClampMin = 0, Units = "cm"))
	float GhostSoundRadius = 3000.0f;

	/** Electric crackle looped while the lights flicker during the reveal */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> FlickerSound;

	/** Volume of the flicker crackle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound", meta = (ClampMin = 0))
	float FlickerVolume = 0.8f;

	/** Eerie swell as the ghost rises out of the well */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> EmergeSound;

	/** Chase music with a softer heartbeat, looped while the ghost hunts and the player is not yet close to it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> ChaseSoftSound;

	/** The same chase music with a pounding heartbeat, which takes over as the ghost closes in. Must be as long as the soft one */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> ChaseHeavySound;

	/** Volume of the chase music */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound", meta = (ClampMin = 0))
	float ChaseVolume = 0.8f;

	/** Ghost this close or closer: only the pounding heartbeat is heard */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound", meta = (ClampMin = 0, Units = "cm"))
	float ChaseHeavyDistance = 500.0f;

	/** Ghost this far or further: only the softer heartbeat is heard */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound", meta = (ClampMin = 0, Units = "cm"))
	float ChaseSoftDistance = 1500.0f;

	/** The chase music fades out over this last stretch before GhostSoundRadius */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound", meta = (ClampMin = 0, Units = "cm"))
	float ChaseFadeDistance = 800.0f;

	/** Seconds the chase music takes to fade in when the hunt starts and out when it ends */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound", meta = (ClampMin = 0, Units = "s"))
	float ChaseFadeTime = 1.0f;

	/** Breath in the caught player's face as the ghost stares at them, before the scream */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> StareSound;

	/** Wet splatter as the black water pours from the mouth */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> VomitSound;

	/** Plunge as the ghost goes into the well with the player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> DiveSound;

	/** The hanging player choking on the rope, now and then */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> HangChokeSound;

	/** Seconds between the hanging player's chokes, picked at random in this range */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound", meta = (ClampMin = 0.1, Units = "s"))
	FVector2D HangChokeInterval = FVector2D(4.0f, 8.0f);

	/** Hollow underwater echo looped around the hanging player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> HangEchoSound;

	/** Volume of the hanging echo */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound", meta = (ClampMin = 0))
	float HangEchoVolume = 0.7f;

	/** How far the hanging echo carries; the hanging player is right in it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound", meta = (ClampMin = 0, Units = "cm"))
	float HangEchoRadius = 1500.0f;

	/** Wood creaking at the pulley under the hanging player's weight, now and then */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> HangCreakSound;

	/** Seconds between the pulley's creaks while someone hangs, picked at random in this range */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound", meta = (ClampMin = 0.1, Units = "s"))
	FVector2D HangCreakInterval = FVector2D(3.0f, 7.0f);

	/** Gasping of a player wound up alive */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> RescueSound;

	/** Ghostly breath as the ghost flies back to the well */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> ReturnBreathSound;

	/** Bubbles as the ghost sinks back into the water */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> ReturnBubbleSound;

	/** Motion the caught player's body loops while carried down and while hanging: kicking and struggling */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hang")
	TObjectPtr<class UAnimSequenceBase> StruggleAnimation;

	/** Length of rope the player hangs on, from the pulley to the top of their head */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hang", meta = (ClampMin = 0, Units = "cm"))
	float HangRopeLength = 1100.0f;

	/** Distance from the rope's end down to the hanging player's middle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hang", meta = (Units = "cm"))
	float HangHeadOffset = 95.0f;

	/** Seconds a hanging player lives. Past this they die for good */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hang", meta = (ClampMin = 0, Units = "s"))
	float HangTime = 30.0f;

	/** Seconds of black after being hung before the player's eyes open */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hang", meta = (ClampMin = 0, Units = "s"))
	float HangDarkTime = 1.5f;

	/** Seconds the eyes take to open */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hang", meta = (ClampMin = 0, Units = "s"))
	float WakeFadeTime = 2.0f;

	/** Edge darkness when the eyes open, rising to VignetteEnd as the hanging time runs out */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hang", meta = (ClampMin = 0))
	float VignetteStart = 0.5f;

	/** Edge darkness when the hanging time runs out */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hang", meta = (ClampMin = 0))
	float VignetteEnd = 2.5f;

	/** The player is saved once the rope is wound up to this length */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hang", meta = (ClampMin = 0, Units = "cm"))
	float RescueRopeLength = 160.0f;

	/** Where a saved player is laid down, from the rope gear. Downed, needing a medkit */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hang")
	FVector RescueSpot = FVector(0.0f, 190.0f, 0.0f);

	/** Speed going back into the well */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Return", meta = (ClampMin = 1, Units = "cm/s"))
	float ReturnSpeed = 500.0f;

	/** Depth below the well's origin the ghost sinks to before it is gone */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Return", meta = (ClampMin = 0, Units = "cm"))
	float SinkDepth = 600.0f;

	/** Server, before BeginPlay: the well this ghost belongs to */
	void InitWell(AWellWinchActor* InWinch, const FVector& InWellOrigin);

	/** Where the rope is tied round the ghost's neck, in the world */
	FVector GetNeckLocation() const;

	/** Current phase */
	EWellGhostPhase GetPhase() const { return Phase; }

	/** Where the caught player looks from Eyes: at the ghost's face, turned with it so the face stays upright, and down at the bottom once inside the well */
	FRotator GetVictimView(const FVector& Eyes) const;

	/** The ghost's own body, which wears the rope's noose while it is out */
	USkeletalMeshComponent* GetBodyMesh() const { return Mesh; }

	/** Body of the player hanging from the rope by the neck, or null when nobody hangs */
	USkeletalMeshComponent* GetHangedBody() const;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	/** Current phase. Server owned */
	UPROPERTY(ReplicatedUsing=OnRep_Phase)
	EWellGhostPhase Phase = EWellGhostPhase::Reveal;

	/** Server world time the reveal started, so every machine flickers in step */
	UPROPERTY(Replicated)
	float RevealStartTime = 0.0f;

	/** Where the server has the ghost. Other machines ease toward it */
	UPROPERTY(Replicated)
	FVector_NetQuantize ServerLocation;

	/** Which way the server has the ghost turned. Head first while diving */
	UPROPERTY(Replicated)
	FRotator ServerRotation = FRotator::ZeroRotator;

	/** Player the ghost caught, held until they are saved or die */
	UPROPERTY(Replicated)
	TObjectPtr<ADimhallowCharacter> Victim;

	/** Server world time the caught player was hung */
	UPROPERTY(Replicated)
	float HangStartTime = 0.0f;

	/** The well's rope gear */
	UPROPERTY(Replicated)
	TObjectPtr<AWellWinchActor> Winch;

	/** The well's origin on the ground */
	UPROPERTY(Replicated)
	FVector_NetQuantize WellOrigin;

	/** Server: world time the current phase started */
	float PhaseStartTime = 0.0f;

	/** Server: the crank has been torn away */
	bool bReleased = false;

	/** Server: seconds nobody has been near the well */
	float LonelyTime = 0.0f;

	/** Server: world time the current choke ends */
	float ChokeEndTime = -1.0f;

	/** Server: world time the next choke may start */
	float NextChokeTime = 0.0f;

	/** Server: player being chased */
	UPROPERTY(Transient)
	TObjectPtr<ADimhallowCharacter> Target;

	/** Server: on the way down into the well, past the point above it */
	bool bSinking = false;

	/** Every machine: the laugh has played */
	bool bLaughed = false;

	/** Every machine: lights near the well and their own brightness, kept while the reveal plays with them */
	TArray<TPair<TWeakObjectPtr<ULocalLightComponent>, float>> FlickerLights;

	/** A light the chase is flickering */
	struct FChaseLight
	{
		/** The light */
		TWeakObjectPtr<ULocalLightComponent> Light;

		/** Its own brightness, given back once it is out of range */
		float Base = 0.0f;

		/** Brightness the flicker last set. Anything else means its owner changed it, which becomes the new Base */
		float Applied = 0.0f;
	};

	/** Every machine: lights near the chasing ghost */
	TArray<FChaseLight> ChaseLights;

	/** A flickered flashlight's switch state, for its click */
	struct FFlashlightClick
	{
		/** The flicker has it dark now */
		bool bDark = false;

		/** World time it last clicked */
		float LastClickTime = -100.0f;
	};

	/** Every machine: flashlights the reveal or the chase is flickering */
	TMap<TWeakObjectPtr<ULocalLightComponent>, FFlashlightClick> FlashlightClicks;

	/** Every machine: world time to look for lights near the ghost again */
	float NextChaseGatherTime = 0.0f;

	/** Every machine: lights have been gathered for the reveal */
	bool bLightsGathered = false;

	/** Every machine: lights have been given back their brightness */
	bool bLightsRestored = false;

	/** Every machine: the screen is faded out for the blackout */
	bool bScreenDark = false;

	/** Every machine: the ghost has started rising out of the well and is shown, before the red light */
	bool bEmerging = false;

	/** Where the ghost is during the reveal: deep in the well, then rising out of it up to AppearHeight */
	FVector GetEmergeLocation(float RevealTime) const;

	/** Server: where the ghost holds its face up to the caught player */
	FVector GrabSpot = FVector::ZeroVector;

	/** Every machine: the caught player's screen has gone black */
	bool bVictimDark = false;

	/** Every machine: the hanging player's eyes have opened */
	bool bVictimWoke = false;

	/** Every machine: the caught player's body is looping StruggleAnimation */
	bool bVictimStruggling = false;

	/** Every machine: the caught player's first person body loops the held struggle too, so their eyes follow their body in the ghost's hands */
	bool bVictimViewPosed = false;

	/** Every machine: hands the caught player's first person body back to its own animation */
	void StopVictimViewPose();

	/** Every machine: local world time the caught player started being pulled into the ghost's hands, below zero before */
	float HoldStartTime = -1.0f;

	/** Every machine: where the caught player was when the pull started */
	FTransform HoldFrom;

	/** Every machine: local world time the appear phase started */
	float AppearLocalStart = 0.0f;

	/** Every machine: the ghost is hidden from the caught player's own screen while they look down the well past it */
	bool bHiddenFromVictim = false;

	/** Every machine: shows the ghost on the caught player's own screen again */
	void ShowToVictim();

	/** Seconds the straightening up takes */
	float GetRiseTime() const;

	/** Every machine: animation the ghost's body is playing */
	UPROPERTY(Transient)
	TObjectPtr<class UAnimSequenceBase> PlayingAnimation;

	/** Every machine: how far the mouth is open now */
	float MouthWeight = 0.0f;

	/** Every machine: where the eyes look now, X to the ghost's left and Y up, each -1..1 */
	FVector2D EyeWeight = FVector2D::ZeroVector;

	/** Every machine: local world time the grab phase started */
	float GrabLocalStart = 0.0f;

	/** Every machine: the scream of this hold has started */
	bool bScreamed = false;

	/** Every machine: local world time of this hold's scream */
	float ScreamLocalStart = 0.0f;

	/** Every machine: seconds since this hold's scream, below zero before it */
	float GetSinceScream() const { return bScreamed ? GetWorld()->GetTimeSeconds() - ScreamLocalStart : -1.0f; }

	/** Every machine: how far the irises have shrunk to pinpoints, 0..1 */
	float PinpointWeight = 0.0f;

	/** Every machine: how far the blood tears have run, 0..1 */
	float TearsWeight = 0.0f;

	/** Every machine: how far the head is rolled over now */
	float HeadRollNow = 0.0f;

	/** Seconds into the hold at which the ghost screams */
	float GetScreamTime() const { return GrabStareTime + GrabTiltTime; }

	/** Every machine: seconds since the hold started, the dive included; below zero when not holding */
	float GetHoldTime() const;

	/** One blob of black water in flight */
	struct FVomitBlob
	{
		FVector Location;
		FVector Velocity;
		float Age = 0.0f;
		float Size = 1.0f;
	};

	/** Every machine: blobs of black water in flight */
	TArray<FVomitBlob> Blobs;

	/** Every machine: blobs owed to the stream but not yet poured */
	float BlobDebt = 0.0f;

	/** One blood splatter on the caught player's screen */
	struct FScreenSplat
	{
		/** Where on the screen, in the camera's frame: X right, Y up */
		FVector2D Where = FVector2D::ZeroVector;
		float Size = 1.0f;
		/** Seconds after the scream it lands */
		float Delay = 0.0f;
		/** Which quarter of the atlas */
		int32 Cell = 0;
		/** Mirrored left to right */
		bool bFlip = false;
	};

	/** Every machine: splatters on the caught player's screen */
	TArray<FScreenSplat> Drops;

	/** Every machine: opens the mouth for the current phase, turns the eyes to the watched player and rolls the head during a hold */
	void TickFace(float DeltaSeconds);

	/** Every machine: pours black water from the screaming mouth and keeps the drops on the caught player's screen */
	void TickVomit(float DeltaSeconds);

	/** Every machine: takes the drops off the caught player's screen */
	void ClearScreenDrops();

	/** A point on the face now, in the world: the mouth raised by ExtraUp along the head. Turns with the head */
	FVector GetFacePoint(float ExtraUp = 0.0f) const;

	/** Every machine: plays the ghost's animation for the current phase */
	void UpdateGhostAnimation();

	/** Every machine: puts the caught player's upper arms in the ghost's hands, tipped back and facing it */
	void HoldVictim();

	/** How the victim's body ticked its pose before the struggle, put back afterwards */
	EVisibilityBasedAnimTickOption VictimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;

	/** Every machine: hands the caught player's body back to its own animation, unless being downed or dead has taken it over */
	void StopVictimStruggle();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Hides the ghost while it is still being revealed */
	UFUNCTION()
	void OnRep_Phase();

	/** Plays the choke on every machine */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastChoke();

	/** Plays the rescued player's gasping on every machine */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastRescued(FVector_NetQuantize Location);

	/** Every machine: one of the ghost's sounds here, fading out by GhostSoundRadius */
	void PlayGhostSound(USoundBase* Sound, const FVector& Location, float Volume = 1.0f, float Pitch = 1.0f);

	/** Every machine: chase music, the hanging player's sounds and the ghost's one-off sounds that follow where it is */
	void TickSounds(float DeltaSeconds);

	/** Every machine: one-off sounds when the phase changes */
	void PlayPhaseSounds();

	/** Server: moves to a new phase */
	void SetPhase(EWellGhostPhase NewPhase);

	/** Server time now, the same on every machine */
	float GetServerTime() const;

	/** Every machine: laugh, flicker and blackout */
	void TickReveal();

	/** Every machine: gives every flickered light back its brightness and lifts the blackout */
	void RestoreLights();

	/** Every machine: flickers lights near the ghost while it chases or grabs, and gives back the ones it left behind */
	void TickChaseFlicker();

	/** Every machine: lights the ghost's face for the caught player while it holds them, until their screen goes dark */
	void TickFaceLight();

	/** Every machine: gives every chase-flickered light back its brightness */
	void RestoreChaseLights();

	/** Every machine: plays a lit flashlight's switch click when the flicker turns it dark or back on */
	void ClickFlashlight(ULocalLightComponent* Light, bool bDark);

	/** Server: runs the current phase */
	void TickServer(float DeltaSeconds);

	/** Server: chases the nearest player and keeps to the rope */
	void TickHunt(float DeltaSeconds);

	/** Server: the ghost reached a player and grabs them */
	void Catch(ADimhallowCharacter* Caught);

	/** Server: carries the player over the well and straight down it */
	void TickDive(float DeltaSeconds);

	/** Server: watches the hanging player until they are wound up or their time runs out */
	void TickHang();

	/** Server: lets go of the caught player, if still held, and leaves for good */
	void FinishCatch();

	/** Every machine: keeps the caught player's body in the ghost's arms or on the rope, and runs their own screen's blackout and edge darkness */
	void TickVictim();

	/** Every machine: lifts the blackout and edge darkness from the caught player's screen */
	void ClearVictimScreen();

	/** Server: puts the ghost here and tells the other machines */
	void MoveGhostTo(const FVector& Location, const FRotator& Rotation);

	/** Every machine: fall-off shared by the ghost's sounds, made on first use */
	UPROPERTY(Transient)
	TObjectPtr<class USoundAttenuation> GhostAttenuation;

	/** Every machine: phase the phase sounds were last played for */
	EWellGhostPhase SoundPhase = EWellGhostPhase::Reveal;

	/** Every machine: the flicker crackle was started for the reveal */
	bool bFlickerStarted = false;

	/** Every machine: the rising swell, the vomit splatter, the plunge and the bubbles have played */
	bool bEmergeHeard = false;
	bool bVomitHeard = false;
	bool bDiveHeard = false;
	bool bBubblesHeard = false;

	/** Every machine: how far the chase music has faded in, 0 to 1 */
	float ChaseLevel = 0.0f;

	/** Every machine: world time of the hanging player's next choke and the pulley's next creak */
	float NextHangChoke = 0.0f;
	float NextHangCreak = 0.0f;

	/** Where the rope comes off the pulley, in the world */
	FVector GetLeashAnchor() const;
};
