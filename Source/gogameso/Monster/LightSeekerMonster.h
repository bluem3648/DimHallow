#pragma once

#include "CoreMinimal.h"
#include "MonsterBase.h"
#include "LightSeekerMonster.generated.h"

/**
 *  Monster that is drawn to light
 *  Walks towards light sources it can see. When light shines on its body,
 *  it rushes to where the light comes from and attacks there, whether or not a player is present
 */
UCLASS()
class GOGAMESO_API ALightSeekerMonster : public AMonsterBase
{
	GENERATED_BODY()

protected:

	/** Run speed while rushing at a light that is shining on us */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "cm/s"))
	float LitChaseSpeed = 600.0f;

	/** How close to the light's origin we need to get before attacking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "cm"))
	float LightArrivalRadius = 120.0f;

	/** If true, we're rushing at the origin of a light that shone on us */
	bool bRushing = false;

	/** Where the light that shone on us came from */
	FVector RushGoal = FVector::ZeroVector;

protected:

	//~Begin AMonsterBase interface
	virtual void UpdateState() override;
	//~End AMonsterBase interface
};
