#include "Monster/ShotFearMonster.h"
#include "Monster/HealthComponent.h"
#include "gogamesoCharacter.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

AShotFearMonster::AShotFearMonster()
{
	// a long, four legged body, but the capsule stays as narrow as the nav mesh expects, or paths hug walls it can't fit past.
	// The touch margin below reaches out to the head and the rump instead
	SetBaseCapsuleSize(35.0f, 100.0f);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BodyMesh(TEXT("/Game/Monster/ShotFear/SK_ShotFear.SK_ShotFear"));

	if (BodyMesh.Succeeded())
	{
		// feet on the bottom of the capsule; the mesh faces +Y, so turn it to face forward
		GetMesh()->SetSkeletalMeshAsset(BodyMesh.Object);
		GetMesh()->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()), FRotator(0.0f, -90.0f, 0.0f));
	}

	// the skin with the eye mask; set here, since the mesh keeps its imported material
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Skin(TEXT("/Game/Monster/ShotFear/M_ShotFear.M_ShotFear"));

	if (Skin.Succeeded())
	{
		GetMesh()->SetMaterial(0, Skin.Object);
	}

	// a copy of the body a hair larger, drawn as faint green haze. It takes the body's pose every frame
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Aura(TEXT("/Game/Monster/ShotFear/M_ShotFearAura.M_ShotFearAura"));
	AuraMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("AuraMesh"));
	AuraMesh->SetupAttachment(GetMesh());
	AuraMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AuraMesh->SetCastShadow(false);
	AuraMesh->SetGenerateOverlapEvents(false);

	if (BodyMesh.Succeeded())
	{
		AuraMesh->SetSkeletalMeshAsset(BodyMesh.Object);
	}

	if (Aura.Succeeded())
	{
		AuraMesh->SetMaterial(0, Aura.Object);
	}

	// the animal pack's stag moves, baked to this body's proportions
	static ConstructorHelpers::FObjectFinder<UAnimSequence> RunAnim(TEXT("/Game/Monster/ShotFear/Anim/A_ShotFear_Run.A_ShotFear_Run"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> WalkAnim(TEXT("/Game/Monster/ShotFear/Anim/A_ShotFear_Walk.A_ShotFear_Walk"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAnim(TEXT("/Game/Monster/ShotFear/Anim/A_ShotFear_IdleLookAround.A_ShotFear_IdleLookAround"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> AttackAnim(TEXT("/Game/Monster/ShotFear/Anim/A_ShotFear_AntlersAttack.A_ShotFear_AntlersAttack"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> HitAnim(TEXT("/Game/Monster/ShotFear/Anim/A_ShotFear_GetHit.A_ShotFear_GetHit"));

	if (RunAnim.Succeeded()) MoveAnimation = RunAnim.Object;
	if (WalkAnim.Succeeded()) WalkAnimation = WalkAnim.Object;
	if (IdleAnim.Succeeded()) IdleAnimation = IdleAnim.Object;
	if (AttackAnim.Succeeded()) AttackAnimation = AttackAnim.Object;
	if (HitAnim.Succeeded()) HitReactAnimation = HitAnim.Object;

	// the antlers come down lowest a third of a second in; the front half swings them while the hind legs keep running
	AttackAnimationHitTime = 0.33f;
	AttackAnimationRate = 1.0f;
	AttackUpperBodyBone = TEXT("STAG_-Spine1");
	TouchAttackMargin = 60.0f;

	// the six black eyes on its texture glow red while hunting, through M_ShotFear
	bGlowingEyes = true;
	EyeLocation = FVector(0.0f, 62.0f, 192.0f);
	EyeGlowColor = FLinearColor(0.1f, 1.0f, 0.25f);

	// out in front of the muzzle, so it lights what the deer faces rather than the top of its own head
	EyeLightOffset = FVector(0.0f, 40.0f, -8.0f);

	// none of the person's spine, arms or legs: only the head and the jaw get worked on
	HeadBone = TEXT("STAG_-Head");
	JawBone = TEXT("STAG_-Jaw");
	JawHingeAxis = FVector::ZAxisVector;
	SpineBones.Reset();
	HeadStabilize = 0.3f;

	// the stag's run and walk cover this much ground per second at a play rate of 1
	MoveAnimationSpeed = 650.0f;
	WalkAnimationSpeed = 170.0f;

	HitReactDuration = 0.5f;

	// the gallop leaves the ground; paused, it would hang in mid air
	bIdleWhenStoppedHunting = true;
}

void AShotFearMonster::BeginPlay()
{
	Super::BeginPlay();

	if (AuraMesh && GetNetMode() != NM_DedicatedServer)
	{
		AuraMesh->SetLeaderPoseComponent(GetMesh());
		AuraMaterial = AuraMesh->CreateDynamicMaterialInstance(0);
		AuraMaterial->SetScalarParameterValue(TEXT("HaloIntensity"), AuraHalo);
		AuraMaterial->SetScalarParameterValue(TEXT("AuraIntensity"), 0.0f);
		AuraMesh->SetVisibility(false);
	}
	else if (AuraMesh)
	{
		AuraMesh->SetVisibility(false);
	}
}

void AShotFearMonster::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// the haze shows only while hunting, fading in and out with the eyes. Hidden the rest of the time so it costs nothing
	if (AuraMaterial)
	{
		const bool bShow = EyeAlpha > KINDA_SMALL_NUMBER;
		AuraMesh->SetVisibility(bShow);

		if (bShow)
		{
			AuraMaterial->SetScalarParameterValue(TEXT("AuraIntensity"), EyeAlpha);
		}
	}
}

void AShotFearMonster::UpdateState()
{
	const float Now = GetWorld()->GetTimeSeconds();

	// keep running until we're far enough from where we were hit, or have run for long enough
	if (GetState() == EMonsterState::Flee)
	{
		// stand still through the flinch; the timer starts the run
		if (GetWorld()->GetTimerManager().IsTimerActive(FleeStartTimer))
		{
			return;
		}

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

	// flinch first, then run
	StartHitReact();

	if (HitReactAnimation && HitReactDuration > 0.0f)
	{
		GetWorld()->GetTimerManager().SetTimer(FleeStartTimer, this, &AShotFearMonster::FleeStep, HitReactDuration, false);
	}
	else
	{
		FleeStep();
	}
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
	// a flinch timer can outlast the flight, such as when the round ends
	if (GetState() != EMonsterState::Flee)
	{
		return;
	}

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
