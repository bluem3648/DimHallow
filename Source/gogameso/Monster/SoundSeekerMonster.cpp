#include "Monster/SoundSeekerMonster.h"
#include "Monster/SoundSourceComponent.h"
#include "Engine/World.h"

void ASoundSeekerMonster::BeginPlay()
{
	Super::BeginPlay();

	// AI only runs on the server
	if (HasAuthority())
	{
		if (USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
		{
			SoundReportedHandle = Subsystem->OnSoundReported.AddUObject(this, &ASoundSeekerMonster::HearSound);
		}
	}
}

void ASoundSeekerMonster::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
	{
		Subsystem->OnSoundReported.Remove(SoundReportedHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void ASoundSeekerMonster::UpdateState()
{
	const float Now = GetWorld()->GetTimeSeconds();

	// is a calming sound playing around us? drop everything, even in the middle of an attack
	if (IsCalmed())
	{
		if (IsAttacking())
		{
			CancelAttack();
		}

		bHasGoal = false;
		bLingerAfterAttack = false;

		ClearDebugTarget();

		SetState(EMonsterState::Calm);
		TickWander();
		return;
	}

	// attacks always play out in full
	if (IsAttacking())
	{
		return;
	}

	// sounds that keep playing are heard for as long as we're in range
	if (const USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
	{
		for (const TWeakObjectPtr<USoundSourceComponent>& WeakSource : Subsystem->GetSoundSources())
		{
			const USoundSourceComponent* Source = WeakSource.Get();

			if (Source && Source->IsPlaying() && !Source->bCalmsMonsters)
			{
				FMonsterSound Sound;
				Sound.Location = Source->GetSourceLocation();
				Sound.Radius = Source->Radius;
				Sound.Instigator = Source->GetOwner();

				HearSound(Sound);
			}
		}
	}

	// go to where we last heard the noise, then attack there
	if (bHasGoal)
	{
		SetState(EMonsterState::Chase);
		SetDebugTarget(GoalLocation);

		const bool bArrived = FVector::Dist2D(GetActorLocation(), GoalLocation) <= SoundArrivalRadius;

		if (bArrived || !MoveToward(GoalLocation, ChaseSpeed, SoundArrivalRadius * 0.5f))
		{
			bHasGoal = false;
			bLingerAfterAttack = true;

			// strike at where we heard the noise, even if whoever made it has moved on
			StartAttack(GoalLocation);
		}

		return;
	}

	ClearDebugTarget();

	// just attacked? hang around and listen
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

	// nothing to hear
	SetState(EMonsterState::Wander);
	TickWander();
}

void ASoundSeekerMonster::HearSound(const FMonsterSound& Sound)
{
	// monsters are deaf to the noises they and other monsters make. Those are for players to hear
	if (Cast<AMonsterBase>(Sound.Instigator.Get()))
	{
		return;
	}

	// close enough to hear?
	if (FVector::DistSquared(GetActorLocation(), Sound.Location) > FMath::Square(Sound.Radius * HearingScale))
	{
		return;
	}

	// already after someone else? their noises are the only ones that matter until we've attacked
	if (bHasGoal && Sound.Instigator != GoalInstigator)
	{
		return;
	}

	// deaf to everything else while a calming sound plays
	if (IsCalmed())
	{
		return;
	}

	bHasGoal = true;
	GoalInstigator = Sound.Instigator;

	GoalLocation = Sound.Location;
	ProjectToNav(GoalLocation);
}

bool ASoundSeekerMonster::IsCalmed() const
{
	const USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>();

	return Subsystem && Subsystem->IsPointCalmed(GetActorLocation());
}
