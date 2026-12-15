#pragma once

#include "CoreMinimal.h"
#include "MonsterBase.h"
#include "LightSeekerMonster.generated.h"

/**
 *  Monster that is drawn to light, and can only see players standing in light
 *  Goes after the first light it perceives, either one shining on its body or one it can see,
 *  and sticks with it for as long as it stays on, no matter what other lights show up.
 *  Lights carried by a player, like a flashlight, are rushed at and attacked at their origin.
 *  Lights set in the world, like a generator lamp, are only checked out: once there it chases a player standing in that light,
 *  and if nobody is there it lingers without attacking and moves on.
 *  A decoy light, like a burning flare, beats everything: once perceived, it keeps attacking it until it goes out,
 *  and players standing in a decoy's light stay hidden.
 *  Any lit player in sight is chased for as long as they stay lit and in sight. When lost, it searches where they were last seen
 */
UCLASS()
class DIMHALLOW_API ALightSeekerMonster : public AMonsterBase
{
	GENERATED_BODY()

public:

	/** Constructor */
	ALightSeekerMonster();

protected:

	/** Run speed while rushing at a light that is shining on us */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "cm/s"))
	float LitChaseSpeed = 1035.0f;

	/** How close to the light's origin we need to get before attacking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "cm"))
	float LightArrivalRadius = 120.0f;

	/** How far away it notices a light's origin in its view. Lights stand out in the dark, so this is further than it sees players */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "cm"))
	float LightSightRange = 9000.0f;

	/** How long to hang around after attacking at a light we've lost interest in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "s"))
	float LingerDuration = 3.0f;

	/** How far to stray from the light while lingering */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "cm"))
	float LingerRadius = 300.0f;

	/**
	 *  How long we ignore a light after attacking at its origin: it neither attracts us nor triggers a rush. Other lights still do.
	 *  Only applies to lights with bIgnoreAfterAttack set, and to any light set in the world that we found nobody in
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "s"))
	float LightIgnoreAfterAttack = 8.0f;

	/**
	 *  How long we ignore a light set in the world, like a generator or exit lamp, after checking it out and finding nobody there.
	 *  We go back to wandering instead of circling it. A player we see standing in it is still chased. Decoys don't count
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "s"))
	float EmptyLightIgnoreDuration = 300.0f;

	/** Other lights set in the world within this distance of the one we found empty are ignored with it, so the lamps of one generator or exit count as one */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Light", meta = (ClampMin = 0, Units = "cm"))
	float EmptyLightIgnoreRadius = 1500.0f;

	/** The lit player we're chasing. Kept for as long as they stay lit and in sight */
	TWeakObjectPtr<APawn> ChaseTarget;

	/** If true, LastPlayerLocation holds where we lost a lit player and we still have to search there */
	bool bSearchingPlayer = false;

	/** Where we last saw the player we were chasing */
	FVector LastPlayerLocation = FVector::ZeroVector;

	/** If true, the light we're heading for is carried by a player, so we attack at its origin instead of looking for players in it */
	bool bTargetCarried = false;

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

	/** Forgets the light that led us to the door, so we don't come straight back to it */
	virtual void OnGaveUpDoor() override;
	/** Returns true if we can see the light, or failing that a spot it shines on (its glow spilling out of a shade or a shed) */
	bool CanSeeLight(const ULightSourceComponent* Light) const;
	//~End AMonsterBase interface

	/**
	 *  Updates the record of when each light was first perceived.
	 *  Outputs the lights perceived right now, and which of those are shining on us
	 */
	void UpdatePerceivedLights(TArray<const ULightSourceComponent*>& OutPerceived, TSet<const ULightSourceComponent*>& OutShiningOnUs);

	/** Stops going after the target light and forgets when we first perceived it */
	void DropTargetLight();

	/** Ignores a light set in the world that we found nobody in, along with the other world lights next to it */
	void IgnoreEmptyLight(const ULightSourceComponent* LightSource);

	/** Starts ignoring a light we're about to attack, if it allows that */
	void IgnoreLight(const ULightSourceComponent* LightSource);

	/** Keeps the chase target while they stay lit and in sight, or picks the closest lit player in sight */
	void UpdateChaseTarget();

	/** Returns the closest living player lit by the light, whether or not we can see them. Returns null if there is none */
	APawn* FindPlayerLitBy(const ULightSourceComponent* LightSource) const;

	/** Returns true if the player is alive and can be played */
	static bool IsPlayerAlive(const APawn* Player);

	/** Returns true if any light other than one the player carries shines on them */
	bool IsPlayerLit(const APawn* Player) const;

	/** Returns true if the light belongs to an item a player is holding */
	static bool IsCarriedLight(const ULightSourceComponent* LightSource);

	/** Starts lingering where we are */
	void StartLinger();

	/** Returns the closest perceived decoy light, or null if there is none */
	const ULightSourceComponent* FindClosestDecoy(const TArray<const ULightSourceComponent*>& Perceived) const;

	/** Goes to the decoy light and keeps attacking it. Returns false if it can't be reached, after ignoring it for a while */
	bool TickDecoy(const ULightSourceComponent* Decoy, bool bShiningOnUs);
};
