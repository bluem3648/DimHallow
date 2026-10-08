#pragma once

#include "CoreMinimal.h"
#include "MonsterBase.h"
#include "LightSeekerMonster.generated.h"

/**
 *  Monster that is drawn to light
 *  Walks towards light sources it can see, attacks once on arrival and lingers there for a while.
 *  When light shines on its body, it rushes to where the light comes from and attacks there.
 *  Attacks play out whether or not a player is present.
 *  A light it has just attacked is ignored for a while so it moves on instead of attacking it forever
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

	/** How long to hang around a light we walked to, after attacking it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "s"))
	float LingerDuration = 3.0f;

	/** How far to stray from the light while lingering */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "cm"))
	float LingerRadius = 300.0f;

	/**
	 *  How long we ignore a light after attacking at its origin: it neither attracts us nor triggers a rush. Other lights still do.
	 *  Only applies to lights with bIgnoreAfterAttack set
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "s"))
	float LightIgnoreAfterAttack = 8.0f;

	/** If true, we're rushing at the origin of a light that shone on us */
	bool bRushing = false;

	/** Where the light that shone on us came from */
	FVector RushGoal = FVector::ZeroVector;

	/** The light we're rushing at */
	TWeakObjectPtr<const ULightSourceComponent> RushLight;

	/** If true, the attack in progress was on a light we walked to, so linger once it ends */
	bool bLingerAfterAttack = false;

	/** Where we're lingering */
	FVector LingerCenter = FVector::ZeroVector;

	/** World time at which lingering ends */
	float LingerEndTime = 0.0f;

	/** Lights we attacked recently, and the world time until which each one is ignored */
	TMap<TWeakObjectPtr<const ULightSourceComponent>, float> IgnoredLights;

protected:

	//~Begin AMonsterBase interface
	virtual void UpdateState() override;
	virtual bool IsLightSourceRelevant(const ULightSourceComponent* LightSource) const override;
	//~End AMonsterBase interface

	/** Starts ignoring a light we're about to attack, if it allows that */
	void IgnoreLight(const ULightSourceComponent* LightSource);
};
