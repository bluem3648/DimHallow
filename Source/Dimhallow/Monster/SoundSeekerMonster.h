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
	Dropping,
	/** Crawling along a path over walls and roofs, such as over an obstacle in the way or up onto a roof */
	Crossing,
	/** Up on a roof above where the noise came from inside, listening */
	Roof
};

/** One point of a path over surfaces: where the belly goes and which way the surface faces there */
USTRUCT()
struct FSoundSeekerSurfaceStep
{
	GENERATED_BODY()

	/** Point the body's floor sits on, already lifted off the surface by the belly gap */
	UPROPERTY()
	FVector_NetQuantize10 Point;

	/** Outward normal of the surface there */
	UPROPERTY()
	FVector_NetQuantizeNormal Normal = FVector::UpVector;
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
class DIMHALLOW_API ASoundSeekerMonster : public AMonsterBase
{
	GENERATED_BODY()
	friend class FSpiderExecutionTest;
	friend class FSoundNestTest;

public:

	/** The spider body: a lump of flesh studded with ears on eight human arms, with its walk, idle and lunge */
	ASoundSeekerMonster();

	/** Server: makes this spider live in a nest (ASoundSeekerNestActor): it wanders within Radius of Centre, and the encounter director leaves it alone */
	void SettleInNest(const FVector& Centre, float Radius);

	/** Server: hangs a spider that lives in a nest on a wall at once. It stays there until it hears something and climbs back when it is quiet.
	 *  Point: on the surface. Normal: out of it. Call it with the spider standing at the foot of the wall */
	void HangInNest(const FVector& Point, const FVector& Normal);

	/** Whether it is up on a trunk, wall or roof, or on its way up or down */
	bool IsOffGround() const { return Perch != ESoundSeekerPerch::None; }

	/** Dresses a bare mesh component as this spider at rest on a surface. For show only: no collision, no behaviour.
	 *  Point: on the surface. Normal: out of it. Head: the way its head points, flattened onto the surface */
	void DressAsDecoration(USkeletalMeshComponent* Body, const FVector& Point, const FVector& Normal, const FVector& Head) const;

	/** Server: the calm lingers for Seconds after the music has stopped. 0 ends it at once */
	void DazeFor(float Seconds);

protected:

	/** Multiplier on how far every noise carries for this monster. 2 hears twice as far, 0 is deaf */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0))
	float HearingScale = 1.0f;

	/** A voice quieter than this on the microphone is ignored however close; louder, it is heard. 0 is the loudest the microphone takes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMax = 0))
	float MinVoiceDecibels = -22.0f;

	/** Other noises that carry less than this are too quiet to notice, however close, such as an item set down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0, Units = "cm"))
	float QuietestHeardRadius = 1000.0f;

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

	/** How much wider each leg swings than the walk has it, from shoulder and elbow. Above 1 makes long, sweeping strides */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Walk", meta = (ClampMin = 1, ClampMax = 4))
	float StrideScale = 1.8f;

	/** Time the middle of each leg's swing is averaged over. The swing is widened away from that middle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Walk", meta = (ClampMin = 0.05, Units = "s"))
	float StrideMeanTime = 0.8f;

	/** Middle of each shoulder's and elbow's swing, in its parent's space, two per leg */
	TArray<FQuat> StrideMeans;

	/** Widens the legs' swing on the ground, before the hands are put on the surface */
	void ApplyStride(TArray<FTransform>& Pose);

	/** Stride width while chasing, in place of StrideScale */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Chase", meta = (ClampMin = 1, ClampMax = 4))
	float ChaseStrideScale = 2.4f;

	/** How fast the chase look blends in and out. Higher is snappier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Chase", meta = (ClampMin = 0))
	float ChaseBlendSpeed = 6.0f;

	/** Hands of the arms that stop walking while chasing and claw at the air ahead instead */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Chase")
	TArray<FName> ClawHands = { TEXT("3_R_021"), TEXT("3_L_033") };

	/** Where the clawing hands reach from the shoulder: out to the side (X), ahead (Y) and up (Z) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Chase", meta = (Units = "cm"))
	FVector ClawReach = FVector(25.0f, 85.0f, 10.0f);

	/** How far each grab sweeps, forward and back and up and down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Chase", meta = (Units = "cm"))
	FVector2D ClawSweep = FVector2D(30.0f, 22.0f);

	/** Grabs per second of each clawing arm. The two arms take turns */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Chase", meta = (ClampMin = 0, Units = "Hz"))
	float ClawRate = 2.2f;

	/** Largest snap of the whole body while chasing: yaw, pitch and roll. The legs stay where they are, so the body wrenches round on them */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Chase", meta = (Units = "deg"))
	FVector TwistAngles = FVector(50.0f, 20.0f, 35.0f);

	/** Time between snaps of the body, picked at random in this range */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Chase", meta = (Units = "s"))
	FVector2D TwistInterval = FVector2D(0.3f, 1.0f);

	/** How long each snap takes. Short is a sharp wrench */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Chase", meta = (ClampMin = 0.01, Units = "s"))
	float TwistSnapTime = 0.07f;

	/** Chance that a snap goes back to straight rather than to a new angle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Chase", meta = (ClampMin = 0, ClampMax = 1))
	float TwistReturnChance = 0.3f;

	/** How far into the chase look the body is, blended in and out */
	float ChaseAlpha = 0.0f;

	/** Where the body is twisted to now and where it snaps to next, with the time of the next snap. Only for show, so each machine picks its own */
	FRotator TwistNow = FRotator::ZeroRotator;
	FRotator TwistTarget = FRotator::ZeroRotator;
	float NextTwistTime = 0.0f;

	/** Lifts the clawing arms off the ground and grabs at the air ahead with them */
	void ApplyClaws(TArray<FTransform>& Pose);

	/** Bends an arm from shoulder and elbow so its wrist reaches Target (component space), blended in by Alpha. The elbow stays out to the side and up */
	void ReachArm(TArray<FTransform>& Pose, FName Hand, const FVector& Target, float Alpha);

	/** Hands that wrap round the caught player, in the order they take hold. At the end they all crowd over the face in the same order */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	TArray<FName> WrapHands = { TEXT("11_R_027"), TEXT("11_L_039"), TEXT("7_R_024"), TEXT("7_L_036"), TEXT("3_L_033"), TEXT("3_R_021") };

	/** The caught player's bone each wrapping hand grabs, in the same order. The last hand goes over the eyes instead.
	 *  The spider's "_L_" arms are on its right, so facing the player they reach the player's left side */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	TArray<FName> WrapTargets = { TEXT("thigh_r"), TEXT("thigh_l"), TEXT("upperarm_r"), TEXT("upperarm_l"), TEXT("head"), TEXT("head") };

	/** How far to its own side of the grabbed bone each hand takes hold, so hands on the head grip the side of it rather than meeting in the middle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float WrapSideOffset = 12.0f;

	/** Time into the execution each wrapping hand starts reaching, in the same order */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	TArray<float> WrapTimes = { 0.35f, 0.5f, 0.65f, 0.8f, 1.0f, 1.15f };

	/** How long each hand takes to reach and take hold */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0.01, Units = "s"))
	float WrapReachTime = 0.25f;

	/** How far off the grabbed bone a hand rests, out towards the spider, so it lies on the body rather than inside it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float WrapHandOffset = 10.0f;

	/** When the caught player starts being pulled in against the body, and when they are held tight against it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (Units = "s"))
	FVector2D WrapPullTime = FVector2D(0.9f, 1.7f);

	/** How far in front of the spider's middle the caught player ends up, pressed against the flesh */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float WrapHoldDistance = 95.0f;

	/** How far the caught player is lifted off the ground as they are pulled in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float WrapLift = 25.0f;

	/** How far the front of the body rears up as it pounces, and how long that takes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (Units = "deg"))
	float WrapRearAngle = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0.01, Units = "s"))
	float WrapRearTime = 0.4f;

	/** How far the body leans in over the player once they are pulled in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (Units = "deg"))
	float WrapLeanAngle = 12.0f;

	/** When the hands start leaving their holds to crowd over the face, how far apart they set off, and how long each takes to get there */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "s"))
	float FaceCoverStart = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "s"))
	float FaceCoverStagger = 0.14f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0.01, Units = "s"))
	float FaceCoverTime = 0.35f;

	/** How far in front of the eyes the first and the last hand stop. Later hands come closer, piling on top of the earlier ones */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (Units = "cm"))
	FVector2D FaceCoverDistance = FVector2D(28.0f, 22.0f);

	/** Where on the screen each hand covers, in WrapHands order: -1 to 1 across and up the view. Three across and two up, one hand to each, so together they leave no gap and hardly overlap.
	 *  The corners come first and the middle last. Only how far across counts: each arm keeps to the side of the screen it comes in from */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	TArray<FVector2D> FaceCoverSlots = { FVector2D(0.63f, 0.5f), FVector2D(0.44f, 0.27f), FVector2D(0.71f, -0.22f), FVector2D(0.49f, -0.56f),
		FVector2D(0.14f, 0.55f), FVector2D(0.2f, -0.28f) };

	/** How far in front of the eyes each hand stops, in WrapHands order, each a little different. Missing entries fall back on FaceCoverDistance */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	TArray<float> FaceCoverDepths = { 27.0f, 23.0f, 31.0f, 21.0f, 26.0f, 19.0f };

	/** How far each hand over the face leans its fingers over from straight up, in WrapHands order. Positive leans out towards its own side of the screen */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	TArray<float> FaceCoverTilts = { 24.0f, -6.0f, 38.0f, 12.0f, -20.0f, 30.0f };

	/** Normal of each wrapping hand's palm in its own bone space, in WrapHands order, measured from the mesh. Over the face the palms turn flat to the eyes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	TArray<FVector> WrapPalmNormals = { FVector(-0.308f, 0.014f, 0.951f), FVector(0.412f, -0.109f, 0.905f), FVector(-0.056f, -0.483f, 0.874f),
		FVector(0.138f, -0.6f, 0.788f), FVector(0.14f, -0.435f, 0.889f), FVector(0.24f, 0.85f, -0.468f) };

	/** How long the face stays smothered, everything dark, before the player is let go */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "s"))
	float FaceCoverHold = 0.6f;

	/** How high the body rises up on its back legs to bring the hands up over the face, and how far it tips back as it does */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float FaceRiseHeight = 70.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (Units = "deg"))
	float FaceRisePitch = 20.0f;

	/** How far down the caught player looks once pulled in, so the body stays in view below the hands */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 80, Units = "deg"))
	float FaceLookDown = 25.0f;

	/** Roots of the legs that stay planted while the body rises: the back pair */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	TArray<FName> FaceRiseAnchors = { TEXT("13_R_028"), TEXT("13_L_040") };

	/** How much blood floods the caught player's view as each hand digs in, and how long that takes to ease. Each hand that holds on leaves a little more */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 1))
	float GrabBloodPulse = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0.01, Units = "s"))
	float GrabBloodEase = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 1))
	float GrabBloodPerHand = 0.08f;

	/** Wet squelches, one picked at random each time a hand takes hold of the caught player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	TArray<TObjectPtr<class USoundBase>> GrabSounds;

	/** How loud the squelches are, and how far they carry. Players only: monsters don't hear them */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0))
	float GrabSoundVolume = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float GrabSoundRadius = 2000.0f;

	/** How many of this execution's hands have squelched on this machine, and for which execution */
	int32 GrabSoundsPlayed = 0;
	float GrabSoundsExecuteStart = -1.0f;

	/** Squelches each hand as it takes hold. Runs on every machine that plays sound */
	void UpdateGrabSounds();

	/** Mutterings played one at a time, picked at random, while it roams the ground */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound")
	TArray<TObjectPtr<class USoundBase>> IdleSounds;

	/** Seconds between mutterings, picked at random between the two */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (Units = "s"))
	FVector2D IdleSoundInterval = FVector2D(5.0f, 10.0f);

	/** How far the mutterings carry, and how loud they are */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 1, Units = "cm"))
	float IdleSoundRadius = 1800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0))
	float IdleSoundVolume = 0.8f;

	/** Thud as it lands from a drop */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound")
	TObjectPtr<class USoundBase> LandSound;

	/** When the next muttering may come, and the perch last seen by the sounds, on this machine */
	float NextIdleSoundTime = 0.0f;
	ESoundSeekerPerch SoundPerch = ESoundSeekerPerch::None;

	/** Plays the mutterings while roaming and the thud on landing from a drop. Every machine with sound */
	void UpdateIdleAndLandSounds();

	/** Time into the execution the last hand has closed over the face, when the caught player's screen goes dark */
	float GetFaceCoveredTime() const;

	/** Where the caught player stood when grabbed, and which way they faced, the same on every machine */
	FVector WrapGrabLocation = FVector::ZeroVector;
	float WrapGrabYaw = 0.0f;
	float WrapPlannedStart = -1.0f;

	/** Wrenches the body round on its legs in sudden snaps */
	void ApplyBodyTwist(TArray<FTransform>& Pose);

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

	/** Server only: whether it lives in a nest */
	bool bLivesInNest = false;

	/** Server only: world time until which the calm of the stopped music lingers */
	double DazedUntil = 0.0;

	/** Server only: whether it has its own place on the nest's wall, where on the surface that is, which way it faces, and where to stand to climb up to it */
	bool bHasNestPerch = false;
	FVector NestPerchPoint = FVector::ZeroVector;
	FVector NestPerchNormal = FVector::ForwardVector;
	FVector NestPerchBase = FVector::ZeroVector;

	/** 0 on the ground, 1 clinging to the surface. Eased towards the phase on every machine */
	float PerchAlpha = 0.0f;

	/** Where the body was going when PerchAlpha started moving the other way, so a drop mid climb falls from where it is */
	ESoundSeekerPerch ShownPerch = ESoundSeekerPerch::None;

	/** Highest obstacle the spider climbs over while chasing. Anything taller is gone round */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Climb", meta = (ClampMin = 50, Units = "cm"))
	float ClimbOverMaxHeight = 450.0f;

	/** How close an obstacle must be, on the way to the noise, before climbing over it is considered */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Climb", meta = (ClampMin = 50, Units = "cm"))
	float ClimbCheckDistance = 400.0f;

	/** Narrowest an obstacle can be to climb over. Narrower ones, like tree trunks, are gone round */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Climb", meta = (ClampMin = 0, Units = "cm"))
	float ClimbMinWidth = 200.0f;

	/** Longest an obstacle can be from front to back to climb over */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Climb", meta = (ClampMin = 50, Units = "cm"))
	float ClimbMaxAcross = 1600.0f;

	/** Climbs over only when going round would be this many times longer than straight there, or there's no way round */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Climb", meta = (ClampMin = 1))
	float ClimbDetourRatio = 1.4f;

	/** How often, while chasing, the way ahead is checked for something to climb */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Climb", meta = (ClampMin = 0.05, Units = "s"))
	float ClimbCheckInterval = 0.4f;

	/** Crawling speed over walls and roofs */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Climb", meta = (ClampMin = 10, Units = "cm/s"))
	float ClimbSpeed = 380.0f;

	/** Spacing of the points the path over an obstacle is traced at */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Climb", meta = (ClampMin = 10, Units = "cm"))
	float ClimbStep = 40.0f;

	/** Play rate of the walk while crawling over walls and roofs */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Climb", meta = (ClampMin = 0))
	float CrossAnimationRate = 2.5f;

	/** How high above a noise a roof can be for the noise to count as coming from inside */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Climb", meta = (ClampMin = 100, Units = "cm"))
	float IndoorCheckHeight = 800.0f;

	/** Up on a roof, how long it waits without hearing anything from inside before giving up and climbing down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Climb", meta = (ClampMin = 0, Units = "s"))
	float RoofGiveUpTime = 8.0f;

	/** Up on a roof, how far from above the noise it prowls about */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Climb", meta = (ClampMin = 0, Units = "cm"))
	float RoofProwlRadius = 250.0f;

	/** Path the body follows while Crossing, and holds the end of while on a Roof. Replicated so every machine shows it */
	UPROPERTY(Replicated)
	TArray<FSoundSeekerSurfaceStep> SurfacePath;

	/** Counts paths, so every machine starts each one from its beginning */
	UPROPERTY(ReplicatedUsing = OnRep_SurfacePathId)
	uint8 SurfacePathId = 0;

	/** World time at which the current path started on this machine */
	float SurfaceStartTime = 0.0f;

	/** Server only: whether the current path ends up on a roof rather than back on the ground */
	bool bSurfaceToRoof = false;

	/** Server only: the way up onto the roof, from the ground to the roof's edge, to come back down the same way */
	TArray<FSoundSeekerSurfaceStep> RoofWayUp;

	/** Server only: world time at which climbing is next considered, and the roof is next prowled about on */
	float NextClimbCheckTime = 0.0f;
	float NextRoofMoveTime = 0.0f;

	/** Server only: world time at which the noise being followed was last heard */
	float LastHeardTime = 0.0f;

	/** Starts the path on clients */
	UFUNCTION()
	void OnRep_SurfacePathId();

	/** Server: crawls the body along a path; it ends on the roof, or back on the ground where the path ends */
	void StartSurfacePath(const TArray<FSoundSeekerSurfaceStep>& Path, bool bToRoof);

	/** Server: follows the path and prowls the roof. Returns true while that's what the spider is doing */
	bool TickSurface(float Now);

	/** Puts the body where it is along the path. Runs on every machine */
	void UpdateSurfacePose();

	/** How far along the path the body is by now, and how long the path is */
	float GetSurfaceDistance() const;
	float GetSurfaceLength() const;

	/** Point, surface normal and heading at a distance along the path */
	void GetSurfaceAt(float Distance, FVector& OutPoint, FVector& OutNormal, FVector& OutForward) const;

	/** Builds a path from where we stand up the face in the way and over the top, then down the far side, or to the point above the goal when bStopAboveGoal.
	 *  YawOffset turns the way looked from straight at the goal, to find another face of a building */
	bool BuildClimbPath(const FVector& Goal, bool bStopAboveGoal, float YawOffset, TArray<FSoundSeekerSurfaceStep>& OutPath, int32& OutWayUp) const;

	/** Builds a path across a roof from one point to another, stopping where the roof ends */
	bool BuildRoofPath(const FVector& From, const FVector& To, TArray<FSoundSeekerSurfaceStep>& OutPath) const;

	/** True if a roof or ceiling is above the point */
	bool IsUnderRoof(const FVector& Point) const;

	/** True if going round to the goal on the nav mesh is much longer than straight there, or there's no way round */
	bool NeedsToClimb(const FVector& Goal) const;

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

	/** Not while clinging to a trunk or wall, or climbing on or off one: it only swings back from the ground */
	virtual bool CanSwingBack() const override;

	/** Forgets the noise that led us to the door, so we don't come straight back to it */
	virtual void OnGaveUpDoor() override;
	/** Bends every wrist so a planted palm lies flat on the floor and a lifted hand hangs limp. Runs on every machine */
	virtual void ApplyChasePose(TArray<FTransform>& Pose) override;
	virtual void ApplyDeadPose(TArray<FTransform>& Pose) override;

	/** The eight arms shudder and curl in under the body like a dead spider's before it goes limp */
	virtual float GetDeathThrashTime() const override { return DeathThrashTime; }

	/** Bends every arm in on itself and shakes it, for the death throes */
	void ApplyDeathCurl(TArray<FTransform>& Pose);

	/** How long the arms shudder and curl in when it dies, before the body goes limp */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Death", meta = (ClampMin = 0, Units = "s"))
	float DeathThrashTime = 0.9f;

	/** How far each joint of an arm folds in when curled up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Death", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float DeathCurlAngle = 38.0f;

	/** How hard the arms shudder while curling */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Death", meta = (ClampMin = 0, ClampMax = 45, Units = "deg"))
	float DeathShudderAngle = 9.0f;

	/** Share of its height the body sinks towards the floor as the arms give way */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Death", meta = (ClampMin = 0, ClampMax = 1))
	float DeathDropShare = 0.6f;

		/** Joints above each wrist that fold, counting the wrist */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Death", meta = (ClampMin = 1, ClampMax = 6))
	int32 DeathCurlJoints = 4;

	/** Walks up and down the surface, idles while perched and scrabbles while falling */
	virtual UAnimSequence* GetPostureAnimation(float& OutPlayRate) const override;

	/** Not while the body is up on the surface, away from the capsule */
	virtual bool CanTouchAttack() const override { return Perch == ESoundSeekerPerch::None; }

	/** Up on a trunk, wall or roof it has no business with doors: walking to one would drag the capsule away from under the body */
	virtual bool IgnoresDoors() const override { return Perch != ESoundSeekerPerch::None; }

	/** Hanging from a tree owns the spider's position, so the encounter director leaves it alone until it comes down */
	virtual bool CanRoam() const override { return Perch == ESoundSeekerPerch::None && !bLivesInNest && Super::CanRoam(); }

	/** A nest far from everyone needs no fresh navigation while it is quiet */
	virtual bool CanSleepNavigation() const override { return bLivesInNest ? !bHasGoal && !IsAttacking() : Super::CanSleepNavigation(); }

	/** The nest is extra to the monsters wandering the map */
	virtual bool CountsTowardCap() const override { return !bLivesInNest; }

	/** Wraps the arms round the caught player one by one, pulls them against the flesh, then a hand covers their eyes */
	virtual void ApplyExecutionPose(TArray<FTransform>& Pose) override;
	virtual void UpdateExecutionHold() override;
	virtual float GetExecuteDuration() const override { return GetFaceCoveredTime() + FaceCoverHold; }
	virtual float GetExecuteFreezeTime() const override { return GetExecuteDuration(); }
	virtual FVector GetExecuteLookTarget() const override;
	virtual bool ShouldBlackOutVictim(const FVector& Eyes) const override;
	virtual float GetVictimHurtFlash() const override;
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

	/** Returns true if a calming sound is playing within range of us, or its calm still lingers */
	bool IsCalmed() const;
};
