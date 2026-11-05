#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Engine/NetSerialization.h"
#include "MonsterBase.generated.h"

class AAIController;
class UAnimSequence;
class UStaticMeshComponent;
class ULightSourceComponent;

/** Behavior states shared by all monsters */
UENUM(BlueprintType)
enum class EMonsterState : uint8
{
	Wander,
	Chase,
	Attack,
	Flee,
	Linger,
	Calm
};

/**
 *  Base class for light-reactive monsters
 *  Runs a simple state machine on the server: wanders the NavMesh by default
 *  and provides sight, light detection and attack helpers for subclasses.
 *  Monsters have no hearing
 */
UCLASS(abstract)
class GOGAMESO_API AMonsterBase : public ACharacter
{
	GENERATED_BODY()
	friend class FMonsterCombatSafetyTest;

	/** Temporary body shape until a real mesh is available */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* PlaceholderMesh;

protected:

	/** Walk speed while wandering */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Movement", meta = (ClampMin = 0, Units = "cm/s"))
	float WanderSpeed = 150.0f;

	/** Walk speed while chasing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Movement", meta = (ClampMin = 0, Units = "cm/s"))
	float ChaseSpeed = 400.0f;

	/** Max distance of each random wander move */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Movement", meta = (ClampMin = 0, Units = "cm"))
	float WanderRadius = 1500.0f;

	/** Min time to wait after reaching a wander point */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Movement", meta = (ClampMin = 0, Units = "s"))
	float WanderWaitMin = 1.0f;

	/** Max time to wait after reaching a wander point */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Movement", meta = (ClampMin = 0, Units = "s"))
	float WanderWaitMax = 3.0f;

	/** How many random points to try before giving up on a wander move */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Movement", meta = (ClampMin = 1))
	int32 WanderPointTries = 8;

	/** Damage dealt by each attack */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Attack", meta = (ClampMin = 0))
	float AttackDamage = 25.0f;

	/** How close a target needs to be before we start an attack on it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Attack", meta = (ClampMin = 0, Units = "cm"))
	float AttackStartRange = 250.0f;

	/** Radius around the monster that takes damage when an attack lands */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Attack", meta = (ClampMin = 0, Units = "cm"))
	float AttackHitRadius = 250.0f;

	/** Half angle of the damage arc in front of the monster, measured on the ground plane. 180 hits all around */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Attack", meta = (ClampMin = 0, ClampMax = 180, Units = "deg"))
	float AttackHitHalfAngle = 60.0f;

	/** Time between starting an attack and dealing its damage */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Attack", meta = (ClampMin = 0, Units = "s"))
	float AttackWindup = 0.4f;

	/** Time to recover after dealing damage before acting again */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Attack", meta = (ClampMin = 0, Units = "s"))
	float AttackCooldown = 1.5f;

	/** Max sight distance */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sight", meta = (ClampMin = 0, Units = "cm"))
	float SightRange = 2000.0f;

	/** Half angle of the sight cone */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sight", meta = (ClampMin = 0, ClampMax = 180, Units = "deg"))
	float SightHalfAngle = 60.0f;

	/** Time interval between sight, light and state updates */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sight", meta = (ClampMin = 0.01, Units = "s"))
	float PerceptionInterval = 0.15f;

	/** Size of the monster compared to its model. Scales the body and the collision capsule together */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Body", meta = (ClampMin = 0.1, ClampMax = 5))
	float BodyScale = 1.0f;

	/** Looping move animation for the body mesh, played faster or slower to match the move speed. If set along with a body mesh, the placeholder body is hidden */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation")
	TObjectPtr<UAnimSequence> MoveAnimation;

	/** Move speed at which the move animation plays at its normal rate */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation", meta = (ClampMin = 1, Units = "cm/s"))
	float MoveAnimationSpeed = 600.0f;

	/** Below this speed the move animation is paused */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation", meta = (ClampMin = 0, Units = "cm/s"))
	float MoveAnimationMinSpeed = 20.0f;

	/** How long the body takes to blend from one animation into the next, such as from the walk into the idle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation", meta = (ClampMin = 0, Units = "s"))
	float AnimationBlendTime = 0.3f;

	/** Looping walk for moving slowly while not chasing. MoveAnimation takes over when chasing or above WalkMaxSpeed. Leave empty to always use MoveAnimation */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Walk")
	TObjectPtr<UAnimSequence> WalkAnimation;

	/** Move speed at which the walk plays at its normal rate */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Walk", meta = (ClampMin = 1, Units = "cm/s"))
	float WalkAnimationSpeed = 150.0f;

	/** Looping animation for standing still while not chasing, played at its normal rate. Takes the same posture as the walk. Leave empty to pause the walk instead */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Walk")
	TObjectPtr<UAnimSequence> IdleAnimation;

	/** Swing played once per attack. Leave empty to attack without an animation */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Attack")
	TObjectPtr<UAnimSequence> AttackAnimation;

	/** Time in AttackAnimation, at its normal rate, when the swing passes in front and the damage should land */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Attack", meta = (ClampMin = 0, Units = "s"))
	float AttackAnimationHitTime = 1.15f;

	/** How fast AttackAnimation plays. The clip starts early enough that the hit time lines up with the end of AttackWindup */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Attack", meta = (ClampMin = 0.1))
	float AttackAnimationRate = 1.3f;

	/** How much further forward the spine bends during the attack, on top of SpineHunch, so the swing keeps the stooped posture */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Attack", meta = (ClampMin = -90, ClampMax = 90, Units = "deg"))
	float AttackExtraHunch = 4.0f;

	/** How far the whole body tips forward from the hips during the attack, keeping the back straighter than a hunch would. The feet stay planted */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Attack", meta = (ClampMin = -60, ClampMax = 60, Units = "deg"))
	float AttackBodyLean = 18.0f;

	/** How much of a foot's lift off the ground is taken away during the attack. 1 keeps both feet planted, standing on the toes like the rest pose, while the upper body swings */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Attack", meta = (ClampMin = 0, ClampMax = 1))
	float AttackFootPlant = 1.0f;

	/** How much the head holds its rest orientation during the attack. 1 keeps it staring straight ahead while the body winds up and swings */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Attack", meta = (ClampMin = 0, ClampMax = 1))
	float AttackHeadStabilize = 1.0f;

	/** Above this speed the run is used even when not chasing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Walk", meta = (ClampMin = 0, Units = "cm/s"))
	float WalkMaxSpeed = 250.0f;

	/** How much further forward the spine bends while walking, on top of SpineHunch. Makes up for a walk that is more upright than the run */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Walk", meta = (ClampMin = -90, ClampMax = 90, Units = "deg"))
	float WalkExtraHunch = 24.0f;

	/** How far the upper arms are lowered towards the body while walking, bringing the elbows down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Walk", meta = (ClampMin = -90, ClampMax = 90, Units = "deg"))
	float WalkElbowDrop = 0.0f;

	/** How far the arms are swung forward from the shoulder while walking, so they hang in front of the hunched body */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Walk", meta = (ClampMin = -90, ClampMax = 90, Units = "deg"))
	float WalkArmForward = 30.0f;

	/** How much of the walk's side to side and up and down spine sway is kept. Lower keeps the upper body steadier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Walk", meta = (ClampMin = 0, ClampMax = 1))
	float WalkBodySway = 0.4f;

	/** Hand bones whose fingers are opened to their rest pose while walking or idle, for animations that clench a hand awkwardly */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Walk")
	TArray<FName> WalkRelaxedHands;

	/** How much of the walk's arm swing is kept. 0 leaves the arms hanging where they are on average */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Walk", meta = (ClampMin = 0, ClampMax = 1))
	float WalkArmSwing = 0.1f;

	/** How slowly the steady pose follows the walk. Should be longer than one step so the swing averages out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Walk", meta = (ClampMin = 0.01, Units = "s"))
	float WalkSwaySmoothing = 1.5f;

	/** Spine bones from the hips up. The hunch is spread evenly over them */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Body")
	TArray<FName> SpineBones = { TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03") };

	/** How much further forward the spine bends than the animation has it, in total */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Body", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float SpineHunch = 20.0f;

	/** How much of the animation's hip swing the legs keep. Lower gives shorter, heavier strides */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Body", meta = (ClampMin = 0, ClampMax = 1))
	float LegSwingScale = 1.0f;

	/** How much of the animation's lift off the ground a foot keeps while it is behind the hip. Lower stops the feet kicking up behind */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Body", meta = (ClampMin = 0, ClampMax = 1))
	float BackKickScale = 1.0f;

	/** How far behind the hip a foot has to be for BackKickScale to apply in full. Closer in, the lift is eased between the two */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Body", meta = (ClampMin = 1, Units = "cm"))
	float BackKickBlendDistance = 25.0f;

	/** Where each hand reaches while chasing, from its shoulder. X points away from the body, Y forward, Z up */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Body")
	FVector ArmReachOffset = FVector(38.0f, 40.0f, -42.0f);

	/** Where each elbow points while reaching, from its shoulder. Same axes as ArmReachOffset */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Body")
	FVector ArmReachElbowHint = FVector(60.0f, -15.0f, 30.0f);

	/** How far each hand lunges forward and back while reaching, the two hands taking turns as if clawing at the target */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Body", meta = (ClampMin = 0, Units = "cm"))
	float ArmGrabDistance = 4.0f;

	/** Grabs per second for each hand, both the lunge and the clench of the fingers */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Body", meta = (ClampMin = 0, Units = "Hz"))
	float ArmGrabRate = 1.6f;

	/** How far the fingers point up from straight ahead while reaching. Negative points them down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Body", meta = (ClampMin = -90, ClampMax = 90, Units = "deg"))
	float ClawFingerPitch = -30.0f;

	/** How far the palms roll from facing the ground towards facing each other while reaching */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Body", meta = (ClampMin = -90, ClampMax = 90, Units = "deg"))
	float ClawPalmTurnIn = 45.0f;

	/** How far apart neighbouring fingers fan out while reaching. The thumb and little finger spread further */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Body", meta = (ClampMin = 0, ClampMax = 45, Units = "deg"))
	float ClawSpread = 22.0f;

	/** How far each finger joint hooks towards the palm while reaching */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Body", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float ClawCurl = 22.0f;

	/** How much further each joint hooks at the peak of a clench, on top of ClawCurl */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Body", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float ClawFlex = 15.0f;

	/** How fast the arms move into and out of the reach. Higher is snappier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Body", meta = (ClampMin = 0))
	float ArmReachBlendSpeed = 6.0f;

	/** Bone that carries the whole head. Steadied and twitched on top of the animation. Leave empty if the body has none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Head")
	FName HeadBone = TEXT("head");

	/** How much the head holds its rest orientation while moving at MoveAnimationSpeed, like a predator locked on. 0 lets it bob with the body */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Head", meta = (ClampMin = 0, ClampMax = 1))
	float HeadStabilize = 0.7f;

	/** How far the head jerks in a twitch. 0 turns twitches off */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Head", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float HeadTwitchAngle = 20.0f;

	/** How long a twitch lasts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Head", meta = (ClampMin = 0.01, Units = "s"))
	float HeadTwitchDuration = 0.2f;

	/** Shortest time between twitches */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Head", meta = (ClampMin = 0, Units = "s"))
	float HeadTwitchIntervalMin = 1.5f;

	/** Longest time between twitches */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Head", meta = (ClampMin = 0, Units = "s"))
	float HeadTwitchIntervalMax = 4.0f;

	/** How far the head snaps to the side when looking around while standing idle. 0 turns looking around off */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Head", meta = (ClampMin = 0, ClampMax = 120, Units = "deg"))
	float LookAroundAngle = 70.0f;

	/** How far the head tips up or down when looking around */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Head", meta = (ClampMin = 0, ClampMax = 60, Units = "deg"))
	float LookAroundPitch = 15.0f;

	/** How much of LookAroundAngle and LookAroundPitch is used while walking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Head", meta = (ClampMin = 0, ClampMax = 1))
	float LookAroundWalkScale = 0.4f;

	/** Shortest time the head holds a direction before snapping to the next */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Head", meta = (ClampMin = 0.1, Units = "s"))
	float LookAroundIntervalMin = 0.8f;

	/** Longest time the head holds a direction before snapping to the next */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Head", meta = (ClampMin = 0.1, Units = "s"))
	float LookAroundIntervalMax = 2.2f;

	/** How fast the head snaps to a new direction. Higher is sharper */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Head", meta = (ClampMin = 0))
	float LookAroundSpeed = 12.0f;

	/** How much of each look the chest turns along with the head */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Head", meta = (ClampMin = 0, ClampMax = 1))
	float LookAroundChestShare = 0.3f;

	/** Lower jaw bone, opened and closed on top of the animation. Leave empty if the body has none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Mouth")
	FName JawBone = TEXT("jaw");

	/** Tongue bones from root to tip. They follow the jaw and sway on top of the animation */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Mouth")
	TArray<FName> TongueBones;

	/** How far the jaw hangs open at rest */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Mouth", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float JawRestOpen = 4.0f;

	/** How much the jaw opens and closes on top of JawRestOpen, as if breathing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Mouth", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float JawBreathOpen = 4.0f;

	/** Breaths per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Mouth", meta = (ClampMin = 0, Units = "Hz"))
	float JawBreathRate = 0.5f;

	/** How far the jaw opens while attacking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Mouth", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float JawAttackOpen = 30.0f;

	/** How fast the jaw moves into and out of the attack opening. Higher is snappier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Mouth", meta = (ClampMin = 0))
	float JawAttackBlendSpeed = 10.0f;

	/** How far each tongue bone swings back and forth */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Mouth", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float TongueSwayAngle = 8.0f;

	/** How far each tongue bone swings from side to side */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Mouth", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float TongueSideSwayAngle = 5.0f;

	/** Tongue swings per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Mouth", meta = (ClampMin = 0, Units = "Hz"))
	float TongueSwayRate = 0.8f;

	/** If true, draws the current state, the sight cone, a line to the current target and the damage arc of each attack */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Debug")
	bool bShowDebug = true;

	/** If true, draws the monster type above the head even while the rest of the debug info is hidden. Not drawn in shipping builds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Debug")
	bool bShowName = true;

	/** Current behavior state */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category="Monster")
	EMonsterState State = EMonsterState::Wander;

	/** If true, DebugTargetLocation holds what we're currently going after. Replicated so every player can draw it */
	UPROPERTY(Replicated)
	bool bHasDebugTarget = false;

	/** Location of the light or player we're currently going after */
	UPROPERTY(Replicated)
	FVector_NetQuantize DebugTargetLocation;

private:

	/** If true, an attack is winding up or cooling down */
	bool bAttacking = false;

	/** Horizontal direction the attack in progress is aimed in. Fixed when the attack starts */
	FVector AttackDirection = FVector::ForwardVector;

	/** If true, we're walking towards a wander point */
	bool bWanderMoving = false;

	/** World time at which the next wander move may start */
	float NextWanderTime = 0.0f;

	/** If true, LastMoveGoal holds the destination of the current move */
	bool bHasMoveGoal = false;

	/** Destination of the last requested move */
	FVector LastMoveGoal = FVector::ZeroVector;

	/** Perception update timer */
	FTimerHandle PerceptionTimer;

	/** Attack windup and cooldown timer */
	FTimerHandle AttackTimer;

	/** Capsule radius at a BodyScale of 1 */
	float BaseCapsuleRadius = 0.0f;

	/** Capsule half height at a BodyScale of 1 */
	float BaseCapsuleHalfHeight = 0.0f;

	/** Returns true if a body mesh and a move animation are set, replacing the placeholder body */
	bool HasAnimatedBody() const;

	/** Matches the move animation's play rate to the current speed */
	void UpdateMoveAnimation();

	/** Runs ApplyBodyPose, ApplyHeadPose and ApplyMouthPose on the animated pose, in that order */
	void ApplyFacePose();

	/** Hunches the spine and, while chasing, holds the arms out to grab instead of swinging them */
	void ApplyBodyPose(TArray<FTransform>& Pose);

	/** Shortens one leg's swing and keeps its foot from kicking up behind. bLeft picks the side */
	void ApplyLegWeight(TArray<FTransform>& Pose, bool bLeft);

	/** Steadies the spine, stops the arms swinging and lowers the elbows while the walk is playing */
	void ApplyWalkPose(TArray<FTransform>& Pose);

	/** Animation currently playing on the body, either MoveAnimation or WalkAnimation */
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> PlayingAnimation;

	/** If true, the walk or the idle is playing, and the body takes the walking posture */
	bool bWalking = false;

	/** If true, the attack swing is playing */
	bool bPlayingAttack = false;

	/** Counts attacks. Replicated so every machine plays the swing from the start for each one, even back to back */
	UPROPERTY(ReplicatedUsing = OnRep_AttackCount)
	uint8 AttackCount = 0;

	/** World time at which the current swing started */
	float AttackAnimationStartTime = -100.0f;

	/** Starts the swing on clients */
	UFUNCTION()
	void OnRep_AttackCount();

	/** Lowers the hips during the attack when a leg can't reach the ground from where the swing put them */
	void LowerHipsToGround(TArray<FTransform>& Pose);

	/** Plays the attack swing from just before its hit, so the hit lines up with the end of the windup */
	void PlayAttackAnimation();

	/** If true, the idle is playing */
	bool bIdling = false;

	/** Where the head is looking around to right now, as yaw and pitch in degrees */
	FVector2D LookAround = FVector2D::ZeroVector;

	/** Where the head is snapping to, as yaw and pitch in degrees */
	FVector2D LookAroundTarget = FVector2D::ZeroVector;

	/** World time at which the head picks a new direction to look */
	float NextLookAroundTime = 0.0f;

	/** Pose the body was drawn in just before switching to another animation, which the new one blends in from */
	TArray<FTransform> BlendFromPose;

	/** Pose the body was drawn in last frame, adjustments included */
	TArray<FTransform> LastAnimatedPose;

	/** World time at which the current animation switch started */
	float BlendStartTime = -100.0f;

	/** Slowly following local rotation of each steadied spine and arm bone while walking, which the swing is pulled towards */
	TArray<FQuat> SteadyBones;

	/** Moves one arm towards its reach. bLeft picks the side */
	void ApplyArmReach(TArray<FTransform>& Pose, bool bLeft);

	/** How far into the chasing reach the arms are, from 0 to 1 */
	float ArmReachAlpha = 0.0f;

	/** Steadies the head while moving and adds the odd twitch */
	void ApplyHeadPose(TArray<FTransform>& Pose);

	/** Opens the jaw and sways the tongue */
	void ApplyMouthPose(TArray<FTransform>& Pose);

	/** Hook that runs ApplyFacePose after each animation update */
	FDelegateHandle MouthPoseHandle;

	/** How far into the attack opening the jaw is, from 0 to 1 */
	float JawAttackAlpha = 0.0f;

	/** How fast we're moving compared to MoveAnimationSpeed, from 0 to 1. Scales how much the head is steadied */
	float HeadSpeedAlpha = 0.0f;

	/** World time at which the current head twitch started */
	float HeadTwitchStartTime = -100.0f;

	/** World time at which the next head twitch starts */
	float NextHeadTwitchTime = 0.0f;

	/** Axis the current head twitch turns about, in component space */
	FVector HeadTwitchAxis = FVector::ForwardVector;

public:

	/** Constructor */
	AMonsterBase();

	/** Draws debug info */
	virtual void Tick(float DeltaTime) override;

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Passes hits on to OnHit. Monsters have no health, so the damage amount is never applied */
	virtual float TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	/** Returns the current behavior state */
	UFUNCTION(BlueprintPure, Category="Monster")
	EMonsterState GetState() const { return State; }

protected:

	/** Hides the placeholder body once a real one is set up */
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Called at a fixed interval on the server. Subclasses decide and run their state here */
	virtual void UpdateState() PURE_VIRTUAL(AMonsterBase::UpdateState, );
	/** Stops AI after the round result is finalized. */
	void UpdateStateIfPlaying();

	/** Called on the server when anything other than a monster damages us, such as a gunshot. Subclasses react here */
	virtual void OnHit(float Damage, AController* EventInstigator, AActor* DamageCauser) {}

public:

	/** Returns true if gunshots do something to this monster. Most monsters shrug them off */
	virtual bool ReactsToShots() const { return false; }

protected:

	/** Returns false to reject a candidate wander point */
	virtual bool IsWanderPointAllowed(const FVector& Point) const { return true; }

	/** Returns false to make this monster blind to a light source, both when it shines on us and when we see it */
	virtual bool IsLightSourceRelevant(const ULightSourceComponent* LightSource) const { return true; }

protected:

	/** Changes state, stopping any move in progress */
	void SetState(EMonsterState NewState);

	/** Runs the wander behavior: walk to a random point, wait, repeat */
	void TickWander();

	/** Same as TickWander, but picks points within a radius of a fixed origin */
	void TickWanderAround(const FVector& Origin, float Radius);

	/**
	 *  Walks towards the goal at the given speed.
	 *  Returns false once the move has ended: the goal was reached or we can't get any closer
	 */
	bool MoveToward(const FVector& Goal, float Speed, float AcceptanceRadius = 50.0f);

	/** Stops the move in progress */
	void StopMove();

	/** Returns true if a move is in progress */
	bool IsMoving() const;

	/** Moves the point onto the closest NavMesh location. Returns false if there is none nearby */
	bool ProjectToNav(FVector& InOutPoint, const FVector& Extent = FVector(300.0f, 300.0f, 1000.0f)) const;

	/** Returns true if the point is inside the sight cone with no obstacle in the way. With bIgnoreCone, only range and obstacles count. A positive Range replaces SightRange */
	bool CanSeePoint(const FVector& Point, const AActor* IgnoreActor = nullptr, bool bIgnoreCone = false, float Range = -1.0f) const;

	/** Returns every living player in sight */
	void GetVisiblePlayers(TArray<APawn*>& OutPlayers) const;

	/** Returns every light source shining on our body */
	void GetLightsShiningOnMe(TArray<ULightSourceComponent*>& OutLights) const;

	/** Sets what the debug target line points at */
	void SetDebugTarget(const FVector& Location);

	/** Removes the debug target line */
	void ClearDebugTarget();

	/**
	 *  Starts an attack: turns to face the aim location, winds up, damages everything in the arc in front, then cools down.
	 *  Only yaw is turned, and the direction stays fixed for the whole attack no matter what the target does
	 */
	void StartAttack(const FVector& AimLocation);

	/** Cancels the attack in progress. Damage that hasn't landed yet is discarded */
	void CancelAttack();

	/** Returns true while an attack is winding up or cooling down */
	bool IsAttacking() const { return bAttacking; }

	/** Returns the AI controller driving this monster */
	AAIController* GetAIController() const;

private:

	/** Called when the attack windup ends */
	void DealAttackDamage();

	/** Called when the attack cooldown ends */
	void FinishAttack();

	/** Called on every machine when an attack lands, so all players see it */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastAttackLanded(FVector_NetQuantizeNormal Direction);

	/** Picks a random reachable wander point within a radius of the origin */
	bool PickWanderPoint(const FVector& Origin, float Radius, FVector& OutPoint) const;
};
