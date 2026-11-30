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

	/** Darkens the edges of the hanging player's own screen. Only switched on where that player's view is shown */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UPostProcessComponent> HangVignette;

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
	float BlackoutDuration = 1.0f;

	/** Lights within this distance of the well flicker, flashlights included */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Reveal", meta = (ClampMin = 0, Units = "cm"))
	float FlickerRadius = 2000.0f;

	/** Brightness left in a flickering light while it is off */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Reveal", meta = (ClampMin = 0, ClampMax = 1))
	float FlickerLow = 0.05f;

	/** Seconds the ghost floats folded over above the well before it straightens up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Reveal", meta = (ClampMin = 0, Units = "s"))
	float AppearDuration = 1.2f;

	/** Seconds the ghost takes to rise out of the well in the flickering light. It is all the way out when the blackout starts, before the red light comes on */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Reveal", meta = (ClampMin = 0, Units = "s"))
	float EmergeTime = 1.6f;

	/** How far below the well's origin the ghost starts rising from */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Reveal", meta = (ClampMin = 0, Units = "cm"))
	float EmergeDepth = 400.0f;

	/** Height above the well's origin the ghost appears at */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Reveal", meta = (Units = "cm"))
	float AppearHeight = 240.0f;

	/** Laugh at the start of the reveal. Placeholder */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> LaughSound;

	/** Pitch of the laugh */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound", meta = (ClampMin = 0.1))
	float LaughPitch = 1.35f;

	/** Choke when the rope yanks the ghost back. Placeholder */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> ChokeSound;

	/** Pitch of the choke */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound", meta = (ClampMin = 0.1))
	float ChokePitch = 1.5f;

	/** Flying speed while chasing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Hunt", meta = (ClampMin = 0, Units = "cm/s"))
	float FlySpeed = 900.0f;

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

	/** Still, upright pose held after straightening up, before the chase */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Animation")
	TObjectPtr<class UAnimSequenceBase> IdleAnimation;

	/** Seconds the ghost holds still, upright, before it gives chase */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Reveal", meta = (ClampMin = 0, Units = "s"))
	float IdleHoldTime = 0.8f;

	/** Loop played while chasing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Animation")
	TObjectPtr<class UAnimSequenceBase> ChaseAnimation;

	/** Pose held while holding the caught player, the dive included */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Animation")
	TObjectPtr<class UAnimSequenceBase> GrabAnimation;

	/** Motion the caught player's body loops while held in the ghost's hands: kicking and trying to prise its arms off */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Animation")
	TObjectPtr<class UAnimSequenceBase> HeldStruggleAnimation;

	/** Seconds the ghost holds its face up to the caught player before diving. Kept short so they are dragged off almost at once, but long enough for their view to settle on the face first */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Catch", meta = (ClampMin = 0, Units = "s"))
	float GrabDuration = 0.2f;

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

	/** Scream when the ghost catches someone. Placeholder */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Ghost|Sound")
	TObjectPtr<USoundBase> JumpscareSound;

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

	/** Plays the scream of the catch on every machine */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastJumpscare();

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

	/** Every machine: gives every chase-flickered light back its brightness */
	void RestoreChaseLights();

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

	/** Where the rope comes off the pulley, in the world */
	FVector GetLeashAnchor() const;
};
