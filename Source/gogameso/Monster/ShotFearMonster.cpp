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
#include "Components/MaterialBillboardComponent.h"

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

	// green smoke from the six eyes and the mouth while hunting
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Wisp(TEXT("/Game/Monster/ShotFear/M_ShotFearWisp.M_ShotFearWisp"));

	if (Wisp.Succeeded())
	{
		WispMaterial = Wisp.Object;
	}

	WispSources = {
		FVector(9.6f, 55.7f, 194.5f), FVector(-9.6f, 55.7f, 194.5f),
		FVector(7.9f, 62.6f, 193.5f), FVector(-7.9f, 62.6f, 193.5f),
		FVector(6.2f, 71.0f, 189.3f), FVector(-6.2f, 71.0f, 189.3f),
		FVector(0.0f, 82.0f, 178.0f), FVector(4.0f, 76.0f, 179.0f), FVector(-4.0f, 76.0f, 179.0f) };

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

	// lowers the head a little to charge while hunting
	HuntHeadDip = 18.0f;
	HuntNeckBones = { TEXT("STAG_-Neck"), TEXT("STAG_-Neck1"), TEXT("STAG_-Neck2") };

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

	// the mesh's lower LODs are laid out differently on the texture, so the eye mask lands on the legs and the antlers
	// and the face doesn't sit where the smoke expects it. A smaller view (PIE, a far deer) picks them, so always draw the full one
	GetMesh()->SetForcedLOD(1);

	if (AuraMesh)
	{
		AuraMesh->SetForcedLOD(1);
	}

	if (AuraMesh && GetNetMode() != NM_DedicatedServer)
	{
		AuraMesh->SetLeaderPoseComponent(GetMesh());
		AuraMaterial = AuraMesh->CreateDynamicMaterialInstance(0);
		AuraMaterial->SetScalarParameterValue(TEXT("HaloIntensity"), AuraHalo);
		AuraMaterial->SetScalarParameterValue(TEXT("AuraIntensity"), 0.0f);
		AuraMesh->SetVisibility(false);
	}

	// a pool of smoke puffs, left in the world so they trail behind as the deer runs
	if (WispMaterial && GetNetMode() != NM_DedicatedServer)
	{
		Wisps.SetNum(WispMaxCount);

		for (FWisp& Puff : Wisps)
		{
			Puff.Material = UMaterialInstanceDynamic::Create(WispMaterial, this);
			Puff.Sprite = NewObject<UMaterialBillboardComponent>(this);
			Puff.Sprite->SetUsingAbsoluteLocation(true);
			Puff.Sprite->SetUsingAbsoluteRotation(true);
			Puff.Sprite->SetUsingAbsoluteScale(true);
			Puff.Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Puff.Sprite->CastShadow = false;
			Puff.Sprite->SetupAttachment(GetRootComponent());
			Puff.Sprite->AddElement(Puff.Material, nullptr, false, WispStartSize, WispStartSize, nullptr);
			Puff.Sprite->SetVisibility(false);
			Puff.Sprite->RegisterComponent();
			WispObjects.Add(Puff.Sprite);
			WispObjects.Add(Puff.Material);
		}
	}

	if (AuraMesh && GetNetMode() == NM_DedicatedServer)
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

	UpdateWisps(DeltaTime);
}

void AShotFearMonster::UpdateWisps(float DeltaTime)
{
	if (Wisps.Num() == 0 || WispSources.Num() == 0)
	{
		return;
	}

	// the sources ride on the head: from the rest pose into the head's space, then out to where the head is now
	const USkeletalMeshComponent* Body = GetMesh();
	const int32 Head = Body->GetBoneIndex(HeadBone);

	if (Head == INDEX_NONE)
	{
		return;
	}

	FTransform HeadRest = FTransform::Identity;
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();

	for (int32 Bone = Head; Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone))
	{
		HeadRest = HeadRest * Skeleton.GetRefBonePose()[Bone];
	}

	// the head as drawn, after the hunting dip and the other adjustments made once the animation is done.
	// Reading the bone off the mesh can give the pose from before them, depending on when the animation finishes,
	// which put the smoke above the lowered face
	const FTransform HeadNow = LastAnimatedPose.IsValidIndex(Head)
		? LastAnimatedPose[Head] * Body->GetComponentTransform()
		: Body->GetSocketTransform(HeadBone);

	// the puffs are carried with the head, turning with it as well as moving, so they stay round the eyes and the mouth.
	// Only following its movement left them behind whenever the head nodded or turned while running, and they showed up over the crown
	const FTransform HeadLast = bHasWispHeadLocation ? LastWispHead : HeadNow;
	LastWispHead = HeadNow;
	bHasWispHeadLocation = true;

	// new puffs, as many as the hunt asks for this frame
	WispSpawnDebt += WispRate * EyeAlpha * DeltaTime;

	for (FWisp& Puff : Wisps)
	{
		if (WispSpawnDebt < 1.0f)
		{
			break;
		}

		if (Puff.bAlive)
		{
			continue;
		}

		const FVector& Source = WispSources[FMath::RandRange(0, WispSources.Num() - 1)];
		const FVector Start = HeadNow.TransformPosition(HeadRest.InverseTransformPosition(Source));
		const FVector2D Drift = FVector2D(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-1.0f, 1.0f)) * WispDriftSpeed;

		Puff.bAlive = true;
		Puff.Age = 0.0f;
		Puff.StartFrame = FMath::FRandRange(0.0f, 64.0f);
		Puff.Material->SetScalarParameterValue(TEXT("Rotation"), FMath::FRandRange(0.0f, UE_TWO_PI));
		Puff.Velocity = FVector(Drift.X, Drift.Y, WispRiseSpeed * FMath::FRandRange(0.7f, 1.3f));
		Puff.Sprite->SetWorldLocation(Start);
		Puff.Sprite->SetVisibility(true);
		WispSpawnDebt -= 1.0f;
	}

	// no free puff left: drop what's owed rather than bursting later
	WispSpawnDebt = FMath::Min(WispSpawnDebt, 1.0f);

	// rise, slow down, swell and fade
	for (FWisp& Puff : Wisps)
	{
		if (!Puff.bAlive)
		{
			continue;
		}

		Puff.Age += DeltaTime;
		const float Life = Puff.Age / WispLifetime;

		if (Life >= 1.0f)
		{
			Puff.bAlive = false;
			Puff.Sprite->SetVisibility(false);
			continue;
		}

		const FVector Position = Puff.Sprite->GetComponentLocation();
		const FVector Carried = HeadNow.TransformPosition(HeadLast.InverseTransformPosition(Position));
		Puff.Sprite->SetWorldLocation(FMath::Lerp(Position, Carried, WispFollow) + Puff.Velocity * DeltaTime);
		Puff.Velocity *= FMath::Exp(-0.8f * DeltaTime);

		// visible almost at once, so the smoke is seen leaving the eyes and the mouth rather than only once it has risen
		const float Fade = FMath::SmoothStep(0.0f, 0.05f, Life) * (1.0f - FMath::SmoothStep(0.4f, 1.0f, Life));
		Puff.Material->SetScalarParameterValue(TEXT("Fade"), Fade);
		Puff.Material->SetScalarParameterValue(TEXT("Frame"), FMath::Fmod(Puff.StartFrame + Puff.Age * WispFrameRate, 64.0f));

		const float Size = FMath::Lerp(WispStartSize, WispEndSize, FMath::Sqrt(Life));

		if (Puff.Sprite->Elements.Num() > 0)
		{
			Puff.Sprite->Elements[0].BaseSizeX = Size;
			Puff.Sprite->Elements[0].BaseSizeY = Size;
			Puff.Sprite->MarkRenderStateDirty();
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
