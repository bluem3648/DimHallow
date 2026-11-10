#pragma once

#include "CoreMinimal.h"
#include "MonsterBase.h"
#include "SoundSourceSubsystem.h"
#include "SoundSeekerMonster.generated.h"

/**
 *  Monster that hunts by sound
 *  Goes to where it last heard a noise and attacks there, whether or not anyone is still around.
 *  It sticks with whoever it heard first, following their noises and ignoring everyone else's until it has attacked,
 *  then lingers and goes back to wandering. Noises made by monsters, itself included, are ignored.
 *  While it's within range of a calming sound such as a music box it loses all aggression: it drops what it was
 *  going after, cancels any attack and wanders deaf to every other noise. Once the calming sound stops
 *  or is out of range, it starts hunting noises again
 */
UCLASS()
class GOGAMESO_API ASoundSeekerMonster : public AMonsterBase
{
	GENERATED_BODY()

public:

	/** The spider body: a lump of flesh studded with ears on eight human arms, with its walk, idle and lunge */
	ASoundSeekerMonster();

protected:

	/** Multiplier on how far every noise carries for this monster. 2 hears twice as far, 0 is deaf */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0))
	float HearingScale = 1.0f;

	/** How close to the noise we need to get before attacking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0, Units = "cm"))
	float SoundArrivalRadius = 120.0f;

	/** How long to hang around after attacking at a noise */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0, Units = "s"))
	float LingerDuration = 3.0f;

	/** How far to stray from the noise while lingering */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0, Units = "cm"))
	float LingerRadius = 300.0f;

	/** If true, GoalLocation holds a noise position we still have to reach and attack */
	bool bHasGoal = false;

	/** Where we last heard the noise we're going after */
	FVector GoalLocation = FVector::ZeroVector;

	/** Who made the noise we're going after. Only their noises move the goal */
	TWeakObjectPtr<AActor> GoalInstigator;

	/** If true, linger where we are once the attack in progress ends */
	bool bLingerAfterAttack = false;

	/** Where we're lingering */
	FVector LingerCenter = FVector::ZeroVector;

	/** World time at which lingering ends */
	float LingerEndTime = 0.0f;

	/** Handle of our binding to the sound subsystem */
	FDelegateHandle SoundReportedHandle;

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	//~Begin AMonsterBase interface
	virtual void UpdateState() override;
	//~End AMonsterBase interface

	/** Called on the server for every noise in the world. Makes it our goal if we can hear it and aren't after someone else */
	void HearSound(const FMonsterSound& Sound);

	/** Returns true if a calming sound is playing within range of us */
	bool IsCalmed() const;
};
