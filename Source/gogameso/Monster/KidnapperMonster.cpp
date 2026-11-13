#include "Monster/KidnapperMonster.h"
#include "Monster/HealthComponent.h"
#include "gogamesoCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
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

	if (WalkAnim.Succeeded()) WalkAnimation = WalkAnim.Object;
	if (ChaseAnim.Succeeded()) MoveAnimation = ChaseAnim.Object;
	if (GrabAnim.Succeeded()) AttackAnimation = GrabAnim.Object;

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
}

void AKidnapperMonster::UpdateState()
{
	const float Now = GetWorld()->GetTimeSeconds();

	UpdateSeenPlayers();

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
