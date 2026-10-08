#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "MonsterBase.generated.h"

class AAIController;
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
	Linger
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

	/** If true, draws the current state, the sight cone and the damage arc of each attack */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Debug")
	bool bShowDebug = true;

	/** Current behavior state */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Replicated, Category="Monster")
	EMonsterState State = EMonsterState::Wander;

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

public:

	/** Constructor */
	AMonsterBase();

	/** Draws debug info */
	virtual void Tick(float DeltaTime) override;

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Returns the current behavior state */
	UFUNCTION(BlueprintPure, Category="Monster")
	EMonsterState GetState() const { return State; }

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Called at a fixed interval on the server. Subclasses decide and run their state here */
	virtual void UpdateState() PURE_VIRTUAL(AMonsterBase::UpdateState, );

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

	/** Returns true if the point is inside the sight cone with no obstacle in the way */
	bool CanSeePoint(const FVector& Point, const AActor* IgnoreActor = nullptr) const;

	/** Returns the closest living player in sight, or null */
	APawn* FindVisiblePlayer() const;

	/** Returns the closest light source shining on our body, or null */
	ULightSourceComponent* FindLightShiningOnMe() const;

	/** Returns the closest lit light source in sight, or null */
	ULightSourceComponent* FindVisibleLightSource() const;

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

	/** Picks a random reachable wander point within a radius of the origin */
	bool PickWanderPoint(const FVector& Origin, float Radius, FVector& OutPoint) const;
};
