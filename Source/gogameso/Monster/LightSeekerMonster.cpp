#include "Monster/LightSeekerMonster.h"
#include "Monster/LightSourceComponent.h"

void ALightSeekerMonster::UpdateState()
{
	// attacks always play out in full
	if (IsAttacking())
	{
		return;
	}

	// is light shining on us? rush to where it comes from
	if (const ULightSourceComponent* Light = FindLightShiningOnMe())
	{
		bRushing = true;

		RushGoal = Light->GetSourceLocation();
		ProjectToNav(RushGoal);
	}

	// keep rushing even if we lose the light on the way, then attack on arrival
	if (bRushing)
	{
		SetState(EMonsterState::Chase);

		const bool bArrived = FVector::Dist2D(GetActorLocation(), RushGoal) <= LightArrivalRadius;

		if (bArrived || !MoveToward(RushGoal, LitChaseSpeed, LightArrivalRadius * 0.5f))
		{
			bRushing = false;

			StartAttack();
		}

		return;
	}

	// can we see a light? walk towards it
	if (const ULightSourceComponent* Light = FindVisibleLightSource())
	{
		SetState(EMonsterState::Chase);

		FVector Goal = Light->GetSourceLocation();
		ProjectToNav(Goal);

		MoveToward(Goal, ChaseSpeed, LightArrivalRadius);

		return;
	}

	// no light around
	SetState(EMonsterState::Wander);
	TickWander();
}
