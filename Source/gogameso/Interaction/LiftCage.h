#pragma once

#include "CoreMinimal.h"
#include "LiftCage.generated.h"

class AActor;
class UBoxComponent;
class USceneComponent;

/**
 *  Invisible walls around a lift platform that only block players, closed while the lift carries its riders away
 *  so nobody steps or jumps off mid-ride. Every machine runs them from the lift's replicated clock, so movement
 *  prediction agrees with the server
 */
USTRUCT()
struct FLiftCage
{
	GENERATED_BODY()

	/** Distance from the platform's centre to the inner face of each wall */
	UPROPERTY(EditAnywhere, Category="Lift|Cage", meta = (ClampMin = 50, Units = "cm"))
	float HalfWidth = 198.0f;

	/** How high the walls reach above the platform, more than anyone can jump */
	UPROPERTY(EditAnywhere, Category="Lift|Cage", meta = (ClampMin = 100, Units = "cm"))
	float Height = 400.0f;

	/** Wall thickness */
	UPROPERTY(EditAnywhere, Category="Lift|Cage", meta = (ClampMin = 1, Units = "cm"))
	float Thickness = 20.0f;

	/** Constructor only: makes the four walls on the owner, open */
	void Create(AActor* Owner, USceneComponent* Parent);

	/** Puts the walls around the platform at this transform and opens or closes them */
	void Update(const FTransform& Platform, bool bClosed);

private:

	/** The four walls */
	UPROPERTY()
	TArray<TObjectPtr<UBoxComponent>> Walls;

	/** Whether the walls block right now */
	bool bIsClosed = false;
};
