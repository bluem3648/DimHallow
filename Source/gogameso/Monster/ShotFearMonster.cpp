#include "Monster/ShotFearMonster.h"
#include "Monster/HealthComponent.h"
#include "gogamesoCharacter.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"

void AShotFearMonster::UpdateState()
{
	const float Now = GetWorld()->GetTimeSeconds();

	// keep running until we're far enough from where we were hit, or have run for long enough
	if (GetState() == EMonsterState::Flee)
	{
		const bool bFarEnough = FVector::Dist2D(GetActorLocation(), FleeOrigin) >= FleeDistance;
		const bool bTimedOut = Now - FleeStartTime >= FleeMaxDuration;

		if (!bFarEnough && !bTimedOut)
		{
			if (!IsMoving())
			{
				FleeStep();
			}

			return;
		}
	}

	UpdateSeenPlayers();

	// attacks always play out in full, unless we're hit
	if (IsAttacking())
	{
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

void AShotFearMonster::OnHit(float Damage, AController* EventInstigator, AActor* DamageCauser)
{
	// drop everything and run, even in the middle of an attack
	if (IsAttacking())
	{
		CancelAttack();
	}

	// run from whoever hit us. Failing that, from whatever hit us
	const APawn* Attacker = EventInstigator ? EventInstigator->GetPawn() : nullptr;

	if (Attacker)
	{
		FleeOrigin = Attacker->GetActorLocation();
	}
	else
	{
		FleeOrigin = DamageCauser ? DamageCauser->GetActorLocation() : GetActorLocation();
	}

	FleeStartTime = GetWorld()->GetTimeSeconds();

	// forget who we were after. They start over if we see them again
	ChaseTarget = nullptr;
	SeenPlayers.Empty();

	ClearDebugTarget();

	// being hit again while fleeing starts a new run from the new attacker
	SetState(EMonsterState::Flee);
	StopMove();

	FleeStep();
}

void AShotFearMonster::UpdateSeenPlayers()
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

void AShotFearMonster::FleeStep()
{
	FVector AwayDirection = (GetActorLocation() - FleeOrigin).GetSafeNormal2D();

	if (AwayDirection.IsNearlyZero())
	{
		// hit from right on top of us, so any way out will do
		AwayDirection = -GetActorForwardVector().GetSafeNormal2D();
	}

	// run straight away if possible, otherwise turn further and further to either side. Shorter legs are a last resort for tight spots
	static const float YawOffsets[] = { 0.0f, 30.0f, -30.0f, 60.0f, -60.0f, 90.0f, -90.0f, 135.0f, -135.0f };
	static const float DistanceScales[] = { 1.0f, 0.5f };

	for (const float DistanceScale : DistanceScales)
	{
		for (const float YawOffset : YawOffsets)
		{
			FVector Goal = GetActorLocation() + AwayDirection.RotateAngleAxis(YawOffset, FVector::UpVector) * FleeStepDistance * DistanceScale;

			if (ProjectToNav(Goal) && MoveToward(Goal, FleeSpeed))
			{
				return;
			}
		}
	}
}
