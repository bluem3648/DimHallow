#include "Monster/LightSeekerMonster.h"
#include "Monster/LightSourceComponent.h"
#include "Monster/LightSourceSubsystem.h"
#include "Engine/World.h"

void ALightSeekerMonster::UpdateState()
{
	// attacks always play out in full
	if (IsAttacking())
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();

	TArray<const ULightSourceComponent*> Perceived;
	TSet<const ULightSourceComponent*> ShiningOnUs;
	UpdatePerceivedLights(Perceived, ShiningOnUs);

	// has our light gone out or been destroyed? we still head for where it was, unless another light takes over below
	const ULightSourceComponent* Target = TargetLight.Get();

	if (!TargetLight.IsExplicitlyNull() && (!Target || !Target->IsLightOn() || !IsLightSourceRelevant(Target)))
	{
		DropTargetLight();
		Target = nullptr;
	}

	// no light to go after? take the one we perceived first out of those around right now.
	// while our light stays on we never get here, so other lights can't pull us away from it
	if (!Target)
	{
		float EarliestTime = TNumericLimits<float>::Max();

		for (const ULightSourceComponent* Light : Perceived)
		{
			const float* FirstPerceived = FirstPerceivedTimes.Find(Light);

			if (FirstPerceived && *FirstPerceived < EarliestTime)
			{
				EarliestTime = *FirstPerceived;
				Target = Light;
			}
		}

		if (Target)
		{
			TargetLight = Target;
			bTargetLitUs = false;
			bLingerAfterAttack = false;
		}
	}

	// remember where our light is for as long as we can perceive it
	const bool bTargetPerceived = Target && Perceived.Contains(Target);

	if (bTargetPerceived)
	{
		bHasGoal = true;

		GoalLocation = Target->GetSourceLocation();
		ProjectToNav(GoalLocation);

		if (ShiningOnUs.Contains(Target))
		{
			bTargetLitUs = true;
		}
	}

	// go to where we remember the light being, then attack there
	if (bHasGoal)
	{
		SetState(EMonsterState::Chase);
		SetDebugTarget(GoalLocation);

		const float Speed = bTargetLitUs ? LitChaseSpeed : ChaseSpeed;
		const bool bArrived = FVector::Dist2D(GetActorLocation(), GoalLocation) <= LightArrivalRadius;

		if (bArrived || !MoveToward(GoalLocation, Speed, LightArrivalRadius * 0.5f))
		{
			bHasGoal = false;

			if (!Target)
			{
				// the light went out on the way here
				bLingerAfterAttack = true;
			}
			else if (Target->bIgnoreAfterAttack)
			{
				// done with this light for a while. Hang around unless it drove us here by shining on us
				bLingerAfterAttack = !bTargetLitUs;

				IgnoreLight(Target);
				DropTargetLight();
			}
			else if (!bTargetPerceived)
			{
				// still on, but it's not where we last perceived it. Give up on it
				bLingerAfterAttack = true;

				DropTargetLight();
			}

			// strike at where we remember the light being, even if it has moved or gone out since
			StartAttack(GoalLocation);
		}

		return;
	}

	ClearDebugTarget();

	// just attacked a light we've lost? hang around where it was
	if (bLingerAfterAttack)
	{
		bLingerAfterAttack = false;

		SetState(EMonsterState::Linger);

		LingerCenter = GetActorLocation();
		LingerEndTime = Now + LingerDuration;
	}

	if (GetState() == EMonsterState::Linger && Now < LingerEndTime)
	{
		TickWanderAround(LingerCenter, LingerRadius);
		return;
	}

	// no light around
	SetState(EMonsterState::Wander);
	TickWander();
}

void ALightSeekerMonster::UpdatePerceivedLights(TArray<const ULightSourceComponent*>& OutPerceived, TSet<const ULightSourceComponent*>& OutShiningOnUs)
{
	const float Now = GetWorld()->GetTimeSeconds();

	// forget lights that have gone out, been destroyed or that we're ignoring. They start over if they come back
	for (auto It = FirstPerceivedTimes.CreateIterator(); It; ++It)
	{
		const ULightSourceComponent* Light = It.Key().Get();

		if (!Light || !Light->IsLightOn() || !IsLightSourceRelevant(Light))
		{
			It.RemoveCurrent();
		}
	}

	const ULightSourceSubsystem* LightSources = GetWorld()->GetSubsystem<ULightSourceSubsystem>();

	if (!LightSources)
	{
		return;
	}

	for (const TWeakObjectPtr<ULightSourceComponent>& WeakSource : LightSources->GetLightSources())
	{
		const ULightSourceComponent* Light = WeakSource.Get();

		if (!Light || !Light->IsLightOn() || !IsLightSourceRelevant(Light))
		{
			continue;
		}

		// a light is perceived when it shines on our body or when we can see its origin
		const bool bShiningOnUs = Light->IsActorLit(this);

		if (!bShiningOnUs && !CanSeePoint(Light->GetSourceLocation(), Light->GetOwner()))
		{
			continue;
		}

		OutPerceived.Add(Light);

		if (bShiningOnUs)
		{
			OutShiningOnUs.Add(Light);
		}

		if (!FirstPerceivedTimes.Contains(Light))
		{
			FirstPerceivedTimes.Add(Light, Now);
		}
	}
}

void ALightSeekerMonster::DropTargetLight()
{
	FirstPerceivedTimes.Remove(TargetLight);

	TargetLight = nullptr;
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
