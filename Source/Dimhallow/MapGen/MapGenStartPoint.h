// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MapGenStartPoint.generated.h"

class UArrowComponent;
class UCapsuleComponent;
class UTextRenderComponent;

/**
 *  Spot inside the start module where one player begins the round. Players spawn at the main map's PlayerStarts
 *  while the map is still generating, then the director moves them onto these points once the map is ready.
 *  The actor location is the floor under the player's feet and the arrow is the facing direction.
 *  Points can be attached to a moving lift later so the players ride it up.
 */
UCLASS()
class DIMHALLOW_API AMapGenStartPoint : public AActor
{
	GENERATED_BODY()

	/** Editor-only outline of a standing player */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCapsuleComponent* Capsule;

	/** Editor-only facing direction */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UArrowComponent* Arrow;

	/** Editor-only label, e.g. "Start 0" */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UTextRenderComponent* Label;

public:

	/** Players take the points in ascending order. Extra players reuse the points from the start */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Start Point", meta = (ClampMin = 0))
	int32 Order = 0;

	/** Constructor */
	AMapGenStartPoint();

protected:

	/** Keeps the label in sync with Order */
	virtual void OnConstruction(const FTransform& Transform) override;
};
