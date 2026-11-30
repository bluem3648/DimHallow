// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MapGenAnchorSlot.generated.h"

class UBoxComponent;
class UTextRenderComponent;

/** Size grade of an anchor slot. Matches docs/MAP_GENERATION.md (S 20m / M 40m / L 60m) */
UENUM(BlueprintType)
enum class EMapGenSlotSize : uint8
{
	S,
	M,
	L
};

/**
 *  Fixed location in the map where a hand-made module (Level Instance) can be placed.
 *  The map generator reads these slots, sorted by SlotIndex, and assigns modules from the seed.
 */
UCLASS()
class DIMHALLOW_API AMapGenAnchorSlot : public AActor
{
	GENERATED_BODY()

	/** Editor-only outline of the slot footprint */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UBoxComponent* Footprint;

	/** Editor-only label, e.g. "M-03 *" */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UTextRenderComponent* Label;

public:

	/** Size grade. A module fits a slot only if its grade matches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Slot")
	EMapGenSlotSize SizeGrade = EMapGenSlotSize::S;

	/** Sort key for seeded assignment. Must be unique in the level so the same seed gives the same map */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Slot", meta = (ClampMin = 0))
	int32 SlotIndex = 0;

	/** If true, required modules (escape exit, generators) may be placed here */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Slot")
	bool bCanHostRequired = false;

	/** Constructor */
	AMapGenAnchorSlot();

	/** Half of the slot side length in cm for a size grade */
	UFUNCTION(BlueprintPure, Category="Slot")
	static float GetHalfExtentCm(EMapGenSlotSize Size);

protected:

	/** Keeps the footprint box and label in sync with the slot properties */
	virtual void OnConstruction(const FTransform& Transform) override;
};
