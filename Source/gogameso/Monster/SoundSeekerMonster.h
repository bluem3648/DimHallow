#pragma once

#include "CoreMinimal.h"
#include "MonsterBase.h"
#include "SoundSourceSubsystem.h"
#include "SoundSeekerMonster.generated.h"

/** Where the spider is between the ground and a tree trunk or wall it clings to */
UENUM()
enum class ESoundSeekerPerch : uint8
{
	/** On the ground like any other monster */
	None,
	/** Climbing up from the foot of the surface */
	Climbing,
	/** Clinging head down above the players' heads, listening */
	Perched,
	/** Climbing back down head first */
	ClimbingDown,
	/** Let go and falling, to go after a noise */
	Dropping
};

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

	/** Wrist bones of the eight arms. The hand below each one is bent by ApplyChasePose so it lies flat on the floor or hangs limp */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hand")
	TArray<FName> HandBones;

	/** A wrist this high off the floor or lower keeps its palm flat on the floor */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hand", meta = (ClampMin = 0, Units = "cm"))
	float HandPlantHeight = 10.0f;

	/** A wrist this high off the floor or higher lets its hand hang limp. In between, the two are blended */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hand", meta = (ClampMin = 0, Units = "cm"))
	float HandLiftHeight = 30.0f;

	/** How far a lifted hand droops down from the line of its forearm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hand", meta = (ClampMin = 0, ClampMax = 120, Units = "deg"))
	float HandHangAngle = 55.0f;

	/** Furthest a wrist bends from the line of its forearm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hand", meta = (ClampMin = 0, ClampMax = 170, Units = "deg"))
	float HandMaxBend = 110.0f;

	/** How long a hand takes to follow its new direction. Keeps the wrist from snapping when a step lands */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hand", meta = (ClampMin = 0, Units = "s"))
	float HandFollowTime = 0.06f;

	/** If true, each arm bends to put its hand on the real surface under it: round tree trunks, slopes, rocks. Drawn only, never on a dedicated server */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hand")
	bool bHandsOnSurface = true;

	/** How far from the wrist the surface under a hand is looked for */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hand", meta = (ClampMin = 0, Units = "cm"))
	float HandSurfaceReach = 150.0f;

	/** Lowest a planted wrist sits above the surface, so the palm lies on it rather than in it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hand", meta = (ClampMin = 0, Units = "cm"))
	float HandSurfaceLift = 6.0f;

	/** How long the surface under a hand takes to follow when it changes, so a hand doesn't jump from one bump to the next */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hand", meta = (ClampMin = 0, Units = "s"))
	float HandSurfaceFollowTime = 0.08f;

	/** Where each hand of HandBones pointed last frame, in component space. Empty until the first pose */
	TArray<FVector> HandDirections;

	/** The surface under each hand of HandBones, as a point and an outward normal in component space */
	TArray<FVector> HandSurfacePoints;
	TArray<FVector> HandSurfaceNormals;

	/** How much each arm is bent onto the surface found under it, 0 to 1. Eases in and out as surfaces are found and lost */
	TArray<float> HandSurfaceWeights;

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

	/** Moves the visible body off the capsule onto a tree trunk or wall while perched. The mesh hangs below it */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<USceneComponent> PerchPivot;

	/** Chance, each time PerchCheckInterval passes while wandering and standing still, to go and cling to a nearby trunk or wall */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 0, ClampMax = 1))
	float PerchChance = 0.3f;

	/** How often a wandering spider standing still considers perching */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 0.1, Units = "s"))
	float PerchCheckInterval = 4.0f;

	/** How far away a trunk or wall can be to go and perch on it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 100, Units = "cm"))
	float PerchSearchRadius = 1500.0f;

	/** How many directions are tried when looking for a trunk or wall */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 1, ClampMax = 64))
	int32 PerchSearchTries = 16;

	/** Lowest and highest the spider climbs above the floor, picked at random each time. A lower surface has it cling lower, down to PerchMinHeight */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 50, Units = "cm"))
	FVector2D PerchHeightRange = FVector2D(345.0f, 690.0f);

	/** Lowest it will cling, for walls too low for PerchHeightRange. Surfaces lower than this plus PerchSurfaceAbove aren't climbed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 50, Units = "cm"))
	float PerchMinHeight = 200.0f;

	/** Height the climb and fall times are set for. Higher perches take longer in proportion */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 50, Units = "cm"))
	float ClimbReferenceHeight = 345.0f;

	/** How much of the surface must be there above where the body clings, for the legs to hold on */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 0, Units = "cm"))
	float PerchSurfaceAbove = 60.0f;

	/** Narrowest a surface can be to cling to, such as the end of a thin wall. Tree trunks thinner than this are passed over too */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 0, Units = "cm"))
	float PerchMinWidth = 80.0f;

	/** Steepest a surface can lean away from vertical and still be climbed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 0, ClampMax = 60, Units = "deg"))
	float PerchMaxLean = 25.0f;

	/** How far from the surface the spider stands before climbing up and after climbing down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 0, Units = "cm"))
	float PerchStandOff = 70.0f;

	/** Gap kept between the belly and the surface */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (Units = "cm"))
	float PerchSurfaceGap = 4.0f;

	/** Shortest and longest time to stay perched when nothing is heard */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 0, Units = "s"))
	FVector2D PerchDuration = FVector2D(20.0f, 60.0f);

	/** Time after coming down before perching again */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 0, Units = "s"))
	float PerchCooldown = 30.0f;

	/** How long the climb up takes, turning round to hang head down at the end */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 0.1, Units = "s"))
	float ClimbUpTime = 1.4f;

	/** How long the climb back down takes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 0.1, Units = "s"))
	float ClimbDownTime = 1.1f;

	/** How long the fall takes when it lets go to go after a noise */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 0.05, Units = "s"))
	float DropTime = 0.45f;

	/** Play rate of the walk while climbing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 0))
	float ClimbAnimationRate = 2.0f;

	/** Play rate of the walk while falling, so the legs scrabble at the air */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Perch", meta = (ClampMin = 0))
	float DropAnimationRate = 4.0f;

	/** Where the spider is between the ground and the surface. Replicated so every machine shows it */
	UPROPERTY(ReplicatedUsing = OnRep_Perch)
	ESoundSeekerPerch Perch = ESoundSeekerPerch::None;

	/** Point on the surface the body clings to */
	UPROPERTY(Replicated)
	FVector_NetQuantize PerchPoint;

	/** Outward normal of the surface at PerchPoint */
	UPROPERTY(Replicated)
	FVector_NetQuantizeNormal PerchNormal = FVector::ForwardVector;

	/** Server only: true while walking to the foot of the surface to climb it */
	bool bGoingToPerch = false;

	/** Server only: where we stand to climb */
	FVector PerchBase = FVector::ZeroVector;

	/** Server only: world time at which the current climb or fall ends, or the perch is given up */
	float PerchPhaseEndTime = 0.0f;

	/** Server only: world time at which perching is next considered */
	float NextPerchCheckTime = 0.0f;

	/** 0 on the ground, 1 clinging to the surface. Eased towards the phase on every machine */
	float PerchAlpha = 0.0f;

	/** Where the body was going when PerchAlpha started moving the other way, so a drop mid climb falls from where it is */
	ESoundSeekerPerch ShownPerch = ESoundSeekerPerch::None;

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Moves the body between the ground and the surface */
	virtual void Tick(float DeltaTime) override;

	/** Replicates the perch */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	//~Begin AMonsterBase interface
	virtual void UpdateState() override;

	/** Bends every wrist so a planted palm lies flat on the floor and a lifted hand hangs limp. Runs on every machine */
	virtual void ApplyChasePose(TArray<FTransform>& Pose) override;

	/** Walks up and down the surface, idles while perched and scrabbles while falling */
	virtual UAnimSequence* GetPostureAnimation(float& OutPlayRate) const override;

	/** Not while the body is up on the surface, away from the capsule */
	virtual bool CanTouchAttack() const override { return Perch == ESoundSeekerPerch::None; }
	//~End AMonsterBase interface

	/** Runs the perch on the server. Returns true while it has the spider busy, so the rest of UpdateState waits. With bHold, a perched spider stays put */
	bool TickPerch(float Now, bool bHold);

	/** Looks for a trunk or wall near us to cling to. Returns the point to cling to, its normal and where to stand to climb */
	bool FindPerchSpot(FVector& OutPoint, FVector& OutNormal, FVector& OutBase) const;

	/** Moves to a new perch phase on the server */
	void SetPerch(ESoundSeekerPerch NewPerch, float Duration);

	/** Lets players walk under the spider while it's up on the surface */
	UFUNCTION()
	void OnRep_Perch();

	/** How long a climb up, climb down or fall takes for the current perch, longer the higher it is */
	float GetPerchTime(ESoundSeekerPerch Phase) const;

	/** Places the body for the current PerchAlpha */
	void UpdatePerchPose();

	/** Called on the server for every noise in the world. Makes it our goal if we can hear it and aren't after someone else */
	void HearSound(const FMonsterSound& Sound);

	/** Returns true if a calming sound is playing within range of us */
	bool IsCalmed() const;
};
