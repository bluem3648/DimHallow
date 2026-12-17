#pragma once

#include "CoreMinimal.h"
#include "MonsterBase.h"
#include "ShotFearMonster.generated.h"

/**
 *  Monster that fears gunfire
 *  Chases and attacks the first player it sees until it loses them. It makes no noise of its own.
 *  Any hit, such as a shotgun blast, makes it drop everything and run far away from whoever hit it.
 *  Once it's far enough or has run for long enough it forgets who it was after and goes back to wandering
 */
UCLASS()
class DIMHALLOW_API AShotFearMonster : public AMonsterBase
{
	GENERATED_BODY()
	friend class FDeerExecutionTest;

public:

	/** The deer body with its walk, run, idle and antler attack. It flinches when hit before running off */
	AShotFearMonster();

protected:

	/** Time into the execution when the antlers are lowest and go into the player. The antler swing holds still from here */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0.05, Units = "s"))
	float GoreTime = 0.33f;

	/** Time into the antler swing where it stops and holds while the head lifts. Just after the lowest point the neck still reaches forward; later in the clip the head comes back up over the chest */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "s"))
	float GoreHoldTime = 0.42f;

	/** How far the head itself tips nose-down as the antlers go in, so the antlers point straight ahead into the player rather than up */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float GoreHeadTilt = 75.0f;

	/** How much further down the head drives as the antlers go in, on top of the antler swing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 60, Units = "deg"))
	float GoreDipAngle = 15.0f;

	/** How hard the screen of the player who is run through flashes red, 0 to 1 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 1))
	float GoreFlash = 0.6f;

	/**
	 *  How much of the lift goes to the bottom of the neck rather than being shared evenly along it. 0 shares it evenly, so the neck
	 *  curves up while staying forward of the chest; 1 puts most of it at the shoulders, which stands the neck up but can fold the head back into the body
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 1))
	float LiftNeckBaseBias = 0.0f;

	/** Closest the head may come to being over the chest, forward of it, while lifting. Keeps a clear neck between head and body */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float MinHeadForward = 30.0f;

	/** How far the front of the body rears up while lifting, so the player rises without standing the neck straight up */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 45, Units = "deg"))
	float RearAngle = 12.0f;

	/** Bone the front of the body rears up from. The chest, neck, head and front legs turn with it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution")
	FName RearBone = TEXT("STAG_-Spine");

	/** How far the head itself tips nose-down while the neck lifts, so the antlers keep pointing forward into the player's chest */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float LiftHeadTilt = 55.0f;

	/** How long after the antlers go in the player takes to fold over them and start moving with them. Until the gore they stand where they are */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0.05, Units = "s"))
	float CarryBlendTime = 0.25f;

	/** How far behind the head the hanging player's first person view turns, as the time it takes to catch up most of the way. On their screen the head swings first and drags the view after it. The body itself stays stuck to the head, so others see them move together. 0 keeps the view stuck too */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 0.5, Units = "s"))
	float VictimSwingLag = 0.3f;

	/** How fast the strange chase movement fades in once a player is spotted, and out after */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Chase", meta = (ClampMin = 0))
	float ChaseCreepBlendSpeed = 6.0f;

	/** Length of one burst-and-hitch of the stuttering charge */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Chase", meta = (ClampMin = 0.1, Units = "s"))
	float ChaseStutterCycle = 0.55f;

	/** How long the deer freezes at the end of each cycle, picked at random between the two */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Chase", meta = (Units = "s"))
	FVector2D ChaseHitchTime = FVector2D(0.08f, 0.2f);

	/** Speed while frozen, as a share of ChaseSpeed. The bursts run faster so the average speed stays ChaseSpeed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Chase", meta = (ClampMin = 0, ClampMax = 1))
	float ChaseHitchSpeed = 0.25f;

	/** How far the head may turn from straight ahead to stay locked on the player while the body runs */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Chase", meta = (ClampMin = 0, ClampMax = 120, Units = "deg"))
	float ChaseHeadLockMaxAngle = 80.0f;

	/** How far the head snaps over onto its side now and then while chasing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Chase", meta = (ClampMin = 0, ClampMax = 180, Units = "deg"))
	float ChaseHeadTiltAngle = 80.0f;

	/** Time between head tilts while chasing, picked at random between the two */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Chase", meta = (Units = "s"))
	FVector2D ChaseHeadTiltInterval = FVector2D(2.0f, 4.5f);

	/** How long a head tilt is held, picked at random between the two */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Chase", meta = (Units = "s"))
	FVector2D ChaseHeadTiltHold = FVector2D(0.5f, 1.2f);

	/** How far each neck bone sways from side to side and up and down while chasing, like a snake. The head stays locked on regardless */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Chase", meta = (ClampMin = 0, ClampMax = 60, Units = "deg"))
	float ChaseNeckSwayAngle = 45.0f;

	/** Sways of the neck per second while chasing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Chase", meta = (ClampMin = 0))
	float ChaseNeckSwayRate = 2.2f;

	/**
	 *  How far each neck bone cracks over when the neck breaks into a zigzag while chasing. Neighbouring bones bend
	 *  the opposite way so the neck folds up and down or side to side like it is broken. 0 turns it off
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Chase", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float ChaseNeckJerkAngle = 75.0f;

	/** Time between neck breaks while chasing, picked at random between the two */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Chase", meta = (Units = "s"))
	FVector2D ChaseNeckJerkInterval = FVector2D(0.35f, 1.0f);

	/** How long the broken neck holds before easing back, picked at random between the two */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Chase", meta = (Units = "s"))
	FVector2D ChaseNeckJerkHold = FVector2D(0.15f, 0.45f);

	/**
	 *  Furthest the neck bends down to bring the antlers under a door frame, shared out along the neck bones. It only bends
	 *  as far as the frame asks for. 0 tilts the whole body instead, like the other monsters
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Door", meta = (ClampMin = 0, ClampMax = 120, Units = "deg"))
	float DoorNeckDip = 85.0f;

	/** Furthest the head tips forward along with the neck at a door frame, so the antlers lead the way through */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Door", meta = (ClampMin = 0, ClampMax = 120, Units = "deg"))
	float DoorHeadDip = 75.0f;

	/** How fast the neck goes down in front of a door and comes back up after. Higher is snappier */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Monster|Door", meta = (ClampMin = 0))
	float DoorDipSpeed = 12.0f;

	/** How long the head takes to lift the player up on the antlers */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0.05, Units = "s"))
	float LiftTime = 0.6f;

	/** How far the neck tips up to lift the player. The head itself tips the other way by LiftHeadTilt */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float LiftAngle = 60.0f;

	/** How many times the head swings from one side to the other, after first swinging out from the middle. The shake lasts as long as these take */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 1, ClampMax = 10))
	int32 ShakeCount = 3;

	/** How far the head swings to each side while shaking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 150, Units = "deg"))
	float ShakeAngle = 70.0f;

	/** How hard each swing whips across the middle. 0 swings like a plain pendulum; towards 1 the head crosses the middle faster and eases to a stop at each side */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 1))
	float ShakeSharpness = 0.75f;

	/** How slowly each swing gets going before it speeds up. 1 starts and stops the same way; higher starts slower and whips faster later on */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 1, ClampMax = 3))
	float ShakeWindUp = 1.6f;

	/** Share of each swing the head spends stopped at the side before swinging back. The swing itself gets faster to fit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 0.8))
	float ShakeHold = 0.4f;

	/** How many times a second the head swings back and forth while shaking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0.1))
	float ShakeRate = 0.6f;

	/** How much each swing's side angle varies at random, as a share of ShakeAngle (0.25 = anywhere from 75% to 125%) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 0.9))
	float ShakeAngleJitter = 0.45f;

	/** How much the time each swing takes to cross varies at random, so some swings whip faster than others (0.35 = anywhere from 65% to 135%) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 0.9))
	float ShakeSpeedJitter = 0.35f;

	/** How much the stop at each side varies at random (0.6 = anywhere from 40% to 160% of the usual stop) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 1))
	float ShakeHoldJitter = 0.6f;

	/** Largest up or down tilt added to each swing at random, so the head whips diagonally instead of straight across */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 60, Units = "deg"))
	float ShakeNodAngle = 25.0f;

	/** How long the head takes to fling the player off to the side */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0.05, Units = "s"))
	float TossTime = 0.3f;

	/** How far the head swings to the side when flinging the player off */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float TossAngle = 50.0f;

	/** How long the flung player is in the air */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0.05, Units = "s"))
	float TossFlightTime = 0.45f;

	/** How far to the side of the deer the flung player lands */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float TossDistance = 260.0f;

	/** How much higher than a straight line the flung player flies at the top of the arc */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float TossArcHeight = 70.0f;

	/** How long the player lies where they landed before the execution ends and they are downed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "s"))
	float LandHoldTime = 0.2f;

	/** Where the player hangs on the antlers, in the body's component space in its reference pose. Follows the head as it moves */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (Units = "cm"))
	FVector AntlerHoldPoint = FVector(0.0f, 60.0f, 215.0f);

	/** How far below the antler hold point the player's middle sits. Negative puts the middle above it, so the body lies over the top of the antlers */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (Units = "cm"))
	float VictimHangDrop = -5.0f;

	/** How far the hanging player's upper body folds down over the antlers */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 120, Units = "deg"))
	float VictimFoldAngle = 85.0f;

	/** How far the hanging player's legs trail back behind them, so the body drapes over the head like an upside-down V */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, ClampMax = 2))
	float VictimLegTrail = 0.6f;

	/** Closest the hanging player's eyes may come to the deer's head, so their camera never ends up inside it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float VictimEyeClearance = 30.0f;

	/** Closest the hanging player may come to the middle of the deer, side to side, so they never sink into its body */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Execution", meta = (ClampMin = 0, Units = "cm"))
	float VictimBodyClearance = 15.0f;

	/** Run speed while fleeing after being hit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, Units = "cm/s"))
	float FleeSpeed = 650.0f;

	/** How far from where we were hit we need to get before we stop fleeing. Lower it on small maps */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, Units = "cm"))
	float FleeDistance = 20000.0f;

	/** Longest time to keep fleeing, in case there's no way to get far enough */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, Units = "s"))
	float FleeMaxDuration = 35.0f;

	/** Length of each leg of the run. A new leg is picked every time one ends, always heading away from whoever hit us */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, Units = "cm"))
	float FleeStepDistance = 1500.0f;

	/** How long before the end of a leg the next one is handed over, on top of the time between two decisions, so it runs on without braking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, Units = "s"))
	float FleeChainLeadTime = 0.4f;

	/** How long it takes to rear up onto the hind legs when shot. 0 turns rearing off, so a shot only flinches */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Stun", meta = (ClampMin = 0, Units = "s"))
	float RearRiseTime = 0.35f;

	/** How long it stays up on its hind legs, kicking the front legs and thrashing the neck, before it drops and runs */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Stun", meta = (ClampMin = 0, Units = "s"))
	float RearHoldTime = 1.0f;

	/** How long it takes to come back down onto the front legs */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Stun", meta = (ClampMin = 0.05, Units = "s"))
	float RearDropTime = 0.35f;

	/** A shot within this long of the last rear doesn't rear again; the deer just flinches and runs. Shooting while it is up cuts the rear short */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Stun", meta = (ClampMin = 0, Units = "s"))
	float RearCooldown = 5.0f;

	/** How far the body tips up about the hips */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Stun", meta = (ClampMin = 0, ClampMax = 85, Units = "deg"))
	float RearPitch = 68.0f;

	/** How far the upper front legs swing forward while up */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Stun", meta = (ClampMin = -90, ClampMax = 90, Units = "deg"))
	float RearUpperLegLift = 55.0f;

	/** How far the front knees fold the lower legs back while up */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Stun", meta = (ClampMin = 0, ClampMax = 160, Units = "deg"))
	float RearKneeFold = 125.0f;

	/** How far the front legs kick back and forth while up */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Stun", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float RearKickAngle = 30.0f;

	/** Front leg kicks per second while up. The legs kick in turn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Stun", meta = (ClampMin = 0))
	float RearKickRate = 2.5f;

	/** How far the neck bends forward in all, so the head stays out in front instead of tipping back with the body */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Stun", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float RearNeckBend = 30.0f;

	/** How far each neck bone and the head thrash from side to side and up and down while up */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Stun", meta = (ClampMin = 0, ClampMax = 60, Units = "deg"))
	float RearThrashAngle = 22.0f;

	/** Neck thrashes per second while up */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Stun", meta = (ClampMin = 0))
	float RearThrashRate = 1.8f;

	/** How long the body takes to come down when a second shot cuts the rear short */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Stun", meta = (ClampMin = 0.05, Units = "s"))
	float RearCancelDropTime = 0.25f;

	/** Played from the head as it rears up when shot */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Stun")
	TObjectPtr<class USoundBase> RearSound;

	/** How far away the rearing cry can be heard */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Stun", meta = (ClampMin = 0, Units = "cm"))
	float RearSoundRadius = 6000.0f;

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

	/** Where whoever hit us was standing. We flee away from it */
	FVector FleeOrigin = FVector::ZeroVector;

	/** World time at which we started fleeing */
	float FleeStartTime = 0.0f;

	/** Runs the first leg of the flight once the flinch is over */
	FTimerHandle FleeStartTimer;

	/** Thin glowing shell over the body: green haze rising off it while hunting, brightest around the eyes. Follows the body's pose */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Monster|Aura")
	TObjectPtr<USkeletalMeshComponent> AuraMesh;

	/** Glow around the eyes while hunting, on the aura material's HaloIntensity */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0))
	float AuraHalo = 6.0f;

	/** Aura material made in BeginPlay. It fades in with the eyes when the hunt starts and out when it ends */
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> AuraMaterial;

	/** Material of the green smoke puffs rising from the eyes and the mouth while hunting. It needs Fade, Frame (cell of an 8x8 smoke flipbook) and Rotation scalars */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura")
	TObjectPtr<class UMaterialInterface> WispMaterial;

	/** Where the smoke comes from, on the body in its rest pose (+Y ahead, feet at 0). They move with the head */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura")
	TArray<FVector> WispSources;

	/** Puffs per second at the height of the hunt, from all the sources together */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0, Units = "Hz"))
	float WispRate = 30.0f;

	/** How long each puff lasts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0.1, Units = "s"))
	float WispLifetime = 1.3f;

	/** Size of a puff when it leaves the face, and when it fades out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0, Units = "cm"))
	float WispStartSize = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0, Units = "cm"))
	float WispEndSize = 18.0f;

	/** How fast puffs rise, and how fast they drift off to the side at random */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0, Units = "cm/s"))
	float WispRiseSpeed = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0, Units = "cm/s"))
	float WispDriftSpeed = 12.0f;

	/** How much the puffs move along with the head. 1 keeps them on the face, 0 leaves them behind in the air as the deer runs on */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0, ClampMax = 1))
	float WispFollow = 0.95f;

	/** Where the head was last frame and how it was turned, to carry the puffs along with it */
	FTransform LastWispHead = FTransform::Identity;
	bool bHasWispHeadLocation = false;

	/** Flipbook cells per second each puff's smoke plays at */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0, Units = "Hz"))
	float WispFrameRate = 24.0f;

	/** Most puffs alive at once */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 1, ClampMax = 128))
	int32 WispMaxCount = 64;

	/** One smoke puff: a camera facing sprite left behind in the world, rising and fading */
	struct FWisp
	{
		TObjectPtr<class UMaterialBillboardComponent> Sprite;
		TObjectPtr<UMaterialInstanceDynamic> Material;
		FVector Velocity = FVector::ZeroVector;
		float Age = 0.0f;
		float StartFrame = 0.0f;
		bool bAlive = false;
	};

	/** Pool of puffs, made in BeginPlay on machines that draw */
	TArray<FWisp> Wisps;

	/** Keeps the pooled sprites and materials from being collected */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> WispObjects;

	/** Puffs owed by the spawn rate, carried from frame to frame */
	float WispSpawnDebt = 0.0f;

	/** Spawns, moves, grows and fades the puffs */
	void UpdateWisps(float DeltaTime);

protected:

	//~Begin AActor interface
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	//~End AActor interface

	//~Begin AMonsterBase interface
	virtual void UpdateState() override;

	/** Server: rears up (or flinches) and runs away from From. Only a shout frightens it; damage just stuns it like any monster */
	void StartFright(const FVector& From);

public:

	/** Server: every deer within its ShoutHearRadius of a player who shouted into the microphone runs away from them */
	static void ScareByShout(UWorld* World, const AActor* Shouter);

	/** How far away a deer hears a player's shout (voice chat louder than UVoiceChatComponent::ShoutDecibels) and runs */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, Units = "cm"))
	float ShoutHearRadius = 3000.0f;

public:

	/** Gunshots hurt this monster but do not scare it off */
	virtual bool ReactsToShots() const override { return !IsDead(); }

	/** Gore, lift, shake, fling, then lie there a moment */
	virtual float GetExecuteDuration() const override { return GetLandTime() + LandHoldTime; }

	/** The player looks at the deer's face the whole time */
	virtual FVector GetExecuteLookTarget() const override;

	/** Black only when the player hits the ground, never while they can see the deer up close */
	virtual bool ShouldBlackOutVictim(const FVector& Eyes) const override;

	/** The player hangs off the ground on the antlers */
	virtual bool HangsVictim() const override { return true; }

	/** Limp from the gore until they land */
	virtual float GetVictimHangAlpha() const override;

	/** Folded deep over the antlers, legs trailing back */
	virtual PlayerBodyPose::FHangSettings GetVictimHangSettings() const override
	{
		PlayerBodyPose::FHangSettings Settings;
		Settings.FoldAngle = VictimFoldAngle;
		Settings.LegTrail = VictimLegTrail;
		return Settings;
	}

	/** From the gore until the fling, the player's view is stuck to the head so it holds still in the middle of their screen */
	virtual bool LocksVictimView() const override;

	/** The head bone's rotation */
	virtual FQuat GetVictimViewAnchor() const override;

	/** The middle of the head */
	virtual FVector GetVictimViewCentre() const override;

	/** Settled once the player has folded over the antlers after the gore */
	virtual bool IsVictimViewSettled() const override;

	/** While the view is stuck to the head: as far as the neck actually leans left or right from the player's point of view */
	virtual float GetExecuteViewRoll() const override;

	/** A red flash as the antlers go in, and a weaker one with each shake */
	virtual float GetVictimHurtFlash() const override;

protected:
	/** Puts the player on the antlers, then flings them off, on every machine from the same timeline so they never drift off the antlers */
	virtual void UpdateExecutionHold() override;

	/** Tips the head up, shakes it and flings it to the side. Only turns bones, so the neck never stretches */
	virtual void ApplyExecutionPose(TArray<FTransform>& Pose) override;

	/** While chasing: locks the head on the player and now and then snaps it over onto its side. When shot: rears up on the hind legs */
	virtual void ApplyChasePose(TArray<FTransform>& Pose) override;

	/** Server: a hit (shotgun or crowbar) stands it up on its hind legs facing the attacker instead of the usual flinch */
	virtual void OnHit(float Damage, AController* EventInstigator, AActor* DamageCauser) override;

	virtual void TestShowHitReactionAt(float Since) override;

	/** Lowers the neck and points the antlers through a doorway instead of tilting the whole body */
	virtual void ApplyDuckPose(TArray<FTransform>& Pose) override;

	/** Locks the head on the player and now and then snaps it over onto its side, while chasing */
	void ApplyChaseCreepPose(TArray<FTransform>& Pose);

	/** Stands the body up on the hind legs, kicks the front legs and thrashes the neck, after a shot */
	void ApplyRearPose(TArray<FTransform>& Pose);

	/** Whole length of a rear: up, held, and back down */
	float GetRearDuration() const { return RearRiseTime + RearHoldTime + RearDropTime; }

	/** How far up the body is at this moment, 0 to 1, on every machine */
	float GetRearAlpha() const;

	/** Bumped by the server each time the deer rears, so every machine starts it */
	UPROPERTY(ReplicatedUsing = OnRep_RearCount)
	uint8 RearCount = 0;

	/** Bumped by the server when a second shot cuts the rear short */
	UPROPERTY(ReplicatedUsing = OnRep_RearCancelCount)
	uint8 RearCancelCount = 0;

	/** Starts the rear on this machine */
	UFUNCTION()
	void OnRep_RearCount();

	/** Brings the body down early on this machine */
	UFUNCTION()
	void OnRep_RearCancelCount();

	/** Local world time the current rear started */
	float RearStartTime = -100.0f;

	/** Local world time the current rear was cut short, or below RearStartTime if it wasn't */
	float RearCancelTime = -200.0f;

	/** While chasing: freezes the run in the hitch of each stutter */
	virtual float GetMoveAnimationRateScale() const override;

	/** Speed share of ChaseSpeed at this moment of the stuttering charge. Same on every machine */
	float GetChaseStutterScale() const;

	/** Random seed for this deer's stutter, picked by the server */
	UPROPERTY(Replicated)
	int32 StutterSeed = 0;

	/** How far the strange chase movement has faded in */
	float ChaseCreepAlpha = 0.0f;

	/** How far the neck has gone down for a doorway, and the last height it had to stay under, in cm above the feet */
	float DoorDipAlpha = 0.0f;
	float DoorDipHeight = 0.0f;

	/** Head tilt timing, local to each machine since it is only for show */
	float NextHeadTiltTime = 0.0f;
	float HeadTiltStart = -100.0f;
	float HeadTiltHoldTime = 0.0f;
	float HeadTiltSign = 1.0f;

	/** Neck jerk timing and direction, local to each machine since it is only for show */
	float NextNeckJerkTime = 0.0f;
	float NeckJerkStart = -100.0f;
	float NeckJerkHoldTime = 0.0f;
	FVector2D NeckJerkDirection = FVector2D::ZeroVector;
	TArray<float> NeckJerkScales;

	/** The antler swing holds at GoreHoldTime, with the neck still reaching forward */
	virtual float GetExecuteFreezeTime() const override;

	/** Every machine places the player itself from now on, so the server stops sending their position */
	virtual void OnExecutionGrab(class ADimhallowCharacter* Victim) override;

	/** The server sends the player's position again */
	virtual void OnExecutionRelease(class ADimhallowCharacter* Victim) override;
	//~End AMonsterBase interface

	/** Time into the execution when the lift ends and the shaking starts */
	float GetShakeStartTime() const { return GoreTime + LiftTime; }

	/** Time into the execution when the player comes off the antlers */
	float GetReleaseTime() const { return GetShakeStartTime() + GetShakeTime() + TossTime * 0.6f; }

	/** How long one swing from side to side takes before the random variation */
	float GetSwingTime() const { return 0.5f / FMath::Max(ShakeRate, 0.1f); }

	/** One stop of the shake: where the head ends up (side to side and up or down, in degrees) and how long it takes to get there */
	struct FShakeStop
	{
		float Yaw = 0.0f;
		float Pitch = 0.0f;
		float MoveTime = 0.0f;
		float HoldTime = 0.0f;
	};

	/** The shake's stops in order: out from the middle, then ShakeCount swings. Drawn from ShakeSeed so every machine gets the same */
	void GetShakeStops(TArray<FShakeStop, TInlineAllocator<12>>& OutStops) const;

	/** How long the whole shake lasts */
	float GetShakeTime() const;

	/** Time into the execution when the flung player hits the ground */
	float GetLandTime() const { return GetReleaseTime() + TossFlightTime; }

	/** World location of the antler hold point in the body's current pose */
	FVector GetAntlerHoldLocation() const;

	/** How far the neck tips up (Pitch, negative is down) and turns to the deer's right (Yaw) at this time into the execution, in degrees */
	void GetNeckTurn(float Time, float& OutPitch, float& OutYaw) const;

	/** Side to side (Yaw) and up or down (Pitch) turn of the shake at this time, in degrees */
	void GetShakeTurn(float Time, float& OutPitch, float& OutYaw) const;

	/** Random seed for this execution's shake, picked by the server when the player is grabbed */
	UPROPERTY(Replicated)
	int32 ShakeSeed = 0;

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Which way the grabbed player faced when grabbed */
	float GrabYaw = 0.0f;

	/** Head bone rotation when the antlers went in. The player's body turns by however far the head has turned since */
	FQuat HeadAtGore = FQuat::Identity;

	/** Which way the player's body faced last while on the antlers, kept while they fly off */
	float HangYaw = 0.0f;

	/** Where the hanging player's actor goes this frame, kept clear of the deer's head and body */
	FVector GetHangLocation(const class ADimhallowCharacter* Victim) const;

	/** Where the grabbed player stood when grabbed */
	FVector GrabLocation = FVector::ZeroVector;

	/** Where the player came off the antlers and where they land, worked out once at the release */
	/** The player's body transform relative to the head bone, taken once they settle on the antlers. The body then moves rigidly with the head */
	FTransform VictimInHead = FTransform::Identity;

	/** True once VictimInHead has been taken for this execution */
	bool bVictimInHeadTaken = false;

	/** Head rotation the hanging player's view follows, trailing the real head by VictimSwingLag */
	FQuat LaggedHead = FQuat::Identity;

	FVector TossFrom = FVector::ZeroVector;
	FVector TossTo = FVector::ZeroVector;
	bool bTossPlanned = false;

	/** The execution these were worked out for, so a new one starts over */
	float PlannedExecuteStart = -1.0f;

	/** Updates the record of which players are in sight and since when */
	void UpdateSeenPlayers();

	/** Starts the next leg of the run, heading away from the flee origin */
	void FleeStep();
};
