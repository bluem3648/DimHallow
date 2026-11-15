#include "Monster/KidnapperMonster.h"
#include "Monster/HealthComponent.h"
#include "Monster/LightSourceComponent.h"
#include "gogamesoCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AKidnapperMonster::AKidnapperMonster()
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BodyMesh(TEXT("/Game/Monster/Kidnapper/SK_Kidnapper.SK_Kidnapper"));

	if (BodyMesh.Succeeded())
	{
		// feet on the bottom of the capsule; the mesh faces +Y, so turn it to face forward
		GetMesh()->SetSkeletalMeshAsset(BodyMesh.Object);
		GetMesh()->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()), FRotator(0.0f, -90.0f, 0.0f));
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> WalkAnim(TEXT("/Game/Monster/Kidnapper/Anims/A_Kidnapper_Walk.A_Kidnapper_Walk"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> ChaseAnim(TEXT("/Game/Monster/Kidnapper/Anims/A_Kidnapper_Chase.A_Kidnapper_Chase"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> GrabAnim(TEXT("/Game/Monster/Kidnapper/Anims/A_Kidnapper_Grab.A_Kidnapper_Grab"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> CarryAnim(TEXT("/Game/Monster/Kidnapper/Anims/A_Kidnapper_Carry.A_Kidnapper_Carry"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> CarryRunAnim(TEXT("/Game/Monster/Kidnapper/Anims/A_Kidnapper_CarryRun.A_Kidnapper_CarryRun"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> HitAnim(TEXT("/Game/Monster/Kidnapper/Anims/A_Kidnapper_Hit.A_Kidnapper_Hit"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> FleeAnim(TEXT("/Game/Monster/Kidnapper/Anims/A_Kidnapper_Flee.A_Kidnapper_Flee"));

	if (WalkAnim.Succeeded()) WalkAnimation = WalkAnim.Object;
	if (ChaseAnim.Succeeded()) MoveAnimation = ChaseAnim.Object;
	if (GrabAnim.Succeeded()) AttackAnimation = GrabAnim.Object;
	if (CarryAnim.Succeeded()) CarryAnimation = CarryAnim.Object;
	if (CarryRunAnim.Succeeded()) CarryRunAnimation = CarryRunAnim.Object;
	if (HitAnim.Succeeded()) HitReactAnimation = HitAnim.Object;
	if (FleeAnim.Succeeded()) FleeRunAnimation = FleeAnim.Object;

	// the flinch runs 0.85 s: the arms fly up over its face, then the guard is held. It stands still for
	// all of it, so the run away starts out of the guard rather than dragging it along the ground
	HitReactDuration = 0.85f;
	HitReactRate = 1.0f;

	// the clips play as made
	bPlayClipsAsMade = true;

	// the walk covers about 146 cm/s at its normal rate. The chase covers 200 cm/s, and its asset already plays it 1.5 times as fast
	WalkAnimationSpeed = 146.0f;
	MoveAnimationSpeed = 300.0f;

	// slower than a sprinting player, faster than a walking one
	ChaseSpeed = 500.0f;

	// the grab is a pounce: its legs and hips are part of the move, so the whole body plays it and stands still while it does
	bFullBodyAttackAnimation = true;

	// the arms clamp shut 0.68 s into the grab
	AttackAnimationHitTime = 0.68f;
	AttackAnimationRate = 1.0f;

	// the clip starts 0.28 s in so the clamp lands as the windup ends, leaving 1.52 s of it to play out before the chase resumes
	AttackResumeDelay = 1.52f;
	AttackCooldown = 2.5f;

	// it carries players off instead of hurting them
	AttackDamage = 0.0f;

	// head and shoulders over a player, so one slung over its shoulder reads as a load
	// rather than a wrestle. This also grows the capsule: see the map module note in README.md
	BodyScale = 1.45f;

}

void AKidnapperMonster::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AKidnapperMonster, CarriedPlayer);
}

void AKidnapperMonster::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// never leave a player locked to a monster that is going away
	if (HasAuthority() && CarriedPlayer)
	{
		StopCarry();
	}

	Super::EndPlay(EndPlayReason);
}

void AKidnapperMonster::OnRep_CarriedPlayer()
{
	// every machine starts the limp swing from the same moment it sees the load appear
	CarryStartTime = GetWorld()->GetTimeSeconds();

	// the player and this monster arrive in either order, so the player's own handler can run
	// while it still thinks nobody has it. Make sure their capsule stops pushing off our body,
	// which otherwise shoves them off the shoulder and leaves a gap
	if (CarriedPlayer && CarriedPlayer->GetCapsuleComponent())
	{
		CarriedPlayer->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}
}

PlayerBodyPose::FHangSettings AKidnapperMonster::GetVictimHangSettings() const
{
	// folded over the shoulder rather than speared: a deep fold, the head hanging down
	// the monster's back and only a slow sway, since it is walking rather than thrashing
	PlayerBodyPose::FHangSettings Settings;
	Settings.FoldAngle = 72.0f;
	Settings.HeadDrop = 30.0f;
	Settings.SwingAngle = 9.0f;
	Settings.SwingRate = 1.3f;
	Settings.LegTrail = 0.55f;
	return Settings;
}

float AKidnapperMonster::GetExecuteTime() const
{
	return CarriedPlayer ? GetWorld()->GetTimeSeconds() - CarryStartTime : Super::GetExecuteTime();
}

float AKidnapperMonster::GetHeldProgress() const
{
	if (!CarriedPlayer || CarryDuration <= 0.0f)
	{
		return -1.0f;
	}

	// CarryStartTime is set wherever the load is seen to appear, so this runs down the same on every machine
	const float Gone = (GetWorld()->GetTimeSeconds() - CarryStartTime) / CarryDuration;
	return FMath::Clamp(1.0f - Gone, 0.0f, 1.0f);
}

FVector AKidnapperMonster::GetSpectatePivot() const
{
	// Take it from the mesh, never from an actor location. A character's movement smooths its
	// mesh by shifting it away from the capsule, so the root, the collision capsule, the debug
	// draw and the replicated position all sit where the body is NOT drawn. Aiming the camera at
	// any of those leaves the monster off to one side, by an amount that changes with the frame
	// rate. The mesh component carries that smoothing, so it is where the body actually appears
	// Take it from a bone, not from the component or the actor. Those three all sit in the same
	// place, and the body is drawn well away from them: the skeleton carries the body off its
	// own origin. The carried player is placed from these same bones and does ride on the
	// shoulder you can see, so bones are what follows the drawn body
	const USkeletalMeshComponent* Body = GetMesh();

	if (Body && Body->GetSkeletalMeshAsset())
	{
		const FVector Shoulder = Body->GetBoneLocation(SeatShoulderBone);
		const FVector Neck = Body->GetBoneLocation(SeatNeckBone);

		if (!Shoulder.IsNearlyZero() && !Neck.IsNearlyZero())
		{
			return FMath::Lerp(Shoulder, Neck, 0.5f);
		}
	}

	return GetActorLocation() + FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 0.4f);
}

UAnimSequence* AKidnapperMonster::GetPostureAnimation(float& OutPlayRate) const
{
	const float Speed = GetVelocity().Size2D();
	UAnimSequence* Clip = nullptr;
	float ClipSpeed = 1.0f;

	if (CarriedPlayer)
	{
		// which carry clip it is on comes from the speed rather than from the server's flee flag, so
		// every machine picks the same one off replicated movement alone
		const bool bRunning = CarryRunAnimation && Speed >= CarryRunMinSpeed;
		Clip = bRunning ? CarryRunAnimation.Get() : CarryAnimation.Get();
		ClipSpeed = bRunning ? CarryRunAnimationSpeed : CarryAnimationSpeed;
	}
	else if (FleeRunAnimation && GetState() == EMonsterState::Flee)
	{
		// running from a light or a shot. The state is replicated, so every machine agrees on it
		Clip = FleeRunAnimation.Get();
		ClipSpeed = FleeRunAnimationSpeed;
	}

	if (!Clip)
	{
		return nullptr;
	}

	// the clip takes over the whole body, paced by how fast it is actually moving so the feet stay with
	// the ground, and capped so a clip never scurries when the speed outruns its stride
	OutPlayRate = Speed >= MoveAnimationMinSpeed ? FMath::Min(Speed / FMath::Max(ClipSpeed, 1.0f), PostureAnimationMaxRate) : 0.0f;
	return Clip;
}

void AKidnapperMonster::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// the carried player rides on the shoulder. This runs on every machine, not just the server:
	// it is worked out from replicated state, and the owning client would otherwise turn its own
	// pawn back to face wherever its controller points
	if (CarriedPlayer)
	{
		if (HasAuthority() && (!IsValid(CarriedPlayer) || !CarriedPlayer->CanPlay()))
		{
			StopCarry();
		}
		else if (IsValid(CarriedPlayer))
		{
			// ride on the shoulder. Taking the seat from two bones keeps it right whichever way
			// the mesh's own axes point, and it follows the carry walk's heave by itself
			const FVector Shoulder = GetMesh()->GetBoneLocation(SeatShoulderBone);
			const FVector Neck = GetMesh()->GetBoneLocation(SeatNeckBone);
			const FVector Seat = FMath::Lerp(Shoulder, Neck, SeatTowardNeck) + FVector(0.0f, 0.0f, SeatLift);
			// the actor origin sits at the middle of their capsule, which is roughly their belly
			CarriedPlayer->SetActorLocationAndRotation(Seat, FRotator(0.0f, GetActorRotation().Yaw + CarriedYaw, 0.0f),
				false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
}

void AKidnapperMonster::StartScare(const FVector& ThreatLocation)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bNewScare = Now >= ScaredUntilTime;

	ScareFrom = ThreatLocation;
	ScaredUntilTime = Now + ScaredDuration;

	// whoever it was after is forgotten: it starts over once it has calmed down
	ChaseTarget = nullptr;
	SeenPlayers.Empty();

	if (IsAttacking())
	{
		CancelAttack();
	}

	// a light held on it keeps the run going, but the arms only fly up the first time
	if (bNewScare)
	{
		SetState(EMonsterState::Flee);
		StopMove();
		StartHitReact();
	}
}

void AKidnapperMonster::RunFromScare()
{
	FVector Away = (GetActorLocation() - ScareFrom).GetSafeNormal2D();

	if (Away.IsNearlyZero())
	{
		Away = -GetActorForwardVector().GetSafeNormal2D();
	}

	// straight away from it where the navigation allows, else further and further off to either side
	static const float YawOffsets[] = { 0.0f, 40.0f, -40.0f, 80.0f, -80.0f, 130.0f, -130.0f };

	for (const float YawOffset : YawOffsets)
	{
		FVector Goal = GetActorLocation() + Away.RotateAngleAxis(YawOffset, FVector::UpVector) * ScaredDistance;

		if (ProjectToNav(Goal) && MoveToward(Goal, ScaredSpeed))
		{
			SetDebugTarget(Goal);
			return;
		}
	}
}

void AKidnapperMonster::OnHit(float Damage, AController* EventInstigator, AActor* DamageCauser)
{
	// away from whoever fired, or failing that from whatever hit it
	const APawn* Shooter = EventInstigator ? EventInstigator->GetPawn() : nullptr;
	const AActor* Source = Shooter ? static_cast<const AActor*>(Shooter) : DamageCauser;
	const FVector Threat = Source ? Source->GetActorLocation() : GetActorLocation() - GetActorForwardVector() * 100.0f;

	// a shot while it has someone on its shoulder costs it the load
	if (CarriedPlayer)
	{
		DropVictimAndFlee(Threat);
		return;
	}

	StartScare(Threat);
}

bool AKidnapperMonster::FindLightThreat(FVector& OutThreat) const
{
	TArray<ULightSourceComponent*> Lights;
	GetLightsShiningOnMe(Lights);

	if (Lights.Num() == 0)
	{
		return false;
	}

	// the middle of them all, so two torches from either side do not cancel each other out into a
	// direction it would run straight back along
	FVector Threat = FVector::ZeroVector;

	for (const ULightSourceComponent* Light : Lights)
	{
		Threat += Light->GetSourceLocation();
	}

	OutThreat = Threat / Lights.Num();
	return true;
}

void AKidnapperMonster::DropVictimAndFlee(const FVector& ThreatLocation)
{
	// setting them down starts the calm after a drop, so it leaves them alone while they get up and away
	StopCarry();
	StartScare(ThreatLocation);
}

bool AKidnapperMonster::CanTouchAttack() const
{
	// it sets a player down right in front of itself, well inside its own reach, so walking into them
	// has to count for nothing until the calm after a drop is over. Its eyes are closed to them too:
	// see the calm in UpdateState
	const UWorld* World = GetWorld();

	return CarriedPlayer == nullptr && World && World->GetTimeSeconds() >= CalmUntilTime && World->GetTimeSeconds() >= ScaredUntilTime;
}

bool AKidnapperMonster::TakeAttackVictim(AgogamesoCharacter* Player)
{
	// the Kidnapper never hurts anyone: it takes the first player it catches and leaves the rest alone
	if (HasAuthority() && !CarriedPlayer && IsValid(Player) && Player->CanPlay() && !Player->IsBeingExecuted())
	{
		StartCarry(Player);
	}

	return true;
}

void AKidnapperMonster::StartCarry(AgogamesoCharacter* Player)
{
	CarriedPlayer = Player;
	CarryEndTime = GetWorld()->GetTimeSeconds() + CarryDuration;

	// out of here first: one direction, flat out. It is picked while the others are still on record,
	// so the run can lead away from them
	GrabLocation = GetActorLocation();
	bFleeingWithVictim = true;
	FleeEndTime = GetWorld()->GetTimeSeconds() + FleeTimeout;
	PickFleeDirection();
	AdvanceFleeGoal();

	ChaseTarget = nullptr;
	SeenPlayers.Empty();

	// locks their input and tells every machine they are held
	Player->BeginExecutionOnServer(this);

	OnRep_CarriedPlayer();
	ForceNetUpdate();
}

void AKidnapperMonster::StopCarry()
{
	AgogamesoCharacter* Player = CarriedPlayer;
	CarriedPlayer = nullptr;
	OnRep_CarriedPlayer();

	if (IsValid(Player))
	{
		// set them down in front, on the ground rather than inside us
		FVector Drop = GetActorLocation() + GetActorForwardVector().GetSafeNormal2D() * DropDistance;

		if (!ProjectToNav(Drop))
		{
			Drop = GetActorLocation();
		}

		Player->EndExecutionOnServer();
		Player->SetActorLocation(Drop + FVector(0.0f, 0.0f, Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.0f),
			false, nullptr, ETeleportType::TeleportPhysics);
	}

	// walk off for a moment instead of snatching them straight back up
	bFleeingWithVictim = false;
	CalmUntilTime = GetWorld()->GetTimeSeconds() + DropCalmTime;
	ChaseTarget = nullptr;
	SeenPlayers.Empty();
	StopMove();
	ForceNetUpdate();
}

void AKidnapperMonster::PickFleeDirection()
{
	// the room to run is read off the navigation, so measure from a point that is on it
	FVector Origin = GetActorLocation();
	ProjectToNav(Origin);

	// the way it would rather go: away from the rest of the group, who are on record at the grab, and
	// away from the grab spot itself, which only counts once it has already been running
	FVector Preferred = FVector::ZeroVector;
	const APawn* Victim = CarriedPlayer;

	for (const TPair<TWeakObjectPtr<APawn>, FSeenPlayer>& Seen : SeenPlayers)
	{
		const APawn* Player = Seen.Key.Get();

		if (Player && Player != Victim)
		{
			Preferred += (Origin - Player->GetActorLocation()).GetSafeNormal2D();
		}
	}

	Preferred = (Preferred + (Origin - GrabLocation).GetSafeNormal2D()).GetSafeNormal2D();

	// walk the circle from where it is facing and keep the way with the most room to run, counting a way
	// that also leads away from the others as the better one
	const int32 Tries = FMath::Max(FleeDirectionTries, 1);
	const float StartYaw = GetActorRotation().Yaw;

	FleeDirection = GetActorForwardVector().GetSafeNormal2D();
	float BestScore = -1.0f;

	for (int32 Try = 0; Try < Tries; ++Try)
	{
		const FVector Direction = FRotator(0.0f, StartYaw + 360.0f * Try / Tries, 0.0f).Vector();

		// how far the navigation lets it run that way before the floor runs out
		FVector Blocked;
		const float Room = UNavigationSystemV1::NavigationRaycast(this, Origin, Origin + Direction * FleeDistance, Blocked)
			? FVector::Dist2D(Origin, Blocked) : FleeDistance;

		// room to run is what matters; pointing the way it would rather go only tips the balance
		const float Openness = FleeDistance > 0.0f ? Room / FleeDistance : 0.0f;
		const float Away = Preferred.IsNearlyZero() ? 1.0f : (FVector::DotProduct(Direction, Preferred) + 1.0f) * 0.5f;
		const float Score = Openness * (1.0f - FleeAwayFromPlayersWeight + FleeAwayFromPlayersWeight * Away);

		if (Score > BestScore)
		{
			BestScore = Score;
			FleeDirection = Direction;
		}
	}
}

bool AKidnapperMonster::AdvanceFleeGoal()
{
	// a goal the navigation cannot reach is turned down outright, and on a map smaller than FleeDistance
	// that would end the run before it began. So the goal is only ever the furthest spot along the line
	// that the navigation really does reach, and it is pushed on again each time it is reached
	FVector Origin = GetActorLocation();
	ProjectToNav(Origin);

	// stay clear of the edge the ray found, and don't bother running a step shorter than this
	const float EdgeMargin = 80.0f;
	const float MinStep = 200.0f;

	const float Left = FleeDistance - FVector::Dist2D(Origin, GrabLocation);

	if (Left < MinStep || FleeDirection.IsNearlyZero())
	{
		return false;
	}

	FVector Blocked;
	const float Room = UNavigationSystemV1::NavigationRaycast(this, Origin, Origin + FleeDirection * Left, Blocked)
		? FVector::Dist2D(Origin, Blocked) - EdgeMargin : Left;

	if (Room < MinStep)
	{
		return false;
	}

	FleeGoal = Origin + FleeDirection * Room;
	ProjectToNav(FleeGoal);
	return true;
}

void AKidnapperMonster::PickCarryGoal()
{
	// head away from where the grab happened, as far as the navigation will take us
	UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(GetWorld());
	CarryGoal = GetActorLocation();

	if (!NavSystem)
	{
		return;
	}

	FNavLocation Found;
	float Best = -1.0f;

	for (int32 Try = 0; Try < 8; ++Try)
	{
		if (NavSystem->GetRandomReachablePointInRadius(GetActorLocation(), CarryAwayDistance, Found))
		{
			const float Distance = FVector::DistSquared(Found.Location, GetActorLocation());

			if (Distance > Best)
			{
				Best = Distance;
				CarryGoal = Found.Location;
			}
		}
	}
}

void AKidnapperMonster::UpdateState()
{
	const float Now = GetWorld()->GetTimeSeconds();

	// carrying someone off: run clear of the grab spot first, then walk away with them until the time is up
	if (CarriedPlayer)
	{
		// a torch caught up with it: the load goes down where it stands and it runs on with nothing.
		// A shot does the same, from OnHit
		FVector LightThreat;

		if (FindLightThreat(LightThreat))
		{
			DropVictimAndFlee(LightThreat);
			return;
		}

		if (Now >= CarryEndTime)
		{
			StopCarry();
			return;
		}

		// straight out of the grab it runs flat out, the one way it picked, until it is clear of the spot
		if (bFleeingWithVictim)
		{
			if (Now < FleeEndTime && FVector::Dist2D(GetActorLocation(), GrabLocation) < FleeDistance)
			{
				SetState(EMonsterState::Flee);

				// the state change above stops the move it was on, so the run is asked for after it
				bool bRunning = MoveToward(FleeGoal, FleeSpeed, 100.0f) && IsMoving();

				// reached the end of what the navigation gave it: push the goal on along the same line
				if (!bRunning && AdvanceFleeGoal())
				{
					bRunning = MoveToward(FleeGoal, FleeSpeed, 100.0f);
				}

				// that line is out of room: turn once, into whatever still leads away from the grab
				if (!bRunning)
				{
					PickFleeDirection();
					bRunning = AdvanceFleeGoal() && MoveToward(FleeGoal, FleeSpeed, 100.0f);
				}

				if (bRunning)
				{
					SetDebugTarget(FleeGoal);
					return;
				}
			}

			// far enough, out of time, or boxed in: walk on from wherever it got to
			bFleeingWithVictim = false;
			PickCarryGoal();
		}

		ClearDebugTarget();
		SetState(EMonsterState::Wander);

		// keep going to the spot picked when the run ended; once there, pick another and walk on
		if (!MoveToward(CarryGoal, CarrySpeed, 80.0f) || !IsMoving())
		{
			PickCarryGoal();
			MoveToward(CarryGoal, CarrySpeed, 80.0f);
		}

		return;
	}

	UpdateSeenPlayers();

	// a torch held on it frightens it, and keeps frightening it for as long as it is lit
	FVector LightThreat;

	if (FindLightThreat(LightThreat))
	{
		StartScare(LightThreat);
	}

	// frightened: the arms go up on the spot, and the run starts as the flinch ends
	if (Now < ScaredUntilTime)
	{
		if (IsHitReacting())
		{
			ClearDebugTarget();
			StopMove();
			return;
		}

		SetState(EMonsterState::Flee);

		// one leg of the run at a time, so a light that follows it is answered on the next one
		if (!IsMoving())
		{
			RunFromScare();
		}

		return;
	}

	if (IsAttacking())
	{
		return;
	}

	// just set someone down: leave everyone alone for a moment and walk off
	if (Now < CalmUntilTime)
	{
		SeenPlayers.Empty();
		ChaseTarget = nullptr;
		ClearDebugTarget();
		SetState(EMonsterState::Wander);
		TickWander();
		return;
	}

	// keep our target until we've lost them for LoseSightTime, which is when they drop out of the record.
	// other players coming into sight or getting closer don't change it
	if (!SeenPlayers.Contains(ChaseTarget))
	{
		ChaseTarget = nullptr;

		// pick whoever came into sight first out of the players we can see right now
		float EarliestTime = TNumericLimits<float>::Max();

		for (const TPair<TWeakObjectPtr<APawn>, FSeenPlayer>& Seen : SeenPlayers)
		{
			if (Seen.Value.LastSeenTime == Now && Seen.Value.FirstSeenTime < EarliestTime)
			{
				EarliestTime = Seen.Value.FirstSeenTime;
				ChaseTarget = Seen.Key;
			}
		}
	}

	if (const APawn* Target = ChaseTarget.Get())
	{
		SetDebugTarget(Target->GetActorLocation());

		// no roar: the chase starts the moment we see them
		if (FVector::Dist(GetActorLocation(), Target->GetActorLocation()) <= AttackStartRange)
		{
			StartAttack(Target->GetActorLocation());
		}
		else
		{
			SetState(EMonsterState::Chase);
			MoveToward(Target->GetActorLocation(), ChaseSpeed, AttackStartRange * 0.5f);
		}

		return;
	}

	// nobody to chase
	ClearDebugTarget();

	SetState(EMonsterState::Wander);
	TickWander();
}

void AKidnapperMonster::UpdateSeenPlayers()
{
	const float Now = GetWorld()->GetTimeSeconds();

	TArray<APawn*> VisiblePlayers;
	GetVisiblePlayers(VisiblePlayers);

	for (APawn* Player : VisiblePlayers)
	{
		FSeenPlayer* Seen = SeenPlayers.Find(Player);

		// new to the record?
		if (!Seen)
		{
			Seen = &SeenPlayers.Add(Player);
			Seen->FirstSeenTime = Now;
		}

		Seen->LastSeenTime = Now;
	}

	// forget players who are gone, dead, or out of sight for too long. They start over if we see them again
	for (auto It = SeenPlayers.CreateIterator(); It; ++It)
	{
		const APawn* Player = It.Key().Get();
		const UHealthComponent* Health = Player ? Player->FindComponentByClass<UHealthComponent>() : nullptr;

		const auto* Character = Cast<AgogamesoCharacter>(Player);
		if (!Player || (Character && !Character->CanPlay()) || (Health && Health->IsDead()) || Now - It.Value().LastSeenTime > LoseSightTime)
		{
			It.RemoveCurrent();
		}
	}
}
