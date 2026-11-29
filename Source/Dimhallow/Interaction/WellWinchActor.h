// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "WellWinchActor.generated.h"

class ADimhallowCharacter;
class UBoxComponent;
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

	/** Where the rope from the pulley leaves the drum, from the drum's axis */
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

	/** Rope length as drawn on this machine, easing to the replicated one */
	float DrawnLength = -1.0f;

	/** Starts the rope all the way down */
	virtual void BeginPlay() override;

	/** Turns the pulley, drum and crank and lays out the rope pieces for this length */
	void ApplyLength(float Length);
};
