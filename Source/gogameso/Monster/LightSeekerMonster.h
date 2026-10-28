#pragma once

#include "CoreMinimal.h"
#include "MonsterBase.h"
#include "LightSeekerMonster.generated.h"

/**
 *  Monster that is drawn to light
 *  Goes after the first light it perceives, either one shining on its body or one it can see,
 *  and sticks with it for as long as it stays on, no matter what other lights show up.
 *  It rushes at lights that shine on it and walks to lights it only sees, attacks at the light's origin
 *  whether or not a player is there, then moves on.
 *  When its light goes out it switches to the earliest perceived light still around, or failing that
 *  attacks where the light used to be, lingers there and goes back to wandering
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

	/** How long to hang around after attacking at a light we've lost interest in */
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

	/** The light we're going after. Kept for as long as it stays on */
	TWeakObjectPtr<const ULightSourceComponent> TargetLight;

	/** If true, the light we're heading for has shone on us, so we rush at it instead of walking */
	bool bTargetLitUs = false;

	/** If true, GoalLocation holds a light position we still have to reach and attack */
	bool bHasGoal = false;

	/** Where we last perceived the light we're going after */
	FVector GoalLocation = FVector::ZeroVector;

	/** If true, linger where we are once the attack in progress ends */
	bool bLingerAfterAttack = false;

	/** Where we're lingering */
	FVector LingerCenter = FVector::ZeroVector;

	/** World time at which lingering ends */
	float LingerEndTime = 0.0f;

	/** World time at which we first perceived each light that is still on. The earliest one wins when picking a target */
	TMap<TWeakObjectPtr<const ULightSourceComponent>, float> FirstPerceivedTimes;

	/** Lights we attacked recently, and the world time until which each one is ignored */
	TMap<TWeakObjectPtr<const ULightSourceComponent>, float> IgnoredLights;

protected:

	//~Begin AMonsterBase interface
	virtual void UpdateState() override;
	virtual bool IsLightSourceRelevant(const ULightSourceComponent* LightSource) const override;
	//~End AMonsterBase interface

	/**
	 *  Updates the record of when each light was first perceived.
	 *  Outputs the lights perceived right now, and which of those are shining on us
	 */
	void UpdatePerceivedLights(TArray<const ULightSourceComponent*>& OutPerceived, TSet<const ULightSourceComponent*>& OutShiningOnUs);

	/** Stops going after the target light and forgets when we first perceived it */
	void DropTargetLight();

	/** Starts ignoring a light we're about to attack, if it allows that */
	void IgnoreLight(const ULightSourceComponent* LightSource);
};
