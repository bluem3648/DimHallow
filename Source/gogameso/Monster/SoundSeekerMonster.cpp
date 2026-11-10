#include "Monster/SoundSeekerMonster.h"
#include "Monster/SoundSourceComponent.h"
#include "Engine/World.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "UObject/ConstructorHelpers.h"

ASoundSeekerMonster::ASoundSeekerMonster()
{
	// the spider is low and wide. BodyScale grows both the mesh and this capsule, so at 2.5 it stands about 113 cm tall.
	// The capsule stays narrower than the legs reach, or paths hug walls it can't fit past
	SetBaseCapsuleSize(20.0f, 22.6f);
	BodyScale = 2.5f;

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BodyMesh(TEXT("/Game/Monster/SoundSeeker/SoundSeeker/SkeletalMeshes/SoundSeeker.SoundSeeker"));

	if (BodyMesh.Succeeded())
	{
		// feet on the bottom of the capsule; the mesh faces -Y, so turn it to face forward
		GetMesh()->SetSkeletalMeshAsset(BodyMesh.Object);
		GetMesh()->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()), FRotator(0.0f, 90.0f, 0.0f));
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> WalkAnim(TEXT("/Game/Monster/SoundSeeker/SoundSeeker/SkeletalMeshes/SoundSeekerwalk.SoundSeekerwalk"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAnim(TEXT("/Game/Monster/SoundSeeker/SoundSeeker/SkeletalMeshes/SoundSeekeridle.SoundSeekeridle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> AttackAnim(TEXT("/Game/Monster/SoundSeeker/SoundSeeker/SkeletalMeshes/SoundSeekerattack_1.SoundSeekerattack_1"));

	// one walk for both wandering and chasing; chasing just plays it faster, so the legs scurry
	if (WalkAnim.Succeeded())
	{
		MoveAnimation = WalkAnim.Object;
		WalkAnimation = WalkAnim.Object;
	}

	if (IdleAnim.Succeeded())
	{
		IdleAnimation = IdleAnim.Object;
	}

	// a lunge with the whole body, the front arms furthest forward 0.44 s in
	if (AttackAnim.Succeeded())
	{
		AttackAnimation = AttackAnim.Object;
	}

	AttackAnimationHitTime = 0.44f;
	AttackAnimationRate = 1.0f;
	AttackUpperBodyBone = TEXT("body_018");
	AttackBodyLean = 0.0f;
	AttackExtraHunch = 0.0f;

	// the legs reach well past the capsule
	TouchAttackMargin = 50.0f;

	// no spine, head or jaw to work on: the body is one bone with eight legs
	SpineBones.Reset();
	HeadBone = NAME_None;
	JawBone = NAME_None;

	// the walk covers about 70 cm per second at a play rate of 1 at this size. The run is the same walk sped up,
	// but not all the way to the chase speed, or the legs blur
	WalkAnimationSpeed = 70.0f;
	MoveAnimationSpeed = 220.0f;

	// a scurrying walk, paused mid step, looks frozen; stand idle when blocked while hunting
	bIdleWhenStoppedHunting = true;
}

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
