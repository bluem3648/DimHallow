#include "Monster/LightFearMonster.h"
#include "Monster/HealthComponent.h"
#include "gogamesoCharacter.h"
#include "Monster/LightSourceComponent.h"
#include "Monster/LightSourceSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

void ALightFearMonster::UpdateState()
{
	const float Now = GetWorld()->GetTimeSeconds();

	UpdateSeenPlayers();

	// is light shining on us? drop everything and run, even in the middle of an attack
	TArray<ULightSourceComponent*> Lights;
	GetLightsShiningOnMe(Lights);

	if (Lights.Num() > 0)
	{
		if (IsAttacking())
		{
			CancelAttack();
		}

		if (GetState() != EMonsterState::Flee)
		{
			SetState(EMonsterState::Flee);

			FleeStartTime = Now;
			ChaseTarget = nullptr;

			FleeFrom(Lights);
		}
		else if (!IsMoving())
		{
			// still lit at the end of the run, keep going
			FleeFrom(Lights);
		}

		ClearDebugTarget();
		return;
	}

	if (IsAttacking())
	{
		return;
	}

	// keep fleeing for a while after the light is gone
	if (GetState() == EMonsterState::Flee && Now - FleeStartTime < FleeDuration)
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

void ALightFearMonster::UpdateSeenPlayers()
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

void ALightFearMonster::FleeFrom(const TArray<ULightSourceComponent*>& Lights)
{
	// average the directions pointing away from each light
	FVector AwayDirection = FVector::ZeroVector;

	for (const ULightSourceComponent* Light : Lights)
	{
		AwayDirection += (GetActorLocation() - Light->GetSourceLocation()).GetSafeNormal2D();
	}

	AwayDirection = AwayDirection.GetSafeNormal2D();

	if (AwayDirection.IsNearlyZero())
	{
		// lights on opposite sides cancel out, so slip out sideways between them
		const FVector FirstAway = Lights.Num() > 0 ? (GetActorLocation() - Lights[0]->GetSourceLocation()).GetSafeNormal2D() : FVector::ZeroVector;

		AwayDirection = FirstAway.IsNearlyZero() ? -GetActorForwardVector() : FVector::CrossProduct(FirstAway, FVector::UpVector);
	}

	// run straight away from the light if possible, otherwise try turning to either side
	static const float YawOffsets[] = { 0.0f, 45.0f, -45.0f, 90.0f, -90.0f };

	for (const float YawOffset : YawOffsets)
	{
		FVector Goal = GetActorLocation() + AwayDirection.RotateAngleAxis(YawOffset, FVector::UpVector) * FleeDistance;

		if (ProjectToNav(Goal) && MoveToward(Goal, FleeSpeed))
		{
			return;
		}
	}
}

bool ALightFearMonster::IsWanderPointAllowed(const FVector& Point) const
{
	const ULightSourceSubsystem* LightSources = GetWorld()->GetSubsystem<ULightSourceSubsystem>();

	if (!LightSources)
	{
		return true;
	}

	// nav points are on the floor, so test at body height
	const FVector BodyOffset(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());

	// don't stop in the light
	if (LightSources->IsPointLit(Point + BodyOffset, this))
	{
		return false;
	}

	// don't walk through the light on the way there either
	const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), GetActorLocation() - BodyOffset, Point);

	if (!Path || Path->PathPoints.Num() < 2)
	{
		return false;
	}

	const float SampleStep = 100.0f;

	for (int32 Index = 1; Index < Path->PathPoints.Num(); ++Index)
	{
		const FVector SegmentStart = Path->PathPoints[Index - 1];
		const FVector SegmentEnd = Path->PathPoints[Index];
		const int32 NumSteps = FMath::Max(FMath::CeilToInt32(FVector::Dist(SegmentStart, SegmentEnd) / SampleStep), 1);

		for (int32 Step = 1; Step <= NumSteps; ++Step)
		{
			const FVector Sample = FMath::Lerp(SegmentStart, SegmentEnd, static_cast<float>(Step) / NumSteps);

			if (LightSources->IsPointLit(Sample + BodyOffset, this))
			{
				return false;
			}
		}
	}

	return true;
}
