#pragma once

#include "CoreMinimal.h"
#include "MonsterBase.h"
#include "AltarDiggerMonster.generated.h"

class ARitualAltarActor;

/** How far out of the ground an altar digger is */
UENUM(BlueprintType)
enum class EAltarDiggerPhase : uint8
{
	/** Hidden under the floor, waiting for a player */
	Buried,
	/** Digging its way out */
	Emerging,
	/** On its feet and hunting */
	Out,
	/** Digging itself back into the ground, gone for good once it is under */
	Burrowing
};

/**
 *  Small, frail monster that digs itself out of the ground to get in the way of the ritual at the altar
 *  The altar keeps sending them while the ritual is performed (ARitualAltarActor). One placed in a level waits buried until somebody performs the ritual at the altar nearby, climbs out, then scuttles after the closest player it sees and
 *  slams both hands down. Once the ritual is finished it digs itself back into the ground and is gone.
 *  Placed away from any altar, it comes out when a player walks near instead
 *  Any blow, even a bare fist, sends it flying and kills it. The body disappears shortly after
 */
UCLASS()
class DIMHALLOW_API AAltarDiggerMonster : public AMonsterBase
{
	GENERATED_BODY()
	friend class FAltarDiggerTest;

protected:

	/** Climbing out of the ground, from fully buried to standing. Played once */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Emerge")
	TObjectPtr<UAnimSequence> EmergeAnimation;

	/** Digging itself back in, from standing to fully under the ground. Played once */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Burrow")
	TObjectPtr<UAnimSequence> BurrowAnimation;

	/** Time into the burrowing until which a blow still reaches the part of the body above ground */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Burrow", meta = (ClampMin = 0, Units = "s"))
	float BurrowHittableTime = 1.8f;

	/** An altar this close is the one whose ritual it comes out for */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Ritual", meta = (ClampMin = 0, Units = "cm"))
	float AltarRange = 2500.0f;

	/** Longest random wait between the start of the ritual and digging out, so several don't break the ground at the same moment */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Ritual", meta = (ClampMin = 0, Units = "s"))
	float MaxEmergeDelay = 3.0f;

	/** With no altar in range, a player this close to where it is buried makes it dig its way out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Emerge", meta = (ClampMin = 0, Units = "cm"))
	float EmergeDistance = 500.0f;

	/** Time into the climb when enough of the body is above ground to be hit. Before that nothing can touch it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Emerge", meta = (ClampMin = 0, Units = "s"))
	float EmergeHittableTime = 1.05f;

	/** How long to keep chasing a player it can no longer see */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sight", meta = (ClampMin = 0, Units = "s"))
	float LoseSightTime = 4.0f;

	/** How fast a blow throws the body away from whoever struck it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Launch", meta = (ClampMin = 0, Units = "cm/s"))
	float LaunchSpeed = 450.0f;

	/** How fast a blow throws the body upwards */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Launch", meta = (ClampMin = 0, Units = "cm/s"))
	float LaunchLift = 280.0f;

	/** Fastest the limp body tumbles, in degrees per second. The direction is random for every blow, so no two bodies fall alike */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Launch", meta = (ClampMin = 0))
	float LaunchTumble = 420.0f;

	/** How hard the head, arms and legs are flung about, each its own way, on top of the launch */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Launch", meta = (ClampMin = 0, Units = "cm/s"))
	float LaunchFlail = 220.0f;

	/** How long the body lies there after it died before it disappears */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Death", meta = (ClampMin = 0.1, Units = "s"))
	float CorpseVanishTime = 2.5f;

	/** Smoke that swallows the body as it disappears. None makes it disappear without any */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Death")
	TSubclassOf<class ASmokePuffActor> VanishSmokeClass;

	/** How long after the smoke starts the body is taken away, so the smoke is thick enough to hide it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Death", meta = (ClampMin = 0.01, Units = "s"))
	float VanishHideDelay = 0.3f;

	/** How far out of the ground it is, on every machine */
	UPROPERTY(ReplicatedUsing = OnRep_Phase, VisibleInstanceOnly, Category="Monster|Emerge")
	EAltarDiggerPhase Phase = EAltarDiggerPhase::Buried;

	/** Velocity the killing blow gave the body. Set before it dies, so every machine throws it the same way */
	UPROPERTY(Replicated)
	FVector_NetQuantize LaunchVelocity = FVector::ZeroVector;

public:

	/** Sets up the body, its clips and how weak it is */
	AAltarDiggerMonster();

	/** Lets the body be touched once it is far enough out of the ground */
	virtual void Tick(float DeltaTime) override;

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Remembers which way the blow throws the body, then dies from it */
	virtual float TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	/** Server: starts digging out of the ground, if it is still buried */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Monster|Emerge")
	void Emerge();

	/** Server: digs itself back into the ground and disappears. Does nothing unless it is out */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Monster|Burrow")
	void Burrow();

	/** Returns how far out of the ground it is */
	UFUNCTION(BlueprintPure, Category="Monster|Emerge")
	EAltarDiggerPhase GetPhase() const { return Phase; }

	/** Light enough for a bare fist to send flying */
	virtual bool IsHurtByPunch() const override { return true; }

	/** Nobody is frightened by what is still under the floor */
	virtual bool IsFrighteningToSee() const override { return Phase != EAltarDiggerPhase::Buried && Super::IsFrighteningToSee(); }

	/** Stays put until it is out of the ground */
	virtual bool CanRoam() const override { return Phase == EAltarDiggerPhase::Out && Super::CanRoam(); }

protected:

	/** Starts buried */
	virtual void BeginPlay() override;

	/** Digs out for the ritual, hunts the closest player in sight or wanders, and digs back in when the ritual is done */
	virtual void UpdateState() override;

	/** Holds the first frame of the climb while buried, then plays it. Plays the burrowing on the way back */
	virtual UAnimSequence* GetPostureAnimation(float& OutPlayRate) const override;

	/** It attacks when it means to, not on contact */
	virtual bool CanTouchAttack() const override { return false; }

	/** Too small to break a door down */
	virtual bool CanBreakDoors() const override { return false; }

	/** Has the body disappear after CorpseVanishTime */
	virtual void OnDied() override;

	/** Throws the limp body along LaunchVelocity */
	virtual void OnWentLimp() override;

	/** Shows the body and starts the climb on clients */
	UFUNCTION()
	void OnRep_Phase();

private:

	/** Server: moves on to the next phase */
	void SetPhase(EAltarDiggerPhase NewPhase);

	/** Server: the closest altar within AltarRange, or null */
	ARitualAltarActor* FindAltar();

	/** Turns the capsule's collision and walking on or off */
	void SetTouchable(bool bNewTouchable);

	/** Shows or hides the body for the current phase and keeps its pose up to date while it is hidden */
	void ShowPhase();

	/** World time the current phase started on this machine */
	float PhaseStartTime = 0.0f;

	/** Whether the capsule can be touched right now */
	bool bTouchable = true;

	/** Server: altar whose ritual it gets in the way of */
	TWeakObjectPtr<ARitualAltarActor> Altar;

	/** Server: world time it digs out for the ritual, or negative while nobody performed it yet */
	float EmergeTime = -1.0f;

	/** Every machine: smoke pours out where the body lies on this machine, then the body is hidden in it */
	void Vanish();

	/** Every machine: starts the smoke, then hides the body */
	FTimerHandle VanishTimer;

	/** Server: removes the actor after delay seconds, instead of any removal set before */
	void RemoveAfter(float Delay);

	/** Server: removes the actor once it is under the ground or its body has lain there long enough */
	FTimerHandle RemoveTimer;

	/** Server: player being hunted */
	TWeakObjectPtr<APawn> Prey;

	/** Server: world time the prey was last seen */
	float PreySeenTime = 0.0f;

	/** Server: world time the next attack may start */
	float NextAttackTime = 0.0f;
};
