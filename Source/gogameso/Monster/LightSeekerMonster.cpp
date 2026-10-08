#include "Monster/LightSeekerMonster.h"
#include "Monster/LightSourceComponent.h"
#include "Engine/World.h"

void ALightSeekerMonster::UpdateState()
{
	// attacks always play out in full
	if (IsAttacking())
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();

	// is light shining on us? rush to where it comes from, no matter what we were doing
	if (const ULightSourceComponent* Light = FindLightShiningOnMe())
	{
		bRushing = true;
		bLingerAfterAttack = false;

		RushLight = Light;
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

			// don't keep attacking this light for as long as it shines on us
			IgnoreLight(RushLight.Get());

			// strike at where we remember the light being, even if it has moved or gone out since
			StartAttack(RushGoal);
		}

		return;
	}

	// just attacked a light we walked to? hang around it
	if (bLingerAfterAttack)
	{
		bLingerAfterAttack = false;

		SetState(EMonsterState::Linger);

		LingerCenter = GetActorLocation();
		LingerEndTime = Now + LingerDuration;
	}

	if (GetState() == EMonsterState::Linger)
	{
		if (Now < LingerEndTime)
		{
			TickWanderAround(LingerCenter, LingerRadius);
			return;
		}

		// done lingering, go back to wandering
		SetState(EMonsterState::Wander);
	}

	// can we see a light? walk towards it and attack once there, even though it isn't shining on us
	if (const ULightSourceComponent* Light = FindVisibleLightSource())
	{
		SetState(EMonsterState::Chase);

		FVector Goal = Light->GetSourceLocation();
		ProjectToNav(Goal);

		const bool bArrived = FVector::Dist2D(GetActorLocation(), Goal) <= LightArrivalRadius;

		if (bArrived || !MoveToward(Goal, ChaseSpeed, LightArrivalRadius * 0.5f))
		{
			// don't get drawn straight back to this light
			IgnoreLight(Light);

			// only hang around lights we're about to lose interest in
			bLingerAfterAttack = Light->bIgnoreAfterAttack;

			StartAttack(Goal);
		}

		return;
	}

	// no light around
	SetState(EMonsterState::Wander);
	TickWander();
}

bool ALightSeekerMonster::IsLightSourceRelevant(const ULightSourceComponent* LightSource) const
{
	const float* IgnoreUntil = IgnoredLights.Find(LightSource);

	return !IgnoreUntil || GetWorld()->GetTimeSeconds() >= *IgnoreUntil;
}

void ALightSeekerMonster::IgnoreLight(const ULightSourceComponent* LightSource)
{
	// some lights, like a player's flashlight, are never ignored
	if (LightSource && LightSource->bIgnoreAfterAttack)
	{
		IgnoredLights.Add(LightSource, GetWorld()->GetTimeSeconds() + LightIgnoreAfterAttack);
	}
}
