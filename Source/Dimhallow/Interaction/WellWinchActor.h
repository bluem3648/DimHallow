// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "WellWinchActor.generated.h"

class ADimhallowCharacter;
class AItemBase;
class AWellGhost;
class UBoxComponent;
class UPointLightComponent;
class USpotLightComponent;
class USoundBase;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/** Where the well's treasure crate is */
UENUM()
enum class EWellCrateState : uint8
{
	/** Tied to the bottom of the hanging rope */
	Hanging,
	/** Fell down the well when the ghost woke */
	Lost,
	/** Wound up, dropped beside the well and opened */
	Dropped
};

/**
 *  The well's rope gear, placed at the well's origin in the well module.
 *  A rope hangs from the pulley under the roof down into the shaft, and a second rope runs from the pulley to a drum at hand height on the post.
 *  Holding E on the crank winds the drum and pulls the hanging rope up; the pulley, drum and crank turn with it.
 *  The server owns the rope length and replicates it; every machine turns the parts from that length, so they match
 */
UCLASS()
class DIMHALLOW_API AWellWinchActor : public AActor, public IInteractable
{
	GENERATED_BODY()

	/** Root at the well's origin */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Root;

	/** Pulley under the roof, turning about its local Y axis */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Pulley;

	/** Drum and crank on the post, turning about its local X axis */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Crank;

	/** Rope pieces: the hanging rope from the pulley down, then the one run from the drum up to the pulley */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UInstancedStaticMeshComponent> Rope;

	/** Box around the crank that interaction traces stop on */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UBoxComponent> CrankZone;

	/** Treasure crate tied by the ring on its lid to the bottom end of the hanging rope */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Crate;

	/** The crate's lid, turning about its hinge at its origin */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> CrateLid;

	/** Warm light inside the crate. It casts shadows, so while the lid is shut it only leaks out through the gaps between the boards. Monsters don't see it */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UPointLightComponent> CrateGlow;

	/** The crate's light shining up the shaft from where it hangs, out of the well's mouth and onto the roof. Monsters don't see it */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USpotLightComponent> MouthBeam;

	/** Faint rays of the crate's light hanging in the well's mouth */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> MouthRays;

public:

	/** Constructor */
	AWellWinchActor();

	/** Longest the hanging rope gets, from the pulley to just above the bottom of the shaft */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch", meta = (ClampMin = 0, Units = "cm"))
	float MaxRopeLength = 1290.0f;

	/** Shortest the hanging rope gets when wound all the way up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch", meta = (ClampMin = 0, Units = "cm"))
	float MinRopeLength = 40.0f;

	/** How fast the rope comes up while someone turns the crank */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch", meta = (ClampMin = 0, Units = "cm/s"))
	float WindSpeed = 120.0f;

	/** How fast the rope slides back down while nobody turns the crank. 0 keeps it where it was left */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch", meta = (ClampMin = 0, Units = "cm/s"))
	float UnwindSpeed = 0.0f;

	/** Farthest from the crank a player can be and keep turning it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch", meta = (ClampMin = 0, Units = "cm"))
	float CrankReach = 260.0f;

	/** Where the hanging rope leaves the pulley, from the actor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch")
	FVector HangingRopeTop = FVector(0.0f, -34.0f, 310.0f);

	/** Where the rope from the drum meets the pulley, from the actor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch")
	FVector PulleyRopeTop = FVector(0.0f, -34.0f, 330.0f);

	/** Bone at the bottom of the neck of a hanging player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch|Noose")
	FName NooseNeckBone = TEXT("neck_01");

	/** Bone at the top of the neck of a hanging player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch|Noose")
	FName NooseHeadBone = TEXT("head");

	/** How far up the neck the loop sits, from the neck bone (0) to the head bone (1) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch|Noose", meta = (ClampMin = 0, ClampMax = 1))
	float NooseAlongNeck = 0.75f;

	/** The ghost's neck bone, where the noose sits while the ghost is out */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch|Noose")
	FName GhostNooseNeckBone = TEXT("neck");

	/** The ghost's head bone, which sets which way the noose goes round its neck */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch|Noose")
	FName GhostNooseHeadBone = TEXT("Head");

	/** How far from the ghost's neck bone toward its head bone the noose sits */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch|Noose", meta = (ClampMin = 0, ClampMax = 1))
	float GhostNooseAlongNeck = 0.4f;

	/** Radius of the noose round the ghost's neck */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch|Noose", meta = (ClampMin = 1, Units = "cm"))
	float GhostNooseRadius = 6.0f;

	/** Radius of the loop of rope round the neck */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch|Noose", meta = (ClampMin = 1, Units = "cm"))
	float NooseRadius = 7.5f;

	/** Rope pieces the loop round the neck is made of */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch|Noose", meta = (ClampMin = 3))
	int32 NooseSegments = 14;

	/** How far behind the neck the knot sits, where the rope rises from */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch|Noose", meta = (ClampMin = 0, Units = "cm"))
	float NooseKnotBack = 14.0f;

	/** Which way the drum and crank stick out of the post, turned from the well's X axis toward the outside so they clear the post's brace */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch", meta = (Units = "deg"))
	float CrankYaw = 45.0f;

	/** Where the rope from the pulley leaves the drum, from the drum's axis (along the drum is X) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch")
	FVector DrumRopeTop = FVector(18.0f, 0.0f, 10.0f);

	/** Radius the rope turns the pulley at */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch", meta = (ClampMin = 1, Units = "cm"))
	float PulleyRadius = 10.0f;

	/** Radius the rope turns the drum at */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch", meta = (ClampMin = 1, Units = "cm"))
	float DrumRadius = 10.0f;

	/** Fastest the crank and pulley are drawn turning. When the ghost tears the crank away the rope runs out faster than this, but drawn any faster the handle strobes and looks still */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch", meta = (ClampMin = 1, Units = "deg/s"))
	float MaxDrawnSpinSpeed = 1080.0f;

	/** Length of one rope piece mesh, which hangs down from its origin */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch", meta = (ClampMin = 1, Units = "cm"))
	float RopeSegmentLength = 50.0f;

	/** Items the crate's loot is picked from, each one at random */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure")
	TArray<TSubclassOf<AItemBase>> CrateLootPool;

	/** How many items lie in the crate */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0))
	int32 CrateLootCount = 3;

	/** Where the items lie on the crate's floor, from the crate's origin. Extra items reuse these spots from the start */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure")
	TArray<FVector> CrateLootSpots = { FVector(-14.0f, -3.0f, 2.5f), FVector(1.0f, 5.0f, 2.5f), FVector(15.0f, -4.0f, 2.5f) };

	/** Where the rope ties on above the crate's origin: the top of the knot on the lid's ring */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0, Units = "cm"))
	float CrateKnotHeight = 45.5f;

	/** Where the lid's hinge sits, from the crate's origin */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure")
	FVector CrateLidHinge = FVector(0.0f, -21.0f, 30.0f);

	/** Where the crate lands once it is wound all the way up, from the actor. The ground is found below this */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure")
	FVector CrateLandSpot = FVector(215.0f, -30.0f, 0.0f);

	/** The crate lands turned this far at most either way from the well's own facing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0, Units = "deg"))
	float CrateLandYawSpread = 20.0f;

	/** How long the crate flies from the rope to the ground */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0.05, Units = "s"))
	float CrateFlyTime = 0.65f;

	/** How high the crate rises above the straight line on its way to the ground */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0, Units = "cm"))
	float CrateFlyArc = 45.0f;

	/** How far the crate tips over while it flies */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0, Units = "deg"))
	float CrateTumbleAngle = 30.0f;

	/** How long the crate's small hop lasts after it hits the ground */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0.01, Units = "s"))
	float CrateBounceTime = 0.25f;

	/** How high the crate hops after it hits the ground */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0, Units = "cm"))
	float CrateBounceHeight = 7.0f;

	/** Seconds after the crate settles before its lid starts to open */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0, Units = "s"))
	float LidOpenDelay = 0.35f;

	/** How long the lid takes to swing open */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0.05, Units = "s"))
	float LidOpenTime = 0.7f;

	/** How far the lid swings open */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0, ClampMax = 180, Units = "deg"))
	float LidOpenAngle = 105.0f;

	/** Brightness of the light in the crate while the lid is shut */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0, Units = "cd"))
	float CrateGlowIntensity = 2.5f;

	/** Brightness of the light in the crate once the lid is open */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0, Units = "cd"))
	float CrateOpenGlowIntensity = 3.0f;

	/** How far the crate's light reaches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0, Units = "cm"))
	float CrateGlowRadius = 300.0f;

	/** How brightly the inside of the crate glows while the lid is shut, seen through the gaps (material Glow) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0))
	float CrateInsideGlow = 0.15f;

	/** How brightly the inside of the crate glows once the lid is open (material Glow) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0))
	float CrateOpenInsideGlow = 0.25f;

	/** How bright the rays in the well's mouth are while the crate hangs at the bottom. 0 hides them */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0))
	float MouthRayStrength = 0.02f;

	/** How bright the rays get as the crate comes up to the mouth */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0))
	float MouthRayNearStrength = 0.05f;

	/** Light that falls on the roof and the rim from the crate below, whatever its depth */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0, Units = "lux"))
	float MouthBeamBrightness = 1.0f;

	/** Radius the beam has spread to at the well's mouth */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 1, Units = "cm"))
	float MouthBeamRadius = 75.0f;

	/** Height of the well's rim above this actor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (Units = "cm"))
	float MouthHeight = 92.0f;

	/** How long the light takes to die once the ghost comes or the crate is out */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0.05, Units = "s"))
	float MouthGlowFadeTime = 0.8f;

	/** Sound of the crate hitting the ground */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure")
	TObjectPtr<USoundBase> CrateLandSound;

	/** Sound of the lid creaking open */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure")
	TObjectPtr<USoundBase> LidOpenSound;

	/** Pitch of the lid's creak */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0.1))
	float LidOpenPitch = 0.6f;

	/** Greatest angle the hanging rope swings out to while the crate hangs on it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0, Units = "deg"))
	float SwayAngle = 1.2f;

	/** Seconds between the rope's sways, picked at random in this range */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0, Units = "s"))
	FVector2D SwayInterval = FVector2D(4.0f, 10.0f);

	/** How long one sway lasts before the rope hangs still again */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0.1, Units = "s"))
	float SwayDuration = 3.5f;

	/** Sound of the crank creaking. Played at a random pitch */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Creak")
	TObjectPtr<USoundBase> CreakSound;

	/** Old wood creaking laid quietly under each creak of the crank */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Creak")
	TObjectPtr<USoundBase> CreakWoodSound;

	/** Volume of the wood creak under the crank's creak */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Creak", meta = (ClampMin = 0))
	float CreakWoodVolume = 0.35f;

	/** Crank spinning back and rope rushing out when the ghost tears the crank away. Cut short if the rope reaches the bottom sooner */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Creak")
	TObjectPtr<USoundBase> RopeRunSound;

	/** Seconds between creaks while someone turns the crank, picked at random in this range */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Creak", meta = (ClampMin = 0.05, Units = "s"))
	FVector2D CreakInterval = FVector2D(0.6f, 2.2f);

	/** Pitch of a creak, picked at random in this range */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Creak", meta = (ClampMin = 0.1))
	FVector2D CreakPitch = FVector2D(0.55f, 0.85f);

	/** How far a creak carries, for players and monsters alike */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Creak", meta = (ClampMin = 0, Units = "cm"))
	float CreakRadius = 1500.0f;

	/** How fast the rope runs back out by itself once the ghost tears the crank away */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch", meta = (ClampMin = 0, Units = "cm/s"))
	float ReelSpeed = 700.0f;

	/** Server: the ghost wakes. Whoever turns the crank loses hold of it, the crate falls, and the rope runs out by itself. The crank can't be turned again */
	void ReleaseForGhostOnServer();

	/** Server: a caught player now hangs on the rope at this length. The crank turns again, so the others can wind them up */
	void BeginHangOnServer(float Length);

	/** Server: ties the hanging rope to the ghost's neck, or back down the well with nullptr */
	void SetLeashGhostOnServer(AWellGhost* Ghost);

	/** Where the hanging rope comes off the pulley, in the world */
	FVector GetHangingRopeTopWorld() const { return GetActorTransform().TransformPosition(HangingRopeTop); }

	/** True once the ghost has torn the crank away */
	bool IsLocked() const { return bLocked; }

	/** Server: the crate slips off the rope and falls down the well, gone for good */
	void LoseCrateOnServer();

	/** True while the crate still hangs on the rope */
	bool HasCrate() const { return CrateState == EWellCrateState::Hanging; }

	/** Server: starts turning the crank for this player, if they are close enough. Returns whether they now turn it */
	bool StartCrankOnServer(ADimhallowCharacter* Character);

	/** Server: this player lets go of the crank */
	void StopCrankOnServer(ADimhallowCharacter* Character);

	/** Server: sets how far the rope hangs, as when something drags it down */
	void SetRopeLengthOnServer(float Length);

	/** How far the rope hangs below the pulley, as replicated */
	float GetRopeLength() const { return RopeLength; }

	/** The bottom end of the hanging rope in the world, as drawn on this machine */
	FVector GetRopeEnd() const;

	/** Player turning the crank, or nullptr */
	ADimhallowCharacter* GetCranker() const { return Cranker; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual FText GetInteractionText_Implementation() const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	/** How far the rope hangs below the pulley. Server owned */
	UPROPERTY(Replicated)
	float RopeLength = 0.0f;

	/** Player turning the crank. Server owned, replicated so everyone sees the crank go round */
	UPROPERTY(Replicated)
	TObjectPtr<ADimhallowCharacter> Cranker;

	/** Where the crate is. Server owned */
	UPROPERTY(ReplicatedUsing=OnRep_CrateState)
	EWellCrateState CrateState = EWellCrateState::Hanging;

	/** Where the crate comes to rest on the ground, in the world. Server owned, set when it drops */
	UPROPERTY(Replicated)
	FVector_NetQuantize10 CrateLandLocation = FVector::ZeroVector;

	/** Which way the crate faces once it rests on the ground. Server owned */
	UPROPERTY(Replicated)
	float CrateLandYaw = 0.0f;

	/** Server world time the crate left the rope, so every machine plays the drop in step. Server owned */
	UPROPERTY(Replicated)
	double CrateDropTime = 0.0;

	/** Server: the crate's items have been put in it */
	bool bCrateLootSpawned = false;

	/** Every machine: the landing thud has played */
	bool bCrateLandHeard = false;

	/** Every machine: the lid's creak has played */
	bool bLidOpenHeard = false;

	/** Every machine: the drop has played to its end and the crate no longer moves */
	bool bCrateSettled = false;

	/** Material on the inside of the crate, whose Glow is turned up as the lid opens */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CrateInsideMaterial;

	/** The crate's transform hanging at the bottom of the rope, from the actor, for this rope length and sway */
	FTransform GetHangingCrateTransform(float Length, const FQuat& Tilt) const;

	/** Every machine: places the crate, its lid and its glow for the time since it left the rope */
	void TickCrateDrop();

	/** Server: puts the crate's items on its floor */
	void SpawnCrateLoot();

	/** Every machine: lights the well's mouth from the hanging crate, and lets it die once the crate is gone */
	void UpdateMouthGlow(float DeltaSeconds);

	/** How far the glow in the well's mouth is lit on this machine, 0 to 1 */
	float MouthGlowAlpha = 1.0f;

	/** Brightness of the beam at the crate's last depth, kept while it dies */
	float MouthBeamCandela = 0.0f;

	/** Material of the rays, whose Strength follows the crate */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MouthRaysMaterial;

	/** Sets the light and inside glow: 0 shut, 1 fully open */
	void SetCrateGlow(float OpenAmount);

	/** True once the ghost has torn the crank away. Server owned */
	UPROPERTY(Replicated)
	bool bLocked = false;

	/** Ghost whose neck the hanging rope is tied round, or nullptr while it hangs down the well */
	UPROPERTY(Replicated)
	TObjectPtr<AWellGhost> LeashGhost;

	/** Seconds until the next creak while the crank turns. Server only */
	float NextCreak = 0.0f;

	/** Seconds until the rope next starts to sway. Each machine sways it on its own */
	float NextSway = 0.0f;

	/** Seconds into the current sway, or negative while the rope hangs still */
	float SwayTime = -1.0f;

	/** Direction of the current sway, around the up axis */
	float SwayYaw = 0.0f;

	/** Adds the rope loop round the hanging player's neck to Pieces and gives where the rope is tied, from the actor. False when nobody hangs */
	bool PlaceNoose(FVector& OutKnot, TArray<FTransform>& Pieces) const;

	/** Every machine: the rope loop round a neck was drawn last time */
	bool bNooseShown = false;

	/** Shows or hides the crate and turns its collision on once it lies on the ground */
	UFUNCTION()
	void OnRep_CrateState();

	/** Plays a creak at the crank on every machine */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastCreak(float Pitch);

	/** Plays the rope rushing out on every machine */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastRopeRun();

	/** Every machine: the rope rushing out, kept to cut it once the rope stops */
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> RopeRunAudio;

	/** Every machine: world time the rope run started */
	float RopeRunStart = 0.0f;

	/** Server: creaks now and then while the crank turns, and lets monsters and the well hear it */
	void TickCreak(float DeltaSeconds);

	/** Server: the crate is wound all the way up. It slips off the rope and drops beside the well */
	void DropCrateOnServer();

	/** Rope length as drawn on this machine, easing to the replicated one */
	float DrawnLength = -1.0f;

	/** Crank and pulley angles as drawn on this machine. They turn as the rope winds, but no faster than MaxDrawnSpinSpeed */
	float DrawnCrankAngle = 0.0f;
	float DrawnPulleyAngle = 0.0f;

	/** Crank and pulley angles the wound rope asked for last time, to tell how far it turned since */
	float LastCrankTarget = 0.0f;
	float LastPulleyTarget = 0.0f;

	/** Crank and pulley angles have been set from the rope once */
	bool bSpinDrawn = false;

	/** Starts the rope all the way down */
	virtual void BeginPlay() override;

	/** Turns the pulley, drum and crank and lays out the rope pieces for this length */
	void ApplyLength(float Length);
};
