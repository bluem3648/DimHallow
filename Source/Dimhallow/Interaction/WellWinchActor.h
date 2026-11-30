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
class USoundBase;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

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

	/** Treasure sack tied to the bottom end of the hanging rope */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Sack;

	/** Faint glow on the sack so players looking down the well notice it. Monsters don't see it */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UPointLightComponent> SackGlow;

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

	/** Length of one rope piece mesh, which hangs down from its origin */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Winch", meta = (ClampMin = 1, Units = "cm"))
	float RopeSegmentLength = 50.0f;

	/** Items in the sack, laid on the ground beside the crank once the sack is wound all the way up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure")
	TArray<TSubclassOf<AItemBase>> SackLoot;

	/** Where the sack's items are laid out, from the actor. They are laid in rows going along the actor's +Y */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure")
	FVector LootSpot = FVector(0.0f, 170.0f, 30.0f);

	/** Brightness of the sack's glow */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0, Units = "cd"))
	float SackGlowIntensity = 6.0f;

	/** How far the sack's glow reaches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Treasure", meta = (ClampMin = 0, Units = "cm"))
	float SackGlowRadius = 250.0f;

	/** Greatest angle the hanging rope swings out to while the sack hangs on it */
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

	/** Server: the ghost wakes. Whoever turns the crank loses hold of it, the sack falls, and the rope runs out by itself. The crank can't be turned again */
	void ReleaseForGhostOnServer();

	/** Server: a caught player now hangs on the rope at this length. The crank turns again, so the others can wind them up */
	void BeginHangOnServer(float Length);

	/** Server: ties the hanging rope to the ghost's neck, or back down the well with nullptr */
	void SetLeashGhostOnServer(AWellGhost* Ghost);

	/** Where the hanging rope comes off the pulley, in the world */
	FVector GetHangingRopeTopWorld() const { return GetActorTransform().TransformPosition(HangingRopeTop); }

	/** True once the ghost has torn the crank away */
	bool IsLocked() const { return bLocked; }

	/** Server: the sack slips off the rope and falls down the well, gone for good */
	void LoseSackOnServer();

	/** True while the sack still hangs on the rope */
	bool HasSack() const { return bHasSack; }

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

	/** True while the sack hangs on the rope. Server owned */
	UPROPERTY(ReplicatedUsing=OnRep_HasSack)
	bool bHasSack = true;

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

	/** Shows or hides the sack for bHasSack */
	UFUNCTION()
	void OnRep_HasSack();

	/** Plays a creak at the crank on every machine */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastCreak(float Pitch);

	/** Server: creaks now and then while the crank turns, and lets monsters and the well hear it */
	void TickCreak(float DeltaSeconds);

	/** Server: lays the sack's items beside the crank once the sack is up */
	void UnpackSack();

	/** Rope length as drawn on this machine, easing to the replicated one */
	float DrawnLength = -1.0f;

	/** Starts the rope all the way down */
	virtual void BeginPlay() override;

	/** Turns the pulley, drum and crank and lays out the rope pieces for this length */
	void ApplyLength(float Length);
};
