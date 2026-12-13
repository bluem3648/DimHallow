#pragma once

#include "CoreMinimal.h"
#include "MonsterBase.h"
#include "LightFearMonster.generated.h"

/**
 *  Monster that fears light
 *  Stays out of lit areas while wandering, chases and attacks the first player it sees until it loses them,
 *  and runs away from any light that shines on its body, dropping its attack to do so
 */
UCLASS()
class DIMHALLOW_API ALightFearMonster : public AMonsterBase
{
	GENERATED_BODY()

public:

	/** Same body, moves and execution as the light seeker, painted black with MI_LightFear */
	ALightFearMonster();

protected:

	/** Run speed while fleeing from light */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "cm/s"))
	float FleeSpeed = 750.0f;

	/** How far to run from the light */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "cm"))
	float FleeDistance = 7000.0f;

	/** Min time to stay in the flee state */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "s"))
	float FleeDuration = 12.0f;

	/** Longest it keeps running to get FleeDistance away from where the light shone, before giving up */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "s"))
	float FleeMaxDuration = 45.0f;

	/** How long to keep chasing a player we can no longer see */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sight", meta = (ClampMin = 0, Units = "s"))
	float LoseSightTime = 3.0f;

	/** When a player came into sight, and when we last saw them */
	struct FSeenPlayer
	{
		float FirstSeenTime = 0.0f;
		float LastSeenTime = 0.0f;
	};

	/** Player currently being chased. Kept until we lose them, even if other players are closer */
	TWeakObjectPtr<APawn> ChaseTarget;

	/** Players seen within the last LoseSightTime. The one that came into sight first wins when picking a target */
	TMap<TWeakObjectPtr<APawn>, FSeenPlayer> SeenPlayers;

	/** World time at which we started fleeing */
	float FleeStartTime = 0.0f;

	/** Where the light it is running from shone from */
	FVector FleeOrigin = FVector::ZeroVector;

protected:

	//~Begin AMonsterBase interface
	virtual void UpdateState() override;
	virtual bool IsWanderPointAllowed(const FVector& Point) const override;

	/** Breaks a door shut in its face once it has pounded on it in the dark, and flees if light falls on it meanwhile */
	virtual bool BreaksDoorUnlessLit() const override { return true; }
	//~End AMonsterBase interface

	/** Updates the record of which players are in sight and since when */
	void UpdateSeenPlayers();

	/** Runs away from the lights shining on us, in the average direction pointing away from them */
	void FleeFrom(const TArray<ULightSourceComponent*>& Lights);

	/** Runs another leg directly away from Origin, as far as there is ground. Returns false if there was nowhere further to go */
	bool FleeAwayFrom(const FVector& Origin);
};
