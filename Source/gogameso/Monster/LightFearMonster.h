#pragma once

#include "CoreMinimal.h"
#include "MonsterBase.h"
#include "LightFearMonster.generated.h"

/**
 *  Monster that fears light
 *  Stays out of lit areas while wandering, chases and attacks players it sees,
 *  and runs away from any light that shines on its body, dropping its attack to do so
 */
UCLASS()
class GOGAMESO_API ALightFearMonster : public AMonsterBase
{
	GENERATED_BODY()

protected:

	/** Run speed while fleeing from light */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "cm/s"))
	float FleeSpeed = 550.0f;

	/** How far to run from the light */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "cm"))
	float FleeDistance = 1200.0f;

	/** Min time to stay in the flee state */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "s"))
	float FleeDuration = 3.0f;

	/** How long to keep chasing a player we can no longer see */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sight", meta = (ClampMin = 0, Units = "s"))
	float LoseSightTime = 3.0f;

	/** Player currently being chased */
	TWeakObjectPtr<APawn> ChaseTarget;

	/** World time at which the chase target was last seen */
	float LastSeenTime = 0.0f;

	/** World time at which we started fleeing */
	float FleeStartTime = 0.0f;

protected:

	//~Begin AMonsterBase interface
	virtual void UpdateState() override;
	virtual bool IsWanderPointAllowed(const FVector& Point) const override;
	//~End AMonsterBase interface

	/** Runs away from the passed light origin */
	void FleeFrom(const FVector& LightLocation);
};
