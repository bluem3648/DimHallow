#pragma once

#include "CoreMinimal.h"
#include "MonsterBase.h"
#include "KidnapperMonster.generated.h"

/**
 *  The Kidnapper
 *  Wanders until it sees a player, then chases and grabs the first player it saw until it loses sight of them.
 *  Bells rattle while it moves and it lets out a ho-ho-ho the moment it starts after someone.
 *  Hunts by sight alone: no roar before the chase, and sound makes no difference to it. A torch held on
 *  it or a shot, though, throws its arms up over its face and sends it running, and makes it let go of
 *  whoever it is carrying, so the rest of the group can win a player back.
 *  It never hurts anyone. The grab stuffs the player into the sack on its back and it runs off with them,
 *  one direction at a time, until CarryDuration is up and it sets them down wherever it got to.
 *  Four things can frighten it, each switched on or off by itself: a shot, a torch held on it, the music
 *  box playing nearby, and a player looking straight at it. Only the shot is on to begin with; the other
 *  three are built and waiting to be ticked on. Whichever is on costs it the load while it is carrying
 *  someone.
 *  Its walk, chase, grab and carry clips play exactly as made, with none of the base class's posture on top
 */
UCLASS()
class DIMHALLOW_API AKidnapperMonster : public AMonsterBase
{
	GENERATED_BODY()

public:

	/** Sets up the Kidnapper's body, sack and clips */
	AKidnapperMonster();

	//~Begin AMonsterBase interface
	virtual bool SpectatesWhileHeld() const override { return true; }
	virtual bool CanBreakDoors() const override { return false; }
	virtual bool IgnoresDoors() const override { return CarriedPlayer != nullptr; }
	virtual FVector GetSpectatePivot() const override;
	/** The carried player is draped over the shoulder, so the base class's limp hang pose is what they wear */
	virtual bool HangsVictim() const override { return CarriedPlayer != nullptr; }
	/** Running off with someone over its shoulder owns where it goes, so the encounter director leaves it alone */
	virtual bool CanRoam() const override { return CarriedPlayer == nullptr && Super::CanRoam(); }
	virtual PlayerBodyPose::FHangSettings GetVictimHangSettings() const override;
	virtual float GetVictimHangAlpha() const override { return CarriedPlayer ? 1.0f : 0.0f; }
	virtual float GetExecuteTime() const override;
	virtual float GetHeldProgress() const override;
protected:
	/** Also lets out the jump scare on the machine of the player it is lunging at */
	virtual void PlayAttackAnimation() override;
public:
	//~End AMonsterBase interface

	/** Player riding in the sack right now, or null */
	class ADimhallowCharacter* GetCarriedPlayer() const { return CarriedPlayer; }

protected:

	/** Looping walk played while it is carrying a player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation")
	TObjectPtr<UAnimSequence> CarryAnimation;

	/** Move speed at which the carry walk plays at its normal rate */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation", meta = (ClampMin = 1, Units = "cm/s"))
	float CarryAnimationSpeed = 91.0f;

	/** Fastest any clip it drives itself is allowed to play, so a clip never scurries when the speed outruns it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation", meta = (ClampMin = 0.1))
	float PostureAnimationMaxRate = 2.2f;

	/** Looping run played while it is carrying a player away at speed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation")
	TObjectPtr<UAnimSequence> CarryRunAnimation;

	/** Move speed at which the carry run plays at its normal rate. Its stride covers 426 cm/s in Blender, which BodyScale stretches to about this much ground on screen */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation", meta = (ClampMin = 1, Units = "cm/s"))
	float CarryRunAnimationSpeed = 620.0f;

	/** Looping run played while it is getting away from a light or a shot. The chase run has it reaching out at the player it is running from, so it needs its own */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation")
	TObjectPtr<UAnimSequence> FleeRunAnimation;

	/** Move speed at which that run plays at its normal rate. Its stride covers 310 cm/s in Blender, which BodyScale stretches to about this much ground on screen */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation", meta = (ClampMin = 1, Units = "cm/s"))
	float FleeRunAnimationSpeed = 450.0f;

	/** Move speed at which the carry walk gives way to the carry run. Read off the speed, so every machine switches clips without being told */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation", meta = (ClampMin = 0, Units = "cm/s"))
	float CarryRunMinSpeed = 300.0f;

	/** Where the carried player rides along the line from the left shoulder joint to the neck. 0 is right out on the shoulder, 1 is against the neck */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0, ClampMax = 1))
	float SeatTowardNeck = 0.35f;

	/** How far the carried player sits above that point. Negative settles them down into the shoulder */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (Units = "cm"))
	float SeatLift = 0.0f;

	/** Bones the seat is measured between, so the seat needs no guesswork about the mesh's axes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry")
	FName SeatShoulderBone = TEXT("upperarm_l");

	/** Inner end of that line */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry")
	FName SeatNeckBone = TEXT("neck_01");

	/** Turn of the carried player against the monster, so their head hangs down its back and their legs down its front */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (Units = "deg"))
	float CarriedYaw = 180.0f;

	/** How long it carries a player before setting them down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0, Units = "s"))
	float CarryDuration = 20.0f;

	/** Run speed while it is carrying someone off, and while it is running from something that frightened it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, Units = "cm/s"))
	float FleeSpeed = 1200.0f;

	/** How far ahead each leg of that run aims, and how far it looks for room when it picks a direction */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, Units = "cm"))
	float FleeDistance = 5000.0f;

	/** How many directions around itself it weighs up when picking the one it runs in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 1))
	int32 FleeDirectionTries = 16;

	/** How much leading away from the other players counts against open ground when picking that direction. 0 only looks for room to run */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, ClampMax = 1))
	float FleeAwayFromPlayersWeight = 1.0f;

	/** How long it may stand pushing against something on its run (wedged between a tree and a rock, say) before it gives that way up and picks another.
	 *  Its body is wider than the navigation is built for, so the navigation sometimes leads it into gaps it cannot get through */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0.1, Units = "s"))
	float FleeStuckTime = 0.7f;

	/** Below this average speed over FleeStuckTime it counts as stuck */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, Units = "cm/s"))
	float FleeStuckSpeed = 100.0f;

	/** Server: world time of the last stuck check, or negative before the run's first */
	float FleeStuckSince = -1.0f;

	/** Server: where it stood at the last stuck check */
	FVector FleeStuckFrom = FVector::ZeroVector;

	/** Server: a way it just got stuck going, left out of the next pick */
	FVector FleeAvoidDirection = FVector::ZeroVector;

	/** If true, while carrying it pushes an invisible point ahead that builds the navigation there, so it does not keep stopping at the edge of what is built around its own body */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry")
	bool bCarryNavScout = true;

	/** How far ahead of itself that point runs, as seconds at full carrying speed. With the point's 30 m radius, 1.5 s keeps the built ground unbroken from its own 35 m out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0, Units = "s"))
	float CarryNavScoutLeadTime = 1.5f;

	/** Server: the point building the way ahead, while carrying */
	UPROPERTY(Transient)
	TObjectPtr<class ANavScoutActor> NavScout;

	/** Server: keeps the scout ahead along the way it is running */
	void UpdateNavScout();

	/** If true, it keeps the way picked at the grab as the run's overall bearing, and comes back to it after every detour */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee")
	bool bKeepCarryBearing = true;

	/** How hard a way off that bearing is marked down: the match (0 to 1) is raised to this power */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 1))
	float CarryBearingSharpness = 3.0f;

	/** Server: the overall bearing of the current carry */
	FVector CarryBearing = FVector::ZeroVector;

	/** If true, it picks that bearing as the way with the most play area ahead (up to CarryBearingReach), not just the most room nearby */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee")
	bool bPickBearingByPlayArea = true;

	/** How far ahead the play area counts when picking the bearing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 1000, Units = "cm"))
	float CarryBearingReach = 50000.0f;

	/** Server: the bearing with the most play area ahead, away from the others and with a way to start on */
	FVector PickCarryBearing() const;

	/** Acceleration while carrying, so it is back to full pace at once after every turn or snag. 0 keeps the usual */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0))
	float CarryMaxAcceleration = 8000.0f;

	/** Server: the acceleration before the carry, put back afterwards */
	float SavedMaxAcceleration = 0.0f;

	/** If true, it hands over to the next goal along the same way before reaching the current one, so it never brakes between legs */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee")
	bool bChainFleeGoals = true;

	/** How long before reaching the current goal the next one is handed over, on top of the time between two decisions */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, Units = "s"))
	float FleeChainLeadTime = 0.4f;

	/** Server: where it stood at a check while it was still running freely, put back to when it ends up wedged inside something with no way to run */
	FVector FleeLastGoodLocation = FVector::ZeroVector;

	/** Server: world time until which it keeps backing out */
	float FleeEscapeUntil = 0.0f;



	/** How far behind itself it sets the player down. Behind, so the player is not left standing in the way of the run it carries on with. Both capsule radii are allowed for on top of this */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0, Units = "cm"))
	float DropDistance = 60.0f;

	/** A shotgun hit frightens it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Fear")
	bool bFearsShots = true;

	/** A torch held on it frightens it, for as long as it is lit. Off for now: only shots do */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Fear")
	bool bFearsLight = false;

	/** The music box playing within earshot frightens it, for as long as it plays. Off for now */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Fear")
	bool bFearsMusicBox = false;

	/** A player holding it in the middle of their view frightens it. Off for now */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Fear")
	bool bFearsStare = false;

	/** How far off the middle of a player's view it can sit and still count as being stared at */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Fear", meta = (ClampMin = 1, ClampMax = 90, Units = "deg"))
	float StareAngle = 12.0f;

	/** How far away a stare still reaches it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Fear", meta = (ClampMin = 1, Units = "cm"))
	float StareRange = 2500.0f;

	/** How long a stare has to hold before it bolts, so a view sweeping past it is not enough */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Fear", meta = (ClampMin = 0, Units = "s"))
	float StareTime = 0.3f;

	/** How long it keeps running after a light has left it or a shot landed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Fear", meta = (ClampMin = 0, Units = "s"))
	float ScaredDuration = 2.4f;

	/** How long it keeps running after a shot lands; longer than a light's, so a hit really sends it off */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Fear", meta = (ClampMin = 0, Units = "s"))
	float ShotScaredDuration = 15.0f;

	/** How long after a shot's run is over before it hunts again. While this runs it wanders and leaves everyone alone */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Fear", meta = (ClampMin = 0, Units = "s"))
	float ShotCalmTime = 30.0f;

	/** Server: world time until which it is running from whatever frightened it */
	float ScaredUntilTime = 0.0f;

	/** Server: where that light or shot came from, the spot it puts behind it */
	FVector ScareFrom = FVector::ZeroVector;

	/** Server: starts the panic, or renews one already running. The flinch only plays when it was not already frightened */
	void StartScare(const FVector& ThreatLocation, float Duration = -1.0f);

	/** Server: true while the run from a fright is under way, with the carry's fast acceleration and its scout ahead */
	bool bScareRunning = false;

	/** Server: starts the run from a fright the way it runs with a load: away from ScareFrom at FleeSpeed, legs chained, the way ahead built in time */
	void BeginScareRun();

	/** Server: ends that run, putting the usual acceleration back unless it is carrying someone */
	void EndScareRun();

	/** Every machine: the state the laugh last answered, so the chase is only heard where it begins */
	EMonsterState LaughedAtState = EMonsterState::Wander;

	/** Every machine: world time the laugh may be heard again */
	float NextChaseSoundTime = 0.0f;

	/** The laugh playing right now, kept so it can be faded out part way through the clip */
	TWeakObjectPtr<class UAudioComponent> ChaseSoundAudio;

	/** Runs out when the laugh has played as much of the clip as belongs to it */
	FTimerHandle ChaseSoundTimer;

	/** Every machine: lets out the laugh where the monster stands, unless one was heard a moment ago */
	void PlayChaseLaugh();

	/** Fades the laugh away once ChaseSoundLength of the clip has played */
	void FadeOutChaseLaugh();

	/** Server: the middle of every light lit on it right now. False when nothing is on it */
	bool FindLightThreat(FVector& OutThreat) const;

	/** Server: the nearest music box playing within earshot of it. False when none is */
	bool FindMusicBoxThreat(FVector& OutThreat) const;

	/** Server: the eyes of a player who has held it in the middle of their view for StareTime. False when nobody has */
	bool FindStareThreat(FVector& OutThreat);

	/** Server: whichever of the switched-on things frightens it right now, and where it is. Shots come in through OnHit instead */
	bool FindFearThreat(FVector& OutThreat);

	/** Server: a light or a shot caught it with someone on its shoulder. Sets them down and runs on with nothing */
	void DropVictimAndFlee(const FVector& ThreatLocation);

	/** Ho-ho-ho it lets out the moment it starts after someone, heard from its head wherever it is */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound")
	TObjectPtr<class USoundBase> LaughSound;

	/** Jump scare the caught player alone hears, the moment they are snatched up */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound")
	TObjectPtr<class USoundBase> GrabScareSound;

	/** How far from it a player can stand, as it starts to lunge, and still get the jump scare */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0, Units = "cm"))
	float GrabScareRange = 400.0f;

	/** World time this machine last played the jump scare, so a lunge and the catch after it do not both play it */
	float LastGrabScareTime = -100.0f;

	/** How loud that jump scare is */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0))
	float GrabScareVolume = 1.0f;

	/** Pounding beat the caught player alone hears for as long as they are carried. Cut off when they are set down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound")
	TObjectPtr<class USoundBase> CarryTensionSound;

	/** How loud that beat is */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0))
	float CarryTensionVolume = 0.8f;

	/** How long the beat takes to die away once the player is set down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0, Units = "s"))
	float CarryTensionFadeOut = 0.6f;

	/** The beat playing on this machine, when it is the caught player's */
	TWeakObjectPtr<class UAudioComponent> CarryTensionAudio;

	/** Radius at which players stop hearing the laugh */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 1, Units = "cm"))
	float ChaseSoundRadius = 8000.0f;

	/** How far into the clip the laugh is started, skipping the silence the recording opens with. Measured from the clip's start, the same as ChaseSoundLength */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0, Units = "s"))
	float ChaseSoundStartTime = 0.8f;

	/** How much of the clip is the laugh itself. What follows it is a jingle, so the sound is faded out here rather than played out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0.1, Units = "s"))
	float ChaseSoundLength = 2.3f;

	/** How long that fade takes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0, Units = "s"))
	float ChaseSoundFadeOut = 0.35f;

	/** Shortest time between two laughs, so losing sight of someone and finding them again does not stack them */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sound", meta = (ClampMin = 0, Units = "s"))
	float ChaseSoundCooldown = 12.0f;

	/** How long it keeps running the way it was already going after setting someone down, before the wandering starts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0, Units = "s"))
	float DropRunTime = 15.0f;

	/** How long after setting someone down before it hunts again. While this runs it neither looks for players nor grabs the ones it walks into, so the player it let go gets a head start */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0, Units = "s"))
	float DropCalmTime = 90.0f;

	/** Player in the sack. Replicated, so every machine shows the sack and hides that player */
	UPROPERTY(ReplicatedUsing = OnRep_CarriedPlayer)
	TObjectPtr<class ADimhallowCharacter> CarriedPlayer;

	/** Shows or hides the sack when the load changes */
	UFUNCTION()
	void OnRep_CarriedPlayer();

	/** Server: world time at which the current carry ends */
	float CarryEndTime = 0.0f;

	/** World time the current carry started on this machine, used as the clock for the limp swing */
	float CarryStartTime = 0.0f;

	/** Server: world time until which it leaves players alone after setting one down */
	float CalmUntilTime = 0.0f;

	/** Server: where the grab happened, the spot the run gets clear of */
	FVector GrabLocation = FVector::ZeroVector;

	/** Server: the one direction it runs in, picked at the grab and kept until it is clear */
	FVector FleeDirection = FVector::ZeroVector;

	/** Server: the point that run heads for, FleeDistance out along FleeDirection */
	FVector FleeGoal = FVector::ZeroVector;

	/** Server: world time the stare it is under began, or 0 while nobody is holding it in their view */
	float StaredAtSince = 0.0f;

	/** Server: world time the run that carries on after a drop ends */
	float DropRunEndTime = 0.0f;

	/** Server: keeps the run along FleeDirection going, pushing the goal on and turning only when the way runs out. True while it is moving */
	bool RunAlongFlee();

	/** Server: picks the one direction it runs in, favouring open ground that leads away from the others and from the grab spot */
	void PickFleeDirection();

	/** Server: points the run at the furthest spot along that direction the navigation actually reaches. False when there is no room left to run that way */
	bool AdvanceFleeGoal();

	/** Server: while carrying someone, cuts Room short so the run ends inside the play area, never in the edge field where the hand would take the player */
	float KeepRunInPlayArea(const FVector& Origin, const FVector& Direction, float Room) const;

	/** How far inside the edge of the play area a run with someone on its shoulder stops */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0, Units = "cm"))
	float CarryPlayAreaMargin = 1000.0f;

	/** The edge field on this map, found once. Its play area is where a run with someone on its shoulder stays */
	mutable TWeakObjectPtr<class AEdgeFieldDeathZone> EdgeField;

	/** If true, the edge field has been looked for */
	mutable bool bLookedForEdgeField = false;

	/** Server: puts the player in the sack and starts the clock */
	void StartCarry(class ADimhallowCharacter* Player);

	/** Server: sets the player down in front of it and lets them go */
	void StopCarry();

	/** Sets down whoever it carries when it dies */
	virtual void OnDied() override { if (CarriedPlayer) StopCarry(); }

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

protected:

	//~Begin AActor/AMonsterBase interface
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void UpdateState() override;
	virtual bool TakeAttackVictim(class ADimhallowCharacter* Player) override;
	virtual void OnHit(float Damage, AController* EventInstigator, AActor* DamageCauser) override;
	virtual bool CanTouchAttack() const override;
	virtual UAnimSequence* GetPostureAnimation(float& OutPlayRate) const override;
	//~End AActor/AMonsterBase interface

	/** Updates the record of which players are in sight and since when */
	void UpdateSeenPlayers();
};
