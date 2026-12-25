#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Engine/NetSerialization.h"
#include "PlayerBodyPose.h"
#include "Interaction/Interactable.h"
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
	Calm,
	Alert
};

/**
 *  Base class for light-reactive monsters
 *  Runs a simple state machine on the server: wanders the NavMesh by default
 *  and provides sight, light detection and attack helpers for subclasses.
 *  Monsters have no hearing
 */
UCLASS(abstract)
class DIMHALLOW_API AMonsterBase : public ACharacter, public IInteractable
{
	GENERATED_BODY()

	/** Counts hunting and executing monsters for the playtest recording */
	friend class UPlaytestRecorderSubsystem;
	friend class FMonsterCombatSafetyTest;
	friend class FMonsterSwingBackTest;
	friend class FDeerExecutionTest;
	friend class FSpiderExecutionTest;

	/** Temporary body shape until a real mesh is available */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* PlaceholderMesh;

	/** Hidden copy of the body that plays the attack swing, so the upper body can swing while the legs keep walking or running */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* SwingPoseMesh;

	/**
	 *  Builds the navmesh around the monster while the game runs (the generated map is too big to build all of it,
	 *  and its modules only arrive at runtime). Tile radii are set on the component
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	class UNavigationInvokerComponent* NavInvoker;

protected:

	/** Walk speed while wandering */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Movement", meta = (ClampMin = 0, Units = "cm/s"))
	float WanderSpeed = 150.0f;

	/** Walk speed while chasing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Movement", meta = (ClampMin = 0, Units = "cm/s"))
	float ChaseSpeed = 1035.0f;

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

	/** Damage dealt by each attack. For a monster with an execution, a hit the player survives only hurts them, and the hit that would bring them to 0 is the execution */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Attack", meta = (ClampMin = 0))
	float AttackDamage = 25.0f;

	/** Health the monster starts with. Shotgun pellets wear it down and it collapses dead at zero */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Health", meta = (ClampMin = 1))
	float MaxHealth = 300.0f;

	/** How long a hit that doesn't kill stops the monster in its tracks, for monsters without a flinch clip. With one, it stops for the clip's length instead */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Health", meta = (ClampMin = 0, Units = "s"))
	float ShotStunDuration = 0.6f;

	/** Whether a hit taken while just wandering makes the monster swing once towards where the blow came from as soon as the flinch is over, then wander on without giving chase. A monster already hunting just keeps hunting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Health")
	bool bSwingBackWhenHit = true;

	/** Share of their maximum health a player loses when a hit makes the monster let go of them mid-execution.
	 *  If they have no more than that left, they are downed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Health", meta = (ClampMin = 0, ClampMax = 1))
	float ExecutionBreakDamageRatio = 0.5f;

	/** After a stun wears off, hits only take health for this long: no flinch and no new stun, so it can't be kept down for good. A hit still frees someone it is executing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Health", meta = (ClampMin = 0, Units = "s"))
	float StunImmuneTime = 0.5f;

	/** How hard a hit pushes the monster away from the shooter */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Health", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float ShotKnockbackSpeed = 350.0f;

	/** Played once when the monster dies, holding its last frame. Without one the body goes limp if it has a physics asset, or tips over */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Health")
	TObjectPtr<UAnimSequence> DeathAnimation;

	/** How long a body without a death animation or physics asset takes to tip over */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Health", meta = (ClampMin = 0.05, Units = "s"))
	float TipOverTime = 0.7f;

	/** Fastest a limp body may be pushed out of the ground or out of itself when it goes slack. Keeps a ragdoll from popping into the air */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Health", meta = (ClampMin = 0, Units = "cm/s"))
	float RagdollMaxDepenetrationSpeed = 40.0f;

	/** How long after going limp the body's parts are held to RagdollMaxSettleSpeed, while it finds its feet on the ground */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Health", meta = (ClampMin = 0, Units = "s"))
	float RagdollSettleTime = 0.6f;

	/** Fastest any part of a limp body may move while it settles. A body that starts with its joints bent past their limits would otherwise spring up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Health", meta = (ClampMin = 0, Units = "cm/s"))
	float RagdollMaxSettleSpeed = 200.0f;

	/** World time the body went limp, or negative while it hasn't */
	float RagdollStartTime = -1.0f;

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
	float SightRange = 2500.0f;

	/** Half angle of the sight cone. 90 sees everything in front (180 degrees across), 130 sees 260 degrees across, leaving a blind spot behind */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sight", meta = (ClampMin = 0, ClampMax = 180, Units = "deg"))
	float SightHalfAngle = 130.0f;

	/** Time interval between sight, light and state updates */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sight", meta = (ClampMin = 0.01, Units = "s"))
	float PerceptionInterval = 0.15f;

	/**
	 *  A monster wandering, calm or lingering farther than this from every player updates only every FarThinkInterval, to spare the host.
	 *  Keep it beyond the longest sight range (a light seeker sees lights 90 m away), so nothing a player does is noticed later
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sight", meta = (ClampMin = 0, Units = "cm"))
	float FarThinkDistance = 10000.0f;

	/** Time interval between state updates of a calm monster farther than FarThinkDistance from every player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sight", meta = (ClampMin = 0.01, Units = "s"))
	float FarThinkInterval = 0.6f;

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

	/** If true, standing still while chasing or attacking plays the idle instead of pausing the run. For runs that leave the ground, like a gallop, which would otherwise freeze in mid air */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation")
	bool bIdleWhenStoppedHunting = false;

	/** How long the body takes to blend from one animation into the next, such as from the walk into the idle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation", meta = (ClampMin = 0, Units = "s"))
	float AnimationBlendTime = 0.3f;

	/** How long the body takes to blend into the flinch clip when hit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hit", meta = (ClampMin = 0, Units = "s"))
	float HitReactBlendInTime = 0.15f;

	/** How long the body takes to blend from the flinch back into walking or standing, so the recovery doesn't snap */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hit", meta = (ClampMin = 0, Units = "s"))
	float HitReactBlendOutTime = 0.6f;

	/** If true, the clips play exactly as made: none of the code-driven posture on top (hunch, steadied walk, head look-around and twitches, chase arm reach, jaw, alert head turn). The attack clip still blends onto the upper body */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation")
	bool bPlayClipsAsMade = false;

	/** Looping walk for moving slowly while not chasing. MoveAnimation takes over when chasing or above WalkMaxSpeed. Leave empty to always use MoveAnimation */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Walk")
	TObjectPtr<UAnimSequence> WalkAnimation;

	/** Move speed at which the walk plays at its normal rate */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Walk", meta = (ClampMin = 1, Units = "cm/s"))
	float WalkAnimationSpeed = 150.0f;

	/** Looping animation for standing still while not chasing, played at its normal rate. Takes the same posture as the walk. Leave empty to pause the walk instead */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Walk")
	TObjectPtr<UAnimSequence> IdleAnimation;

	/** Time after an attack starts when the monster takes in what's around it again and can change course, while the swing plays out on the upper body */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Attack", meta = (ClampMin = 0, Units = "s"))
	float AttackResumeDelay = 0.75f;

	/** How far ahead, at least, a monster keeps going while it swings */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Attack", meta = (ClampMin = 0, Units = "cm"))
	float AttackCarryDistance = 200.0f;

	/** How long the monster stands still, snapping its head round and roaring, when it first notices something to hunt */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert", meta = (ClampMin = 0, Units = "s"))
	float AlertDuration = 1.3f;

	/** How long the head takes to snap round to what it noticed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert", meta = (ClampMin = 0.01, Units = "s"))
	float AlertHeadTurnTime = 0.12f;

	/** Furthest the head turns left or right towards what it noticed; the body stays facing the way it was */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert", meta = (ClampMin = 0, ClampMax = 120, Units = "deg"))
	float AlertMaxHeadYaw = 90.0f;

	/** Time into the alert when the roar starts and the eyes light up */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert", meta = (ClampMin = 0, Units = "s"))
	float AlertRoarDelay = 0.25f;

	/** How far the jaw opens while roaring */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float AlertJawOpen = 18.0f;

	/** Played where the monster stands when it starts the hunt */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert")
	TObjectPtr<class USoundBase> AlertSound;

	/** How loud the roar, the cry on setting off after a player and the cry on fleeing are */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert", meta = (ClampMin = 0))
	float AlertSoundVolume = 1.6f;

	/** Radius at which players stop hearing the roar */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert", meta = (ClampMin = 1, Units = "cm"))
	float AlertSoundRadius = 7000.0f;

	/** Footsteps looped while the monster moves. Left empty for a monster that moves without a sound */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound")
	TObjectPtr<class USoundBase> MoveSound;

	/** Radius at which players stop hearing the footsteps */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 1, Units = "cm"))
	float MoveSoundRadius = 2000.0f;

	/** Volume of the footsteps */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0, ClampMax = 1))
	float MoveSoundVolume = 0.33f;

	/** Slowest movement that makes footsteps */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0, Units = "cm/s"))
	float MoveSoundMinSpeed = 50.0f;

	/** Plays the footsteps on this machine, made the first time the monster moves */
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> MoveAudio;

	/** Single footsteps, one picked at random each time a foot comes down. Used instead of MoveSound when set */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound")
	TArray<TObjectPtr<class USoundBase>> FootstepSounds;

	/** Bones at the ends of the legs. A step sounds when one of them comes down to the bottom of its swing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound")
	TArray<FName> FootstepBones = { TEXT("ball_l"), TEXT("ball_r") };

	/** Fewest seconds between two steps, so many legs coming down together don't clatter */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0, Units = "s"))
	float FootstepMinGap = 0.12f;

	/** How far a foot has to lift between two steps for the next landing to count */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0, Units = "cm"))
	float FootstepMinLift = 3.0f;

	/** Time between steps when the feet can't be followed, such as with no animated body */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0.05, Units = "s"))
	float FootstepFallbackInterval = 0.4f;

	/** How far each step's pitch strays at random, so they don't all sound the same */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0, ClampMax = 0.5))
	float FootstepPitchVariation = 0.08f;

	/** Played as the swing starts, whether or not it hits anyone */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound")
	TObjectPtr<class USoundBase> AttackSound;

	/** Radius at which players stop hearing the swing, the execution and the bite */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 1, Units = "cm"))
	float AttackSoundRadius = 2500.0f;

	/** Cry heard as the monster sets off after a player it spotted, for a monster that doesn't stop for an alert first */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound")
	TObjectPtr<class USoundBase> ChaseSound;

	/** Cry heard as the monster turns to flee, such as from light */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound")
	TObjectPtr<class USoundBase> FleeSound;

	/** Short groan heard when a hit makes the monster flinch. Not played for hits while it is already stunned */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound")
	TObjectPtr<class USoundBase> HitSound;

	/** Long cry heard as the monster dies */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound")
	TObjectPtr<class USoundBase> DeathSound;

	/** Radius at which players stop hearing the hit groan and the death cry */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 1, Units = "cm"))
	float HurtSoundRadius = 3500.0f;

	/** Played as the execution starts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	TObjectPtr<class USoundBase> ExecuteSound;

	/** Volume ExecuteSound plays at */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 2))
	float ExecuteSoundVolume = 1.0f;

	/** Shrieks of which one, picked at random, is heard the moment a player is caught, on top of ExecuteSound */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	TArray<TObjectPtr<class USoundBase>> ExecuteScreamSounds;

	/** Volume the shriek plays at. A little under full, as the jump scare was too loud */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 2))
	float ExecuteScreamVolume = 0.85f;

	/** Played the moment the jaw snaps shut on the caught player's head. Left empty for a monster that doesn't bite */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	TObjectPtr<class USoundBase> ExecuteBiteSound;

	/** Time into the execution the bite sound plays. Below 0 means the moment the jaw closes on the head */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (Units = "s"))
	float ExecuteBiteSoundTime = -1.0f;

	/** If true, the body's material has an EyeGlow parameter that lights the eyes up while hunting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert")
	bool bGlowingEyes = false;

	/** How bright the eyes glow while hunting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert", meta = (ClampMin = 0))
	float EyeGlowIntensity = 40.0f;

	/** Colour the eye glows while hunting, set on the material's EyeGlowColor and EyeBulbColor */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert")
	FLinearColor EyeGlowColor = FLinearColor(1.0f, 0.0f, 0.0f);

	/** Where the glowing eye is, in the body's rest pose. A faint red light sits just in front of it, like a bulb behind glass */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert")
	FVector EyeLocation = FVector::ZeroVector;

	/** Brightness of a red light the eye throws on the face and nearby. 0 keeps the glow on the eye alone. Not a light monsters notice */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert", meta = (ClampMin = 0, Units = "Candela"))
	float EyeLightIntensity = 2.0f;

	/** Reach of that light */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert", meta = (ClampMin = 1, Units = "cm"))
	float EyeLightRadius = 250.0f;

	/** Where that light sits from EyeLocation, in the body's rest pose (+Y ahead, +Z up). Keep it off the head so it lights what the eyes look at */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert", meta = (Units = "cm"))
	FVector EyeLightOffset = FVector(0.0f, 14.0f, 6.0f);

	/** How fast the eyes light up and go out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert", meta = (ClampMin = 0.1))
	float EyeFadeSpeed = 6.0f;

	/** The eyes only show to a player whose view is this close, so they cannot be spotted from far off. 0 shows them at any distance */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert", meta = (ClampMin = 0, Units = "cm"))
	float EyeShowDistance = 0.0f;

	/** Past EyeShowDistance the eyes fade out over this much further distance */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Alert", meta = (ClampMin = 1, Units = "cm"))
	float EyeShowFadeDistance = 300.0f;

	/** A player this close to the body, on top of the two capsules touching, is attacked at once. A monster with an execution grabs them straight away */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Attack", meta = (ClampMin = 0, Units = "cm"))
	float TouchAttackMargin = 12.0f;

	/** Bone the attack swing takes over from, with everything above it. The legs below keep walking or running */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Attack")
	FName AttackUpperBodyBone = TEXT("spine_01");

	/** If true, the attack clip plays on the whole body for its full length instead of being blended onto the upper body over the walk or run, and the body stays where it is while it plays. For a clip whose legs and hips are part of the move, such as a pounce */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Attack")
	bool bFullBodyAttackAnimation = false;

	/** How long the upper body takes to blend into and out of the swing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Attack", meta = (ClampMin = 0.01, Units = "s"))
	float AttackSwingBlendTime = 0.15f;

	/** Swing played once per attack on the upper body. Leave empty to attack without an animation */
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

	/** Played instead of the rest of the swing when the attack catches a player: grabs the shoulders and bites the head. The player is downed at the end. Leave empty to damage on hit instead */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	TObjectPtr<UAnimSequence> ExecuteAnimation;

	/** How fast ExecuteAnimation plays */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0.1))
	float ExecuteAnimationRate = 0.55f;

	/** How long the jaw stays shut on the player's head before the monster lets go and the player is downed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "s"))
	float ExecuteBiteHold = 0.2f;

	/** How far in front the grabbed player is held, between the two actors' centres */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float ExecuteHoldDistance = 125.0f;

	/** Room needed above the standing body to execute. With less, or with the held player's spot blocked, the player is downed with a blow instead */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float ExecuteHeadroom = 30.0f;

	/** How close the grabbed player is pulled in to the body while the head rears up and comes down, so the neck doesn't have to stretch */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float ExecutePullDistance = 62.0f;

	/** Furthest the head may be moved off the neck to reach the player's head. Pulling the player in does the rest */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float ExecuteMaxHeadReach = 16.0f;

	/** How far the chest bends down towards the player while the mouth comes down over their head, so the reach comes from the body rather than the neck */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float ExecuteEngulfBend = 12.0f;

	/** How far above the middle of the player's head the bite closes, so the mouth takes the head rather than the chest */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (Units = "cm"))
	float ExecuteBiteHeight = 12.0f;

	/** Time into the execution when the head starts rearing up for the bite, once the hands have a hold of the shoulders */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "s"))
	float ExecuteBiteStart = 0.9f;

	/** How fast the jaw snaps shut in the single bite once the mouth is over the player's head */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0.01, Units = "s"))
	float ExecuteBiteCloseTime = 0.15f;

	/** Where each elbow points while the hands hold the player's shoulders, from its shoulder. X points away from the body, Y forward, Z up. Down, as if pulling the player in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	FVector ExecuteElbowHint = FVector(35.0f, 10.0f, -60.0f);

	/** How wide the jaw gapes before the bite */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float ExecuteJawOpen = 45.0f;

	/** How far the head presses down as the jaw snaps shut, so the bite reads as clamping down rather than the head lifting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float ExecuteBiteLunge = 10.0f;

	/** Bone in the middle of the open mouth. The head moves so this closes over the player's head */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	FName ExecuteMouthBone = TEXT("Bone_022");

	/** How much of the way the mouth closes over the player's head. 1 puts the player's head right in the middle of the mouth */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 1.5))
	float ExecuteMouthReach = 1.0f;

	/** How long the head rears up with the jaw gaping before coming down over the player's head */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0.01, Units = "s"))
	float ExecuteRearTime = 0.9f;

	/** How far the head tips up while rearing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float ExecuteRearAngle = 40.0f;

	/** How high above the player's head the mouth is held while rearing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float ExecuteRearHeight = 25.0f;

	/** How far back from the player's face the mouth is held while rearing, so the grabbed player can look up into it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float ExecuteRearStandOff = 20.0f;

	/** How long the mouth takes to come down over the player's head after rearing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0.01, Units = "s"))
	float ExecuteEngulfTime = 0.65f;

	/** Brightness of the light on the face that only the grabbed player sees, so the mouth shows even in the dark */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "Candela"))
	float ExecuteFaceLightIntensity = 25.0f;

	/** Reach of that face light */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 1, Units = "cm"))
	float ExecuteFaceLightRadius = 220.0f;

	/** Colour of that face light */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	FLinearColor ExecuteFaceLightColor = FLinearColor(1.0f, 0.85f, 0.75f);


	/** Bone on the player the left hand grabs. The monster faces the player, so this is the player's right shoulder */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	FName ExecuteGrabBoneLeft = TEXT("upperarm_r");

	/** Bone on the player the right hand grabs */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	FName ExecuteGrabBoneRight = TEXT("upperarm_l");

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

	/** How far the head dips while hunting, as if lowering it to charge. Half bends the HuntNeckBones, half tips the head itself */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Head", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float HuntHeadDip = 0.0f;

	/** Neck bones that share the hunting dip */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Head")
	TArray<FName> HuntNeckBones;

	/** How fast the head dips when the hunt starts and comes back up after. Higher is snappier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Head", meta = (ClampMin = 0))
	float HuntHeadDipSpeed = 4.0f;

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

	/** Axis of the jaw bone's own space that the jaw hinges about. Turning about it the negative way opens the mouth */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Mouth")
	FVector JawHingeAxis = FVector::XAxisVector;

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
	bool bShowDebug = false;

	/** If true, draws the monster type above the head even while the rest of the debug info is hidden. Not drawn in shipping builds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Debug")
	bool bShowName = false;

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

	/** Where the attack in progress started. The hit sweeps the path run from here, so a fast monster doesn't run past and miss */
	FVector AttackStartLocation = FVector::ZeroVector;

	/** If true, we're walking towards a wander point */
	bool bWanderMoving = false;

	/** World time at which the next wander move may start */
	float NextWanderTime = 0.0f;

	/** Point wandering is centred on while the encounter director steers this monster between zones */
	FVector WanderAnchor = FVector::ZeroVector;

	/** If true, WanderAnchor is used instead of the body's position */
	bool bHasWanderAnchor = false;

	/** If true, LastMoveGoal holds the destination of the current move */
	bool bHasMoveGoal = false;

	/** Destination of the last requested move */
	FVector LastMoveGoal = FVector::ZeroVector;

	/** Perception update timer */
	FTimerHandle PerceptionTimer;

	/** Time of the last state update, used to slow down calm monsters far from every player */
	double LastThinkTime = -1.0;

	/** Returns true if the monster is calm and farther than FarThinkDistance from every player */
	bool IsCalmAndFar() const;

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

	/** Starts the footsteps when the monster moves and fades them out when it stops */
	void UpdateMoveSound();

	/** Plays the footsteps again from the start while the monster keeps moving, so the sound need not be a looping asset */
	UFUNCTION()
	void OnMoveAudioFinished();

	/** One leg end being followed for its footsteps: its height last frames, the lowest and highest it has been lately */
	struct FFootTrack
	{
		float Prev = 0.0f;
		float PrevPrev = 0.0f;
		float Low = 0.0f;
		float High = 0.0f;
		bool bLifted = false;
		bool bStarted = false;
	};

	/** The leg ends' tracks, in the order of FootstepBones */
	TArray<FFootTrack> FootTracks;

	/** When the last footstep sounded, so steps keep their minimum gap */
	float LastFootstepTime = -100.0f;

	/** Plays a single footstep whenever a foot comes down while moving. Every machine with sound */
	void UpdateFootsteps();

	/** How fast the remembered range a foot moves through shrinks back, so a change of gait is picked up */
	UPROPERTY(EditAnywhere, Category="Monster|Sound", meta = (ClampMin = 0, Units = "cm/s"))
	float FootstepRangeForgetRate = 3.0f;

	/** Plays one of the footstep sounds where the given bone is (or at the feet) */
	void PlayFootstep(FName Bone);

public:
	/** Dresses Target as this kind of monster standing idle (body, materials, size, idle animation), for a look-alike with no behavior
	 *  such as a fear hallucination. Target sits on a component at the capsule's center. Returns the capsule half height, or a negative value if Class has no body */
	static float SetupLookalike(TSubclassOf<AMonsterBase> Class, USkeletalMeshComponent* Target);

	/** The sound a look-alike of this kind makes when it shows itself: the monster's alert cry, else its moving sound */
	static class USoundBase* GetLookalikeSound(TSubclassOf<AMonsterBase> Class);

	/** Plays a sound on this machine where the monster is, fading out over the radius. Does nothing on a dedicated server */
	void PlayMonsterSound(class USoundBase* Sound, float Radius, float Volume = 1.0f, FName Bone = NAME_None, float PitchVariation = 0.0f);

private:
	/** Bite timer for this execution on this machine */
	FTimerHandle ExecuteBiteSoundTimer;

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

	/** If true, the execution is playing on the whole body */
	bool bPlayingAttack = false;

protected:

	/** Where the monster noticed something, which the head snaps round to during the alert. Replicated with the state */
	UPROPERTY(Replicated)
	FVector_NetQuantize AlertLocation;

	/** Server: world time at which the alert ends */
	float AlertEndTime = 0.0f;

	/** World time at which the alert started on this machine */
	float AlertStartTime = -100.0f;

	/** State seen last frame on this machine, to start the roar when the alert begins */
	EMonsterState SeenState = EMonsterState::Wander;

	/** How lit the eyes are right now */
	float EyeAlpha = 0.0f;

	/** Body material the eye glow is set on, made in BeginPlay for a monster with bGlowingEyes */
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> EyeMaterial;

	/** Light in front of the glowing eye */
	UPROPERTY(Transient)
	TObjectPtr<class UPointLightComponent> EyeLight;

	/** Server: stops in place, snaps the head round to Location and roars, before the hunt goes on */
	void StartAlert(const FVector& Location);

	/** Returns true while the alert plays out */
	bool IsAlerting() const { return State == EMonsterState::Alert; }

	/** Returns true while hunting: alerted, chasing, attacking or executing. The eyes glow red the whole time */
	bool IsHunting() const;

	/** Lights the eyes up or puts them out */
	void UpdateEyes(float DeltaSeconds);

	/** Turns the head round to the alert location */
	void ApplyAlertHead(TArray<FTransform>& Pose);

private:

	/** World time at which the last attack started, for the cooldown between attacks */
	float LastAttackStartTime = -100.0f;

	/** If true, the swing is playing on the upper body; how much of it shows, blended in and out */
	bool bSwinging = false;
	float SwingAlpha = 0.0f;

	/** Puts the swing from SwingPoseMesh on the upper body */
	void ApplyUpperBodySwing(TArray<FTransform>& Pose);

	/** Server: attacks a player touching the body, in any state */
	void CheckTouchAttack();

	/** Where the monster stood at the last touch check, so a fast monster on a slow frame still touches players it passed */
	FVector LastTouchCheckLocation = FVector::ZeroVector;

	/** If true, LastTouchCheckLocation is set */
	bool bHasTouchCheckLocation = false;

	/** A move between two touch checks longer than this is a teleport (dropping from a perch, being put back after a snag), not ground it ran over */
	UPROPERTY(EditAnywhere, Category="Monster|Attack", meta = (ClampMin = 0, Units = "cm"))
	float TouchSweepMaxDistance = 1000.0f;

protected:

	/** Resizes the capsule at a BodyScale of 1, for bodies shaped unlike a person. Call from the constructor */
	void SetBaseCapsuleSize(float Radius, float HalfHeight);

	/** Played on the whole body for HitReactDuration when hit. Leave empty for no flinch */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hit")
	TObjectPtr<UAnimSequence> HitReactAnimation;

	/** How long the flinch shows before the body goes back to moving */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hit", meta = (ClampMin = 0, Units = "s"))
	float HitReactDuration = 0.5f;

	/** Play rate of the flinch */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hit", meta = (ClampMin = 0.1))
	float HitReactRate = 1.0f;

	/** Counts flinches. Replicated so every machine plays each one from the start */
	UPROPERTY(ReplicatedUsing = OnRep_HitReactCount)
	uint8 HitReactCount = 0;

	/** World time at which the current flinch started on this machine */
	float HitReactStartTime = -100.0f;

	/** If true, the flinch has to start again from its first frame */
	bool bRestartHitReact = false;

	/** Starts the flinch on clients */
	UFUNCTION()
	void OnRep_HitReactCount();

	/** Server: plays the flinch on every machine */
	void StartHitReact();

	/** If true, the flinch clip goes forward to HitReactRewindDepth and then back the same way to its first frame over HitReactDuration, instead of playing on. For a clip that only starts the right way, such as the start of a death */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hit")
	bool bHitReactRewinds = false;

	/** How far into the clip a rewinding flinch goes before coming back */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hit", meta = (ClampMin = 0, Units = "s", EditCondition = "bHitReactRewinds"))
	float HitReactRewindDepth = 0.3f;

	/** How long the flinch clip shows, 0 without one. A hit stuns the monster for exactly this long */
	float GetHitReactTime() const { return HitReactAnimation ? HitReactDuration : 0.0f; }

	/** Returns true while the flinch is showing */
	bool IsHitReacting() const { return HitReactAnimation && GetWorld()->GetTimeSeconds() - HitReactStartTime < HitReactDuration; }

	/** How far a hit steps the monster back while the flinch plays, instead of the shot knockback. 0 keeps the knockback.
	 *  Match the step in the clip, whose own root movement should be flattened so the body doesn't snap back when it ends */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hit", meta = (ClampMin = 0, Units = "cm"))
	float HitStepBack = 0.0f;

	/** How long after the hit the step back starts, as in the clip */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hit", meta = (ClampMin = 0, Units = "s"))
	float HitStepDelay = 0.2f;

	/** How long the step back takes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation|Hit", meta = (ClampMin = 0.05, Units = "s"))
	float HitStepTime = 0.8f;

	/** Server: flat direction the last hit pushed the monster */
	FVector HitStepDirection = FVector::ZeroVector;

	/** Server: how far along the step back the monster has moved */
	float HitStepped = 0.0f;

	/** Server: moves the monster along its step back */
	void UpdateHitStep();

public:
	/** Test only: winds the last hit reaction (flinch clip, rearing) to how it looks Since seconds after the hit. For frame by frame captures with time stopped */
	UFUNCTION(BlueprintCallable, Category="Monster|Test")
	virtual void TestShowHitReactionAt(float Since);

	/** Development only (server): starts executing Victim right away, as if it had touched them */
	UFUNCTION(BlueprintCallable, Category="Monster|Test")
	void TestExecute(APawn* Victim);

protected:

protected:

	/** Counts attacks. Replicated so every machine plays the swing from the start for each one, even back to back */
	UPROPERTY(ReplicatedUsing = OnRep_AttackCount)
	uint8 AttackCount = 0;

	/** World time at which the current swing started */
	float AttackAnimationStartTime = -100.0f;

	/** Start time of the swing the body is already playing, so a full body attack restarts for each new swing */
	float PlayedSwingStartTime = -100.0f;

	/** Player being executed. Replicated so every machine plays the grab and the bite on the right player */
	UPROPERTY(ReplicatedUsing = OnRep_ExecuteVictim)
	TObjectPtr<APawn> ExecuteVictim;

	/** Starts the grab on clients */
	UFUNCTION()
	void OnRep_ExecuteVictim();

	/** Plays the grab and the bite */
	void PlayExecuteAnimation();

	/** World time at which the current execution started on this machine */
	float ExecuteStartTime = -100.0f;

	/** Server: grabs the player, pulls them in front and plays the execution */
	void StartExecution(APawn* Victim);

	/** Server: lets go and downs the player */
	void FinishExecution();

	/** Drags the grabbed player in towards the body as the head comes down. The base version runs on the server only */
	virtual void UpdateExecutionHold();

	/** Server: lets go without hurting, such as when the round ends mid-execution */
	void ReleaseExecution();

	/** Server: called right after a player is grabbed for the execution */
	virtual void OnExecutionGrab(class ADimhallowCharacter* Victim) {}

	/** Server: called right before the grabbed player is let go, whether downed or not */
	virtual void OnExecutionRelease(class ADimhallowCharacter* Victim) {}

	/** Where each hand grabs the player this frame, in the body's component space. Valid while bGrabbing */
	FVector GrabTargets[2];
	bool bGrabbing = false;

	/** Rears the head up and brings the mouth down over the player's head in one bite */
	void ApplyChewPose(TArray<FTransform>& Pose);

	/** Poses the body for the execution on every machine, after the animation. The base version is the bite (ApplyChewPose) */
	virtual void ApplyExecutionPose(TArray<FTransform>& Pose) { ApplyChewPose(Pose); }

	/** Extra pose on top of everything else while not executing, such as a monster that moves strangely while chasing. Runs on every machine */
	virtual void ApplyChasePose(TArray<FTransform>& Pose) {}

	/** Pose changes laid on a dead body in place of the living ones, such as arms curling as it dies */
	virtual void ApplyDeadPose(TArray<FTransform>& Pose) {}

	/** How long a freshly killed body thrashes before it goes limp. 0 goes limp at once */
	virtual float GetDeathThrashTime() const { return 0.0f; }

	/** World time this body died on this machine, or negative */
	float DeathStartTime = -1.0f;

	/** Waits out the death throes before the body goes limp */
	FTimerHandle DeathRagdollTimer;

	/** Lets the body go limp once the death throes are over */
	void FinishDeathThrash() { StartRagdoll(); }

	/** Every machine: bends the body forward at the waist so the head stays under a doorway or a low ceiling while squeezed */
	virtual void ApplyDuckPose(TArray<FTransform>& Pose);

	/** Returns true while this machine is playing the attack animation */
	bool IsPlayingAttack() const { return bPlayingAttack; }

	/** Returns true while a whole body clip plays whose feet should stay on the ground: the execution or the flinch */
	bool PlantsFeet() const { return bPlayingAttack || IsHitReacting(); }

	/** Returns the height the body has to stay under right now, in cm above its feet, or 0 at full size */
	float GetSqueezeHeight() const { return static_cast<float>(SqueezeSize.Y) * 2.0f; }

	/** Multiplies the move animation's play rate, such as to freeze it for a stutter. 1 leaves it as the speed sets it */
	virtual float GetMoveAnimationRateScale() const { return 1.0f; }

	/** Animation that takes over from idling, walking and running while it returns one, such as climbing. Runs on every machine */
	virtual UAnimSequence* GetPostureAnimation(float& OutPlayRate) const { return nullptr; }

	/** Returns false while players touching the body shouldn't be attacked, such as while the body is somewhere the capsule isn't */
	virtual bool CanTouchAttack() const { return true; }

	/** Moves every bone below Bone the same way Bone moved, from Before to where it is now in a component-space pose */
	static void CarryPoseChildren(const FReferenceSkeleton& Skeleton, TArray<FTransform>& Pose, int32 Bone, const FTransform& Before);

	/** Component-space rest transform of a bone, from the reference pose */
	static FTransform GetRestComponentTransform(const FReferenceSkeleton& Skeleton, int32 Bone);

	/** Time into the execution at which the execution animation stops and holds its pose */
	virtual float GetExecuteFreezeTime() const { return GetExecuteEngulfedTime(); }

	/** Turns a bone of a component-space pose about its own root and carries everything below it along */
	static void TurnPoseBone(const FReferenceSkeleton& Skeleton, TArray<FTransform>& Pose, int32 Bone, const FQuat& Turn);

	/** Reference pose of a bone in component space */
	static FTransform GetRefComponentTransform(const FReferenceSkeleton& Skeleton, int32 Bone);

public:

	/** World location of the middle of the mouth */
	FVector GetMouthLocation() const;

	/** Seconds since the current execution started on this machine, or a negative number when there is none */
	virtual float GetExecuteTime() const { return ExecuteVictim ? GetWorld()->GetTimeSeconds() - ExecuteStartTime : -1.0f; }

	/** Time into the execution when the mouth starts coming down over the player's head */
	float GetExecuteDescendTime() const { return ExecuteBiteStart + ExecuteRearTime; }

	/** Whole length of the execution: grab, rear up, come down over the head, one bite, then let go */
	virtual float GetExecuteDuration() const { return GetExecuteEngulfedTime() + ExecuteBiteCloseTime + ExecuteBiteHold; }

	/** Where the grabbed player's eyes look during the execution */
	virtual FVector GetExecuteLookTarget() const { return GetMouthLocation(); }

	/** True when the grabbed player's screen should go black now, given where their eyes are. The base version blacks out as the mouth closes over the head */
	virtual bool ShouldBlackOutVictim(const FVector& Eyes) const;

	/** True when the grabbed player is lifted off the ground and hangs limp, such as on the deer's antlers */
	virtual bool HangsVictim() const { return false; }

	/** How the grabbed player's body folds and hangs while HangsVictim is true */
	virtual PlayerBodyPose::FHangSettings GetVictimHangSettings() const { return PlayerBodyPose::FHangSettings(); }

	/** How limp the grabbed player hangs right now, 0 to 1. Only used when HangsVictim is true */
	virtual float GetVictimHangAlpha() const { return 0.0f; }

	/** How far the grabbed player's view tips sideways right now, in degrees, such as while being shaken */
	virtual float GetExecuteViewRoll() const { return 0.0f; }

	/** True while the grabbed player's view is stuck to the monster's head, so the head holds still in the middle of their screen */
	virtual bool LocksVictimView() const { return false; }

	/** World rotation the grabbed player's view is stuck to while LocksVictimView is true, such as the head bone */
	virtual FQuat GetVictimViewAnchor() const { return GetActorQuat(); }

	/** True once the grabbed player has settled onto the monster, from when their view also turns with the head so it always looks the same on screen */
	virtual bool IsVictimViewSettled() const { return LocksVictimView(); }

	/** World location the grabbed player's view centres on when it gets stuck, such as the middle of the head */
	virtual FVector GetVictimViewCentre() const { return GetActorLocation(); }

	/** How strongly the grabbed player's screen flashes red right now, 0 to 1, such as when they are run through */
	virtual float GetVictimHurtFlash() const { return 0.0f; }

	/** Time into the execution when the mouth has finished coming down over the player's head */
	float GetExecuteEngulfedTime() const { return ExecuteBiteStart + ExecuteRearTime + ExecuteEngulfTime; }

	/** Turns on the face light on the grabbed player's own machine, or off */
	void SetExecuteFaceLight(bool bOn);

protected:

	/** Light on the face seen only by the grabbed player. Made on their machine alone */
	UPROPERTY(Transient)
	TObjectPtr<class UPointLightComponent> ExecuteFaceLight;

	/** Starts the swing on clients */
	UFUNCTION()
	void OnRep_AttackCount();

	/** Lowers the hips during the attack when a leg can't reach the ground from where the swing put them */
	void LowerHipsToGround(TArray<FTransform>& Pose);

	/** Plays the attack swing from just before its hit, so the hit lines up with the end of the windup. Runs on every machine as the swing starts */
	virtual void PlayAttackAnimation();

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

	/** How long the current switch between clips takes to blend, chosen when the switch starts */
	float CurrentBlendTime = 0.3f;

	/** Slowly following local rotation of each steadied spine and arm bone while walking, which the swing is pulled towards */
	TArray<FQuat> SteadyBones;

	/** Moves one arm towards its reach. bLeft picks the side */
	void ApplyArmReach(TArray<FTransform>& Pose, bool bLeft);

	/** How far into the chasing reach the arms are, from 0 to 1 */
	float ArmReachAlpha = 0.0f;

	/** How far into the hunting head dip the body is, blended in and out */
	float HuntDipAlpha = 0.0f;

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

	/** Wears health down, stuns and pushes the monster back, then passes the hit on to OnHit. Kills it at zero health */
	virtual float TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	/** Returns the current behavior state */
	UFUNCTION(BlueprintPure, Category="Monster")
	EMonsterState GetState() const { return State; }

	/** Server: wander around this point instead of the body. The encounter director slides it from zone to zone,
	 *  so travel is just wandering whose centre moved and never looks like a monster marching to a destination */
	void SetWanderAnchor(const FVector& Anchor) { WanderAnchor = Anchor; bHasWanderAnchor = true; }

	/** Server: wander around the body again */
	void ClearWanderAnchor() { bHasWanderAnchor = false; }

	/** The point wandering is centred on right now */
	FVector GetWanderCentre() const { return bHasWanderAnchor ? WanderAnchor : GetActorLocation(); }

	/** True while the monster may be walked between zones: wandering or lingering, and not busy with its own gimmick.
	 *  Monsters with a gimmick that owns their position (hanging, carrying someone, clinging to a face) override this */
	virtual bool CanRoam() const { return State == EMonsterState::Wander || State == EMonsterState::Linger; }

	/** True while its navigation tiles may stop being built when every player is far away */
	virtual bool CanSleepNavigation() const { return CanRoam(); }

	/** False for monsters that belong to a place, such as a nest: they don't use up the encounter director's room for wandering monsters */
	virtual bool CountsTowardCap() const { return true; }

	/** Server: builds the navmesh around the monster, or stops. Without it the monster cannot walk, so
	 *  the encounter director only turns it off for monsters nobody is near enough to see */
	void SetNavigationBuilding(bool bBuild);

	/** True while the navmesh is being built around the monster */
	bool IsNavigationBuilding() const;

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

	/** If false the monster never pounds on a closed door and turns away from it */
	virtual bool CanBreakDoors() const { return true; }

	/** If true closed doors are left to the subclass, for example while carrying somebody off */
	virtual bool IgnoresDoors() const { return false; }

	/**
	 *  If true the monster turns the other rules round: it breaks the door in once it has pounded for DoorKnockTime,
	 *  unless light shines on it meanwhile, which drives it off the door at once
	 */
	virtual bool BreaksDoorUnlessLit() const { return false; }

	/** Server: called after the monster gave up on a door, so it forgets the noise or light behind it instead of coming straight back */
	virtual void OnGaveUpDoor() {}

	/** Server: the closed door into the room where Goal is, seen from the other side, or null */
	class ADoorActor* FindDoorInto(const FVector& Goal) const;

	/** Server: a noise or a light behind a closed door sends the monster to pound on it. Returns true if it does */
	bool GoKnockOnDoorInto(const FVector& Goal);

	/** Returns true if the building behind the door is lower inside than the body stands, so the monster neither breaks the door nor goes in */
	bool IsTooTallFor(const class ADoorActor* Door) const;

	/**
	 *  Server: returns true if there is room to stand at full height and hold the victim in front for an execution.
	 *  If the spot in front is blocked but the victim's own spot is free, the room can be made by stepping back; OutStand gets where to stand
	 */
	bool HasRoomToExecute(const APawn* Victim, FVector* OutStand = nullptr) const;

public:

	/** Server: returns true if the monster is after somebody and can see the doorway */
	bool CanWitnessDoor(const FVector& DoorCentre, const AActor* Door) const;

	/** Server: somebody this monster was after shut the door in its face. Sends it to the door */
	void OnDoorShut(class ADoorActor* Door);

protected:

	/** Time spent pounding on a door before giving up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Door", meta = (ClampMin = 0, Units = "s"))
	float DoorKnockTime = 5.0f;

	/** A monster that saw the door shut gives up if it can't get to it in this time */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Door", meta = (ClampMin = 0, Units = "s"))
	float DoorReachTime = 12.0f;

	/** Time between two blows on a door */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Door", meta = (ClampMin = 0.1, Units = "s"))
	float DoorKnockInterval = 0.9f;

	/** A door always holds at least this long, however much noise there is behind it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Door", meta = (ClampMin = 0, Units = "s"))
	float DoorMinHoldTime = 1.5f;

	/** A sound or a player's light this close behind the door gives the people inside away */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Door", meta = (ClampMin = 0, Units = "cm"))
	float DoorNoticeRadius = 1200.0f;

	/** Time the monster stays away after giving up on a door */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Door", meta = (ClampMin = 0, Units = "s"))
	float DoorGiveUpTime = 12.0f;

	/** How far away from the doorway the monster starts squeezing in to fit through it, measured from the body's edge */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Door", meta = (ClampMin = 0, Units = "cm"))
	float DoorSqueezeDistance = 250.0f;

	/** Room the monster needs above its head inside a building, on top of its height. A lower building is left alone: no breaking in, no going in */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Door", meta = (ClampMin = 0, Units = "cm"))
	float DoorInsideHeadroom = 20.0f;

	/** Within this distance of a building's door the monster also stoops under a low ceiling, such as a cabin's eaves */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Door", meta = (ClampMin = 0, Units = "cm"))
	float DoorCeilingCheckDistance = 2000.0f;

	/** Room left between the squeezed body and the door frame on every side */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Door", meta = (ClampMin = 0, Units = "cm"))
	float DoorSqueezeMargin = 5.0f;

	/** How far away from the door the monster wanders after giving up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Door", meta = (ClampMin = 0, Units = "cm"))
	float DoorGiveUpDistance = 2000.0f;

private:

	/** Capsule radius and half height while squeezing through a doorway too small for the body, or zero at full size */
	UPROPERTY(ReplicatedUsing=OnRep_SqueezeSize)
	FVector2D SqueezeSize = FVector2D::ZeroVector;

	UFUNCTION()
	void OnRep_SqueezeSize();

	/** Server: squeezes the body in near an open or broken doorway it doesn't fit through, and lets it out again once there is room */
	void UpdateDoorwaySqueeze();

	/** Every machine: sizes the capsule to SqueezeSize, or back to full size, keeping the feet on the floor */
	void ApplySqueeze();

	/** How far the head is lowered right now, easing towards what the squeeze asks for */
	float DuckDrop = 0.0f;

	/** Server: deals with a closed door in the way. Returns true while it keeps the monster busy, so UpdateState is skipped */
	bool HandleDoor();

	/** The closed door right in front of the monster on its way, or null */
	class ADoorActor* FindBlockingDoor() const;

	/** Returns true if somebody behind the door shows a light */
	bool IsLightBehindDoor() const;

	/** Returns true if the point is on the far side of the door being pounded on, within DoorNoticeRadius */
	bool IsBehindDoor(const FVector& Point) const;

	/** Listens for noise behind the door while pounding on it */
	void OnDoorSound(const struct FMonsterSound& Sound);

	/** Begins pounding on KnockedDoor */
	void StartKnocking();

	/** Stops pounding, without deciding what comes next */
	void StopKnocking();

	/** Leaves the door alone and wanders off for DoorGiveUpTime */
	void GiveUpDoor(const ADoorActor* Door);

	/** Door being run to or pounded on */
	TWeakObjectPtr<class ADoorActor> KnockedDoor;

	/** True once the monster stands at the door and pounds on it */
	bool bAtDoor = false;

	/** When the monster set off for the door */
	float DoorSeenTime = 0.0f;

	/** When the pounding began, and when the next blow lands */
	float KnockStartTime = 0.0f;
	float NextKnockTime = 0.0f;

	/** Set when somebody behind the door made a noise or showed a light */
	bool bDoorNoticed = false;

	/** The monster keeps away from DoorLeavePoint until this time */
	float DoorLeaveUntil = -1.0f;
	FVector DoorLeavePoint = FVector::ZeroVector;

	/** Subscription to noises while pounding */
	FDelegateHandle DoorSoundHandle;

protected:

	/** Called on the server when anything other than a monster damages us, such as a gunshot. Subclasses react here. Not called for hits while already stunned */
	virtual void OnHit(float Damage, AController* EventInstigator, AActor* DamageCauser) {}

	/** Whether a hit right now may be answered with one swing back once the flinch is over (bSwingBackWhenHit). Only while wandering or lingering, not executing. Subclasses add their own reasons not to */
	virtual bool CanSwingBack() const;

public:

	/** Returns true if a player who sees this monster right now gets frightened (UFearComponent). Dead ones and invisible ones don't frighten */
	virtual bool IsFrighteningToSee() const { return !bDead && !IsHidden(); }

	/** Returns true if gunshots do something to this monster: every living monster loses health to them */
	virtual bool ReactsToShots() const { return !bDead; }

	/** Returns true if a player's bare fist hurts this monster. The big ones don't even notice it */
	virtual bool IsHurtByPunch() const { return false; }

	/** Returns true once the monster has died. It lies where it fell */
	UFUNCTION(BlueprintPure, Category="Monster|Health")
	bool IsDead() const { return bDead; }

	// ---- 시체: 끌고 가서 쉘터의 큰 리프트에 팔 수 있습니다 ----

	/** What pressing E on the body does for the local player: drag it, let go, or help drag it. Empty while alive or for bodies that can't be sold */
	virtual FText GetInteractionText_Implementation() const override;

	/** Server: the player starts dragging the body, lets go, or starts or stops helping. Returns false if nothing happened */
	bool HandleDragRequest(class ADimhallowCharacter* Player);

	/** Server: lets go of the body for everyone dragging or helping */
	void ReleaseDrag();

	/** Returns how fast the people dragging this body may walk: slow alone, quicker with helpers */
	float GetDragMoveSpeed() const;

	/** Returns true if this body can be dragged and sold: dead, not sold yet, worth something, and the room sells bodies rather than trophies */
	bool CanBeSoldAsCorpse() const;

	/** Returns what the body sells for */
	int32 GetCorpseValue() const { return CorpseValue; }

	/** Returns the trophy left next to the body when it dies, or null if it drops nothing */
	TSubclassOf<class AValuableItem> GetDropItemClass() const { return DropItemClass; }

	/** Returns a point on the body: the dragged bone, or the body's first bone. The actor itself stays where the monster died */
	FVector GetCorpseLocation() const;

	/** Returns how far Point is from the nearest part of the body (any physics bone, or the actor while it isn't limp) */
	float GetDistanceToCorpse(const FVector& Point) const;

	/** Server: the body has been sold. Lets go of it and removes it */
	void MarkCorpseSold();

	/** Returns the health left */
	UFUNCTION(BlueprintPure, Category="Monster|Health")
	float GetHealth() const { return HitPoints; }

	/** Server: kills the monster outright */
	void Die();

protected:

	/** Called on the server once the monster has died, so a monster holding or carrying a player can let go */
	virtual void OnDied() {}

	/** Health left. Set to MaxHealth when play begins */
	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Monster|Health")
	float HitPoints = 300.0f;

	/** Set once the monster has died */
	UPROPERTY(ReplicatedUsing = OnRep_Dead)
	bool bDead = false;

	/** What the body sells for at the shelter's big lift. 0 means it can't be sold or dragged */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Corpse", meta = (ClampMin = 0))
	int32 CorpseValue = 100;

	/** Trophy left on the floor next to the body when the monster dies. None drops nothing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Drop")
	TSubclassOf<class AValuableItem> DropItemClass;

	/** How far (cm) from where the monster died the trophy is put down, tried first to last, so it isn't buried under the body */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Drop")
	TArray<float> DropItemRadii = { 90.0f, 140.0f, 50.0f, 0.0f };

	/** Server: puts the DropItemClass trophy on the floor next to the body */
	void SpawnDropItem();

	/** How close a player has to be to the body to grab it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Corpse", meta = (ClampMin = 0, Units = "cm"))
	float DragGrabDistance = 260.0f;

	/** How far behind the dragging player the grabbed part trails */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Corpse", meta = (ClampMin = 0, Units = "cm"))
	float DragTrailDistance = 110.0f;

	/** The grabbed part slips out of the hands when it ends up this far from the dragging player, and a helper this far away stops helping */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Corpse", meta = (ClampMin = 0, Units = "cm"))
	float DragBreakDistance = 450.0f;

	/** Walking speed of someone dragging the body alone */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Corpse", meta = (ClampMin = 0, Units = "cm/s"))
	float DragMoveSpeed = 160.0f;

	/** Extra walking speed for each player helping */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Corpse", meta = (ClampMin = 0, Units = "cm/s"))
	float DragHelperSpeedBonus = 60.0f;

	/** Fastest the body can be dragged, however many help */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Corpse", meta = (ClampMin = 0, Units = "cm/s"))
	float DragMaxMoveSpeed = 260.0f;

	/** Most people who can help the one dragging */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Corpse", meta = (ClampMin = 0))
	int32 MaxDragHelpers = 3;

	/** How hard the grabbed part is pulled toward the hands: the gap closes at this many times its length a second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Corpse", meta = (ClampMin = 0))
	float DragPullStrength = 6.0f;

	/** How quickly the rest of the body takes on the grabbed part's speed, per second. Higher drags heavy bodies along more stiffly */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Corpse", meta = (ClampMin = 0))
	float DragBodyFollow = 3.0f;

	/** Upward speed given to the grabbed part when it is stuck against a step, so it is lifted over the edge */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Corpse", meta = (ClampMin = 0, Units = "cm/s"))
	float DragClimbSpeed = 160.0f;

	/** Fastest the grabbed part is pulled */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Corpse", meta = (ClampMin = 0, Units = "cm/s"))
	float DragMaxPullSpeed = 450.0f;

	/** On other machines, how far the body may drift from where the server has it before it is pulled back */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Corpse", meta = (ClampMin = 0, Units = "cm"))
	float CorpseDriftTolerance = 60.0f;

	/** Player dragging the body, on every machine */
	UPROPERTY(Replicated)
	TObjectPtr<class ADimhallowCharacter> DragPuller;

	/** Players helping drag it: they only make it quicker, on every machine */
	UPROPERTY(Replicated)
	TArray<TObjectPtr<class ADimhallowCharacter>> DragHelpers;

	/** Bone being pulled, on every machine */
	UPROPERTY(Replicated)
	FName DragBone;

	/** Where the server has that bone (or the body's first bone), so other machines keep their body near it */
	UPROPERTY(Replicated)
	FVector_NetQuantize10 CorpseAnchor = FVector::ZeroVector;

	/** Whether the body has been sold */
	UPROPERTY(Replicated)
	bool bCorpseSold = false;

	/** Bodies whose bones carry a scale above this fall through terrain when limp, so they get an invisible floor under them */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Health", meta = (ClampMin = 1))
	float RagdollFloorMinBoneScale = 10.0f;

	/** Half the width of that invisible floor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Health", meta = (ClampMin = 50, Units = "cm"))
	float RagdollFloorHalfSize = 220.0f;

	/** Invisible floor kept under a limp body that would otherwise sink through terrain. Made when the body goes limp */
	UPROPERTY(Transient)
	TObjectPtr<class UBoxComponent> CorpseFloor;

	/** Moves the invisible floor to the ground under the body */
	void UpdateCorpseFloor();

public:
	/** Takes away the invisible floor so the body can ride something down, like the corpse lift */
	void RemoveCorpseFloor();

protected:

	/** Visible stand-in for a limp body whose bones carry a big scale: the engine maps physics back onto those bones wrongly, so this copy is posed from the physics parts instead */
	UPROPERTY(Transient)
	TObjectPtr<class UPoseableMeshComponent> CorpsePose;

	/** World scale of the bones the stand-in is posed with */
	FVector CorpsePoseScale = FVector::OneVector;

	/** Poses the stand-in from where the physics parts are */
	void UpdateCorpsePose();

	/** Returns where a part of the body is: its physics part while limp, else the bone */
	FVector GetPartLocation(FName Bone) const;

	/** Pulls the body along behind its dragger, or back to where the server has it. Runs on every machine */
	void TickCorpse(float DeltaTime);

	/** Returns the bone used to pull and place the body */
	FName GetCorpseBone() const;

	/** Lets the body go limp under physics, if it has a physics asset and isn't limp already. Returns true if it is limp now */
	bool StartRagdoll();

	/** Called on every machine right after the body goes limp under physics, so a monster can throw it around */
	virtual void OnWentLimp() {}

	/** Server time a stun from a hit wears off */
	float StunEndTime = -1.0f;

	/** Server: world time of the hit that started the current stun. Hits during it neither restart the flinch nor lengthen the stun */
	float StunHitTime = -1.0f;

	/** Server: where the blow came from that the monster swings back at once its flinch is over. Zero when there is none to make */
	FVector SwingBackAim = FVector::ZeroVector;

	/** Server: the swing under way answers a hit, so the monster goes back to wandering when it is over */
	bool bSwingingBack = false;

	/** Server: swings once towards SwingBackAim if one is waiting and the monster is still calm. Returns true if the swing started */
	bool TrySwingBack();

	/** World time the body started tipping over on this machine, or negative */
	float TipOverStartTime = -1.0f;

	/** The body's turn before it started tipping over */
	FQuat TipOverFromRotation = FQuat::Identity;

	/** Lays the body down on every machine */
	UFUNCTION()
	void OnRep_Dead();

	/** Returns true while a hit keeps the monster still */
	bool IsStunned() const { return GetWorld()->GetTimeSeconds() < StunEndTime; }

	/** Returns true for StunImmuneTime after a stun wears off */
	bool IsStunImmune() const { const float Now = GetWorld()->GetTimeSeconds(); return StunEndTime > 0.0f && Now >= StunEndTime && Now < StunEndTime + StunImmuneTime; }

public:
	/** Server: stops the monster for Seconds (longer if it already is). It drops its attack, and doesn't grab anyone it touches meanwhile */
	void StunFor(float Seconds);

	/**
	 *  Server: a heavy blow, such as the crowbar's, stuns the monster for Seconds (the flinch's length if it has one).
	 *  Not while it is already stunned from an earlier hit, nor for StunImmuneTime after a stun. Returns true if it was stunned
	 */
	bool TryLongStun(float Seconds);
protected:

public:

protected:

	/** Returns false to reject a candidate wander point */
	virtual bool IsWanderPointAllowed(const FVector& Point) const { return true; }

	/**
	 *  Returns false to make this monster blind to a light source, both when it shines on us and when we see it.
	 *  The base version ignores every light inside a monster safe zone
	 */
	virtual bool IsLightSourceRelevant(const ULightSourceComponent* LightSource) const;

	/** Server: the attack caught this player. Return true to deal with them here instead of hurting them, the way the Kidnapper carries them off */
	virtual bool TakeAttackVictim(class ADimhallowCharacter* Player) { return false; }

public:

	/** If true, a player held by this monster watches it from a spectator camera instead of having their view locked to its head */
	virtual bool SpectatesWhileHeld() const { return false; }

	/** Point the held player's spectator camera turns around */
	virtual FVector GetSpectatePivot() const { return GetActorLocation(); }

	/** How much of the hold this player is in is still to run, 1 at the grab down to 0 when it ends. Negative when nothing is holding anyone */
	virtual float GetHeldProgress() const { return -1.0f; }

protected:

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

	/** Returns true while a player is held in an execution */
	bool IsExecuting() const { return ExecuteVictim != nullptr; }

	/** Returns the AI controller driving this monster */
	AAIController* GetAIController() const;

	/** Gives the destination of the move in progress. False when there is none */
	bool GetMoveGoal(FVector& OutGoal) const { OutGoal = LastMoveGoal; return bHasMoveGoal; }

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
