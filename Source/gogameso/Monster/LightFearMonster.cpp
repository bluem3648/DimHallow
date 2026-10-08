#include "Monster/LightFearMonster.h"
#include "Monster/HealthComponent.h"
#include "Monster/LightSourceComponent.h"
#include "Monster/LightSourceSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

void ALightFearMonster::UpdateState()
{
	const float Now = GetWorld()->GetTimeSeconds();

	// is light shining on us? drop everything and run, even in the middle of an attack
	if (const ULightSourceComponent* Light = FindLightShiningOnMe())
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

			FleeFrom(Light->GetSourceLocation());
		}
		else if (!IsMoving())
		{
			// still lit at the end of the run, keep going
			FleeFrom(Light->GetSourceLocation());
		}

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

	// look for a player to chase
	if (APawn* VisiblePlayer = FindVisiblePlayer())
	{
		ChaseTarget = VisiblePlayer;
		LastSeenTime = Now;
	}
	else if (Now - LastSeenTime > LoseSightTime)
	{
		// lost them
		ChaseTarget = nullptr;
	}

	if (const APawn* Target = ChaseTarget.Get())
	{
		const UHealthComponent* TargetHealth = Target->FindComponentByClass<UHealthComponent>();

		if (TargetHealth && TargetHealth->IsDead())
		{
			ChaseTarget = nullptr;
		}
		else if (FVector::Dist(GetActorLocation(), Target->GetActorLocation()) <= AttackStartRange)
		{
			StartAttack(Target->GetActorLocation());
			return;
		}
		else
		{
			SetState(EMonsterState::Chase);
			MoveToward(Target->GetActorLocation(), ChaseSpeed, AttackStartRange * 0.5f);
			return;
		}
	}

	// nobody to chase
	SetState(EMonsterState::Wander);
	TickWander();
}

void ALightFearMonster::FleeFrom(const FVector& LightLocation)
{
	FVector AwayDirection = (GetActorLocation() - LightLocation).GetSafeNormal2D();

	if (AwayDirection.IsNearlyZero())
	{
		AwayDirection = -GetActorForwardVector();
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
