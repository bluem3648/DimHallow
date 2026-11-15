#pragma once

#include "CoreMinimal.h"
#include "MonsterBase.h"
#include "KidnapperMonster.generated.h"

/**
 *  The Kidnapper
 *  Wanders until it sees a player, then chases and grabs the first player it saw until it loses sight of them.
 *  Hunts by sight alone: no roar before the chase, and sound makes no difference to it. A torch held on
 *  it or a shot, though, throws its arms up over its face and sends it running, and makes it let go of
 *  whoever it is carrying, so the rest of the group can win a player back.
 *  It never hurts anyone. The grab stuffs the player into the sack on its back, it bolts off in one
 *  direction to get clear of where it grabbed them, then carries them at a walk for a while and puts them
 *  down wherever it has got to.
 *  Its walk, chase, grab and carry clips play exactly as made, with none of the base class's posture on top
 */
UCLASS()
class GOGAMESO_API AKidnapperMonster : public AMonsterBase
{
	GENERATED_BODY()

public:

	/** Sets up the Kidnapper's body, sack and clips */
	AKidnapperMonster();

	//~Begin AMonsterBase interface
	virtual bool SpectatesWhileHeld() const override { return true; }
	virtual FVector GetSpectatePivot() const override;
	/** The carried player is draped over the shoulder, so the base class's limp hang pose is what they wear */
	virtual bool HangsVictim() const override { return CarriedPlayer != nullptr; }
	virtual PlayerBodyPose::FHangSettings GetVictimHangSettings() const override;
	virtual float GetVictimHangAlpha() const override { return CarriedPlayer ? 1.0f : 0.0f; }
	virtual float GetExecuteTime() const override;
	virtual float GetHeldProgress() const override;
	//~End AMonsterBase interface

	/** Player riding in the sack right now, or null */
	class AgogamesoCharacter* GetCarriedPlayer() const { return CarriedPlayer; }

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

	/** Walk speed while carrying someone off */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0, Units = "cm/s"))
	float CarrySpeed = 160.0f;

	/** Run speed while it is getting clear of the spot where it grabbed someone */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, Units = "cm/s"))
	float FleeSpeed = 750.0f;

	/** How far from the grab spot that run goes, in the one direction it picked, before the carry walk takes over */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, Units = "cm"))
	float FleeDistance = 5000.0f;

	/** How long that run is given before the carry walk takes over anyway, in case the way out is tight. The run itself needs FleeDistance / FleeSpeed, so leave room for the detours around whatever is in the way */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, Units = "s"))
	float FleeTimeout = 14.0f;

	/** How many directions around itself it weighs up when picking the one it runs in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 1))
	int32 FleeDirectionTries = 16;

	/** How much leading away from the other players counts against open ground when picking that direction. 0 only looks for room to run */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, ClampMax = 1))
	float FleeAwayFromPlayersWeight = 0.5f;

	/** How far from the grab it heads before wandering on with its load */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0, Units = "cm"))
	float CarryAwayDistance = 2500.0f;

	/** How far in front of itself it sets the player down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0, Units = "cm"))
	float DropDistance = 90.0f;

	/** How long it keeps running after a light has left it or a shot landed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Fear", meta = (ClampMin = 0, Units = "s"))
	float ScaredDuration = 6.0f;

	/** Run speed while it is getting away from a light or a shot */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Fear", meta = (ClampMin = 0, Units = "cm/s"))
	float ScaredSpeed = 650.0f;

	/** How far ahead each leg of that run aims */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Fear", meta = (ClampMin = 0, Units = "cm"))
	float ScaredDistance = 1500.0f;

	/** Server: world time until which it is running from whatever frightened it */
	float ScaredUntilTime = 0.0f;

	/** Server: where that light or shot came from, the spot it puts behind it */
	FVector ScareFrom = FVector::ZeroVector;

	/** Server: starts the panic, or renews one already running. The flinch only plays when it was not already frightened */
	void StartScare(const FVector& ThreatLocation);

	/** Server: heads away from whatever frightened it, turning aside when the way back is blocked */
	void RunFromScare();

	/** Server: the middle of every light lit on it right now. False when nothing is on it */
	bool FindLightThreat(FVector& OutThreat) const;

	/** Server: a light or a shot caught it with someone on its shoulder. Sets them down and runs on with nothing */
	void DropVictimAndFlee(const FVector& ThreatLocation);

	/** How long after setting someone down before it hunts again. While this runs it neither looks for players nor grabs the ones it walks into, so the player it let go gets a head start */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0, Units = "s"))
	float DropCalmTime = 45.0f;

	/** Player in the sack. Replicated, so every machine shows the sack and hides that player */
	UPROPERTY(ReplicatedUsing = OnRep_CarriedPlayer)
	TObjectPtr<class AgogamesoCharacter> CarriedPlayer;

	/** Shows or hides the sack when the load changes */
	UFUNCTION()
	void OnRep_CarriedPlayer();

	/** Server: world time at which the current carry ends */
	float CarryEndTime = 0.0f;

	/** World time the current carry started on this machine, used as the clock for the limp swing */
	float CarryStartTime = 0.0f;

	/** Server: world time until which it leaves players alone after setting one down */
	float CalmUntilTime = 0.0f;

	/** Server: where it is heading with its load */
	FVector CarryGoal = FVector::ZeroVector;

	/** Server: picks a far away spot to carry the player to */
	void PickCarryGoal();

	/** Server: where the grab happened, the spot the run gets clear of */
	FVector GrabLocation = FVector::ZeroVector;

	/** Server: the one direction it runs in, picked at the grab and kept until it is clear */
	FVector FleeDirection = FVector::ZeroVector;

	/** Server: the point that run heads for, FleeDistance out along FleeDirection */
	FVector FleeGoal = FVector::ZeroVector;

	/** Server: true while it is still running clear of the grab spot */
	bool bFleeingWithVictim = false;

	/** Server: world time at which that run gives way to the carry walk however far it got */
	float FleeEndTime = 0.0f;

	/** Server: picks the one direction it runs in, favouring open ground that leads away from the others and from the grab spot */
	void PickFleeDirection();

	/** Server: points the run at the furthest spot along that direction the navigation actually reaches. False when there is no room left to run that way */
	bool AdvanceFleeGoal();

	/** Server: puts the player in the sack and starts the clock */
	void StartCarry(class AgogamesoCharacter* Player);

	/** Server: sets the player down in front of it and lets them go */
	void StopCarry();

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
	virtual bool TakeAttackVictim(class AgogamesoCharacter* Player) override;
	virtual void OnHit(float Damage, AController* EventInstigator, AActor* DamageCauser) override;
	virtual bool CanTouchAttack() const override;
	virtual UAnimSequence* GetPostureAnimation(float& OutPlayRate) const override;
	//~End AActor/AMonsterBase interface

	/** Updates the record of which players are in sight and since when */
	void UpdateSeenPlayers();
};
