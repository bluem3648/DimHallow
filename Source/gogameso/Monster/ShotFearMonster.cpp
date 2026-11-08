#include "Monster/ShotFearMonster.h"
#include "Monster/HealthComponent.h"
#include "gogamesoCharacter.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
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

	// 처형: 같은 뿔 공격으로 들이받아 뿔이 가장 낮을 때 멈추고, 그 뒤 들어 올리기·흔들기·내던지기는 목과 머리를 돌려서 합니다
	if (AttackAnim.Succeeded()) ExecuteAnimation = AttackAnim.Object;
	ExecuteAnimationRate = 1.0f;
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

	// new puffs, as many as the hunt asks for this frame. 처형당하는 플레이어 본인 화면에서는 눈앞을 가리지 않게 새로 만들지 않습니다
	const APawn* Caught = ExecuteVictim;
	const bool bVictimView = Caught && Caught->IsLocallyControlled();
	WispSpawnDebt += bVictimView ? 0.0f : WispRate * EyeAlpha * DeltaTime;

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

FVector AShotFearMonster::GetAntlerHoldLocation() const
{
	// 기본 자세에서 정한 뿔 지점을 머리뼈 기준으로 바꿔 두고, 지금 머리 위치에 붙여 따라가게 합니다
	const USkeletalMeshComponent* Body = GetMesh();
	const int32 Head = Body && Body->GetSkeletalMeshAsset() ? Body->GetBoneIndex(HeadBone) : INDEX_NONE;
	if (Head == INDEX_NONE)
	{
		return GetActorLocation() + GetActorForwardVector() * VictimBodyClearance;
	}
	const FTransform RefHead = GetRefComponentTransform(Body->GetSkeletalMeshAsset()->GetRefSkeleton(), Head);
	const FVector InHead = RefHead.InverseTransformPosition(AntlerHoldPoint);
	return Body->GetSocketTransform(HeadBone, RTS_World).TransformPosition(InHead);
}

FVector AShotFearMonster::GetHangLocation(const AgogamesoCharacter* Victim) const
{
	FVector Location = GetAntlerHoldLocation() - FVector(0.0f, 0.0f, VictimHangDrop);
	const FVector Eyes = Victim ? Victim->GetPawnViewLocation() - Victim->GetActorLocation() : FVector(0.0f, 0.0f, 64.0f);

	// 사슴 몸 가운데에서 옆으로 너무 가까우면 앞으로 밀어 냅니다. 몸속에 파묻히지 않게 합니다
	const FVector Center = GetActorLocation();
	FVector Out = (Location - Center).GetSafeNormal2D();
	if (Out.IsNearlyZero()) Out = GetActorForwardVector().GetSafeNormal2D();
	const float Flat = FVector::Dist2D(Location, Center);
	if (Flat < VictimBodyClearance)
	{
		Location += Out * (VictimBodyClearance - Flat);
	}

	// 플레이어 눈(카메라)이 사슴 머리와 너무 가까우면 머리에서 멀어지는 쪽으로 밀어 냅니다. 화면에 머리 속이 보이지 않게 합니다
	const FVector HeadAt = GetMesh() ? GetMesh()->GetSocketLocation(HeadBone) : Center;
	const FVector EyeAt = Location + Eyes;
	const float EyeDistance = FVector::Dist(EyeAt, HeadAt);
	if (EyeDistance < VictimEyeClearance)
	{
		FVector Away = (EyeAt - HeadAt).GetSafeNormal();
		if (Away.IsNearlyZero()) Away = FVector::UpVector;
		Location += Away * (VictimEyeClearance - EyeDistance);
	}
	return Location;
}

void AShotFearMonster::UpdateExecutionHold()
{
	AgogamesoCharacter* Victim = Cast<AgogamesoCharacter>(ExecuteVictim);
	if (!Victim)
	{
		return;
	}

	// 모든 컴퓨터가 같은 시간표로 직접 놓습니다. 서버가 보낸 위치를 기다리면 흔드는 동안 뿔에서 어긋나 보입니다
	const float Time = GetExecuteTime();
	if (PlannedExecuteStart != ExecuteStartTime)
	{
		PlannedExecuteStart = ExecuteStartTime;
		// 잡는 순간 서버가 옮긴 위치는 다른 컴퓨터에 안 갈 수 있어서, 사슴의 위치·방향으로 모든 컴퓨터가 같게 정합니다
		const FVector Facing = GetActorForwardVector().GetSafeNormal2D();
		GrabLocation = GetActorLocation() + Facing * ExecuteHoldDistance;
		GrabLocation.Z = Victim->GetActorLocation().Z;
		GrabYaw = (-Facing).Rotation().Yaw;
		bTossPlanned = false;
	}

	FVector Location;
	if (Time < GetReleaseTime())
	{
		// 찌르는 동안에는 서 있던 자리 그대로 있고, 뿔이 박힌 뒤부터 뿔 위에 얹힌 채 따라갑니다.
		// 사슴이 고개를 숙여도 사람은 서 있던 높이보다 내려가지 않고, 뿔이 올라가야 같이 들립니다
		const FVector Hang = GetHangLocation(Victim);
		Location = FMath::Lerp(GrabLocation, Hang, FMath::SmoothStep(GoreTime, GoreTime + CarryBlendTime, Time));
		Location.Z = FMath::Max(Location.Z, GrabLocation.Z);
	}
	else
	{
		if (!bTossPlanned)
		{
			// 머리를 휘두르는 쪽(사슴의 오른쪽)으로 던집니다. 떨어질 자리는 바닥을 찾아 정합니다
			bTossPlanned = true;
			TossFrom = Victim->GetActorLocation();
			const FVector Side = GetActorRightVector().GetSafeNormal2D();
			FVector Land = GetActorLocation() + Side * TossDistance + GetActorForwardVector().GetSafeNormal2D() * 60.0f;
			FHitResult Floor;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(DeerTossFloor), false, this);
			Params.AddIgnoredActor(Victim);
			const float HalfHeight = Victim->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			if (GetWorld()->LineTraceSingleByChannel(Floor, Land + FVector(0.0f, 0.0f, 300.0f), Land - FVector(0.0f, 0.0f, 1000.0f), ECC_Visibility, Params))
			{
				Land.Z = Floor.ImpactPoint.Z + HalfHeight + 2.0f;
			}
			else
			{
				Land.Z = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + HalfHeight;
			}
			TossTo = Land;
		}

		// 포물선을 그리며 날아가 떨어집니다
		const float Flight = FMath::Clamp((Time - GetReleaseTime()) / FMath::Max(TossFlightTime, KINDA_SMALL_NUMBER), 0.0f, 1.0f);
		Location = FMath::Lerp(TossFrom, TossTo, Flight) + FVector(0.0f, 0.0f, TossArcHeight * 4.0f * Flight * (1.0f - Flight));
	}

	// 몸은 뿔에 박힌 채 머리가 도는 만큼 같이 돕니다(위에서 볼 때 사슴 오른쪽으로 돌면 액터 기준으로도 오른쪽)
	float Pitch = 0.0f, Yaw = 0.0f;
	GetNeckTurn(FMath::Min(Time, GetReleaseTime()), Pitch, Yaw);
	Victim->SetActorLocationAndRotation(Location, FRotator(0.0f, GrabYaw + Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
}

void AShotFearMonster::ApplyExecutionPose(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!Body || !Body->GetSkeletalMeshAsset())
	{
		return;
	}

	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	const float Time = GetExecuteTime();

	float Pitch = 0.0f, Yaw = 0.0f;
	GetNeckTurn(Time, Pitch, Yaw);

	TArray<int32> Chain;
	for (const FName& Name : HuntNeckBones)
	{
		const int32 Bone = Body->GetBoneIndex(Name);
		if (Pose.IsValidIndex(Bone)) Chain.Add(Bone);
	}
	const int32 Head = Body->GetBoneIndex(HeadBone);
	if (Pose.IsValidIndex(Head)) Chain.Add(Head);
	if (Chain.Num() == 0 || Time < 0.0f)
	{
		return;
	}

	const float Lift = FMath::SmoothStep(GoreTime, GetShakeStartTime(), Time) * (1.0f - FMath::SmoothStep(GetReleaseTime(), GetLandTime(), Time));

	// 몸 앞쪽을 살짝 일으켜 세워(앞다리가 들림) 목을 억지로 세우지 않고도 플레이어를 들어 올립니다
	const int32 Rear = Body->GetBoneIndex(RearBone);
	if (Pose.IsValidIndex(Rear) && Lift > 0.0f)
	{
		TurnPoseBone(Skeleton, Pose, Rear, FQuat(FVector::XAxisVector, FMath::DegreesToRadians(RearAngle * Lift)));
	}

	// 목뼈에 나눠 젖혀 목이 앞으로 뻗은 채 들립니다. 머리뼈는 반대로 코끝을 숙여 뿔이 위가 아니라 앞(플레이어 가슴)을
	// 향하게 둡니다. 좌우 회전은 머리까지 함께 나눕니다. 위치는 옮기지 않아 늘어나지 않습니다
	const int32 NeckCount = Pose.IsValidIndex(Head) && Chain.Last() == Head ? Chain.Num() - 1 : Chain.Num();
	auto Weight = [this, NeckCount](int32 Index) { return 1.0f + LiftNeckBaseBias * (NeckCount - 1 - Index); };
	float WeightSum = 0.0f;
	for (int32 Index = 0; Index < NeckCount; ++Index) WeightSum += Weight(Index);

	const TArray<FTransform> Before = Pose;
	// 찌를 때는 머리만 크게 숙여 뿔이 앞을 향하게 하고, 들어 올리면서 들기용 숙임(LiftHeadTilt)으로 자연스럽게 넘어갑니다
	const float GoreIn = FMath::SmoothStep(0.0f, GoreTime * 0.8f, Time);
	const float HeadTilt = FMath::Lerp(GoreHeadTilt * GoreIn, LiftHeadTilt, Lift);
	auto ApplyNeck = [&](float LiftScale)
	{
		Pose = Before;
		// 젖히는 양(양수)만 줄이고 찌를 때 숙이는 양(음수)은 그대로 둡니다
		const float NeckPitch = Pitch > 0.0f ? Pitch * LiftScale : Pitch;
		// 1) 위아래: 목은 젖히고 머리는 숙입니다
		for (int32 Index = 0; Index < Chain.Num(); ++Index)
		{
			const bool bHead = Index >= NeckCount;
			const float PitchShare = bHead ? -HeadTilt : NeckPitch * Weight(Index) / FMath::Max(WeightSum, 1.0f);
			TurnPoseBone(Skeleton, Pose, Chain[Index], FQuat(FVector::XAxisVector, FMath::DegreesToRadians(PitchShare)));
		}
		// 2) 좌우: 지금 목이 뻗은 방향에 수직인 축으로 돌려 목 전체가 옆으로 기울며 휘둘리게 합니다.
		// 세운 목을 위쪽 축으로 돌리면 제자리에서 비틀리기만 해서 휘두르는 것처럼 보이지 않습니다.
		// 어깨 쪽 목뼈에 많이, 머리 쪽으로 갈수록 적게 나누고 머리도 조금 함께 돕니다
		if (!FMath::IsNearlyZero(Yaw) && Pose.IsValidIndex(Head))
		{
			const FVector NeckDirection = (Pose[Head].GetLocation() - Pose[Chain[0]].GetLocation()).GetSafeNormal();
			FVector Axis = FVector::CrossProduct(NeckDirection, FVector::XAxisVector).GetSafeNormal();
			if (Axis.IsNearlyZero()) Axis = FVector::ZAxisVector;
			float SideSum = 0.5f;
			for (int32 Index = 0; Index < NeckCount; ++Index) SideSum += NeckCount - Index;
			for (int32 Index = 0; Index < Chain.Num(); ++Index)
			{
				const float Share = (Index >= NeckCount ? 0.5f : NeckCount - Index) / SideSum;
				// 이 축으로 양수 회전하면 머리가 +X(사슴 왼쪽)로 가므로, 오른쪽이 양수인 Yaw는 반대로 줍니다
				TurnPoseBone(Skeleton, Pose, Chain[Index], FQuat(Axis, -FMath::DegreesToRadians(Yaw * Share)));
			}
		}
	};
	// 머리가 가슴보다 MinHeadForward 이상 앞에 있어야 목이 보입니다. 모자라면 목을 덜 젖힙니다(몸으로 파고들지 않게)
	const int32 Chest = Skeleton.GetParentIndex(Chain[0]);
	auto HeadForward = [&]() { return Pose.IsValidIndex(Chest) && Pose.IsValidIndex(Head) ? Pose[Head].GetLocation().Y - Pose[Chest].GetLocation().Y : MinHeadForward; };
	ApplyNeck(1.0f);
	if (HeadForward() < MinHeadForward && Pitch > 0.0f)
	{
		// 목을 덜 젖히다가 그래도 모자라면 조금 앞으로 숙여서라도 머리를 가슴 앞에 둡니다
		float Low = -0.5f, High = 1.0f;
		for (int32 Step = 0; Step < 6; ++Step)
		{
			const float Mid = (Low + High) * 0.5f;
			ApplyNeck(Mid);
			(HeadForward() >= MinHeadForward ? Low : High) = Mid;
		}
		ApplyNeck(Low);
	}
}

FVector AShotFearMonster::GetExecuteLookTarget() const
{
	// 사슴 얼굴 대신 뿔이 내 몸에 박힌 곳(가슴)을 내려다봅니다. 몸이 뿔을 따라 움직이니 시선도 함께 휘둘립니다
	if (const APawn* Victim = ExecuteVictim)
	{
		return GetAntlerHoldLocation() + Victim->GetActorForwardVector() * 20.0f - FVector(0.0f, 0.0f, 10.0f);
	}
	return GetMesh() ? GetMesh()->GetSocketLocation(HeadBone) : GetActorLocation();
}

bool AShotFearMonster::ShouldBlackOutVictim(const FVector& Eyes) const
{
	// 바닥에 떨어지는 순간에만 까맣게 합니다. 놓여나면 기절한 시점으로 돌아옵니다
	return GetExecuteTime() >= GetLandTime() - 0.05f;
}

float AShotFearMonster::GetVictimHangAlpha() const
{
	const float Time = GetExecuteTime();
	if (Time < 0.0f)
	{
		return 0.0f;
	}
	// 찔린 순간부터 축 늘어진 자세로 바뀝니다
	return FMath::SmoothStep(GoreTime, GoreTime + CarryBlendTime, Time) * (1.0f - FMath::SmoothStep(GetLandTime() - 0.05f, GetLandTime() + 0.1f, Time));
}

void AShotFearMonster::OnExecutionGrab(AgogamesoCharacter* Victim)
{
	// 처형 동안에는 각 컴퓨터가 같은 시간표로 플레이어를 직접 놓습니다. 서버 위치를 받거나 바로잡으면 뿔에서 떨려 보입니다
	Victim->SetReplicateMovement(false);
	Victim->GetCharacterMovement()->bIgnoreClientMovementErrorChecksAndCorrection = true;
}

void AShotFearMonster::OnExecutionRelease(AgogamesoCharacter* Victim)
{
	Victim->SetReplicateMovement(true);
	Victim->GetCharacterMovement()->bIgnoreClientMovementErrorChecksAndCorrection = false;
	Victim->ForceNetUpdate();
}

float AShotFearMonster::GetExecuteFreezeTime() const
{
	return GoreHoldTime;
}

float AShotFearMonster::GetShakeSwing(float Time) const
{
	const float ShakeIn = FMath::SmoothStep(GetShakeStartTime(), GetShakeStartTime() + 0.15f, Time);
	const float ShakeOut = 1.0f - FMath::SmoothStep(GetShakeStartTime() + ShakeTime - 0.1f, GetShakeStartTime() + ShakeTime, Time);
	// 사인파의 크기를 1보다 작은 지수로 키워, 가운데는 빨리 지나가고 양쪽 끝에서 잠깐 버티는 확확 휘두르는 흔들기로 만듭니다
	const float Wave = FMath::Sin((Time - GetShakeStartTime()) * ShakeRate * 2.0f * PI);
	const float Snap = FMath::Sign(Wave) * FMath::Pow(FMath::Abs(Wave), 1.0f - ShakeSharpness);
	return Snap * ShakeIn * ShakeOut;
}

void AShotFearMonster::GetNeckTurn(float Time, float& OutPitch, float& OutYaw) const
{
	// 찌르기(더 숙임) → 들기(위로 젖힘) → 흔들기(좌우) → 던지기(오른쪽으로 휘두름) → 제자리.
	// 몸은 +Y를 보고 +X가 왼쪽이라 X축으로 돌리면 고개가 위아래로, Z축으로 돌리면 좌우로 움직입니다
	const float Lift = FMath::SmoothStep(GoreTime, GetShakeStartTime(), Time) * (1.0f - FMath::SmoothStep(GetReleaseTime(), GetLandTime(), Time));
	const float Dip = FMath::SmoothStep(0.0f, GoreTime * 0.8f, Time) * (1.0f - FMath::SmoothStep(GoreTime, GoreTime + LiftTime * 0.6f, Time));
	const float TossStart = GetShakeStartTime() + ShakeTime;
	const float Toss = FMath::SmoothStep(TossStart, TossStart + TossTime, Time) * (1.0f - FMath::SmoothStep(GetLandTime(), GetLandTime() + LandHoldTime, Time));
	OutPitch = LiftAngle * Lift - GoreDipAngle * Dip;
	// Z축 양수 회전은 +Y(앞)를 -X(사슴의 오른쪽)로 돌립니다. 플레이어를 던지는 오른쪽으로 머리를 휘두릅니다
	OutYaw = ShakeAngle * GetShakeSwing(Time) + TossAngle * Toss;
}

float AShotFearMonster::GetExecuteViewRoll() const
{
	const float Time = GetExecuteTime();
	return Time < 0.0f || Time >= GetReleaseTime() ? 0.0f : ShakeViewRoll * GetShakeSwing(Time);
}

float AShotFearMonster::GetVictimHurtFlash() const
{
	const float Time = GetExecuteTime();
	if (Time < 0.0f || Time >= GetLandTime())
	{
		return 0.0f;
	}
	// 뿔이 들어가는 순간 크게, 흔들 때마다 약하게 번쩍입니다
	const float Gore = FMath::SmoothStep(GoreTime * 0.6f, GoreTime, Time) * (1.0f - FMath::SmoothStep(GoreTime, GoreTime + 0.5f, Time));
	const float Shake = FMath::Abs(GetShakeSwing(Time)) * 0.3f;
	return GoreFlash * FMath::Max(Gore, Shake);
}
