// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GroundCutActor.generated.h"

class UBoxComponent;

/**
 *  Digs the map's terrain away inside a box placed in a module level, for something that reaches below the ground, such as the well shaft.
 *  Only drawing changes (UGroundCutSubsystem): the terrain still collides, so whatever must go through it handles that itself.
 *  Only the box's location, yaw and X/Y extent count. The box is drawn in the editor only
 */
UCLASS()
class DIMHALLOW_API AGroundCutActor : public AActor
{
	GENERATED_BODY()

	/** The rectangle of ground to dig away. Drawn in the editor, no collision */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UBoxComponent* Area;

public:

	/** Constructor */
	AGroundCutActor();

protected:

	/** Digs the ground away under the box */
	virtual void BeginPlay() override;

	/** Puts the ground back */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};
