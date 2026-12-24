#include "Monster/LightFearMonster.h"
#include "Items/MonsterDropItem.h"
#include "Monster/HealthComponent.h"
#include "DimhallowCharacter.h"
#include "Monster/LightSourceComponent.h"
#include "Monster/LightSourceSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

ALightFearMonster::ALightFearMonster()
{
	// 쉘터의 큰 리프트에서 시체가 팔리는 값. 잡기 어려운 괴물일수록 비쌉니다
	CorpseValue = 300;
	// 자꾸 도망가서 여러 번 맞히기 어려운 괴물이라 체력을 낮춰 둡니다
	MaxHealth = 200.0f;
	// 죽은 자리 옆에 떨어지는 전리품. 판매 리프트에서 팔 수 있습니다
	DropItemClass = ALightFearEyeItem::StaticClass();
	// the light seeker's body and moves; only the skin is black
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BodyMesh(TEXT("/Game/Monster/LightSeeker/SK_LightSeeker.SK_LightSeeker"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Skin(TEXT("/Game/Monster/LightFear/MI_LightFear.MI_LightFear"));

	if (BodyMesh.Succeeded())
	{
		// feet on the bottom of the capsule; the mesh faces +Y, so turn it to face forward
		GetMesh()->SetSkeletalMeshAsset(BodyMesh.Object);
		GetMesh()->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()), FRotator(0.0f, -90.0f, 0.0f));

		if (Skin.Succeeded())
		{
			GetMesh()->SetMaterial(0, Skin.Object);
		}
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> RunAnim(TEXT("/Game/Monster/LightSeeker/A_LightSeeker_Run2.A_LightSeeker_Run2"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> WalkAnim(TEXT("/Game/Monster/LightSeeker/A_LightSeeker_Walking.A_LightSeeker_Walking"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAnim(TEXT("/Game/Monster/LightSeeker/A_LightSeeker_Idle.A_LightSeeker_Idle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> AttackAnim(TEXT("/Game/Monster/LightSeeker/A_LightSeeker_Attack.A_LightSeeker_Attack"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> ExecuteAnim(TEXT("/Game/Monster/LightSeeker/A_LightSeeker_Execute.A_LightSeeker_Execute"));
	// the light seeker's roar, swing and bite, with its own cry when it flees and its own execution
	static ConstructorHelpers::FObjectFinder<USoundBase> Roar(TEXT("/Game/Audio/Monster/LightSeeker/LS_Roar.LS_Roar"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Swing(TEXT("/Game/Audio/Monster/LightSeeker/LS_Attack.LS_Attack"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Bite(TEXT("/Game/Audio/Monster/LightSeeker/LS_ExecuteBite.LS_ExecuteBite"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Execute(TEXT("/Game/Audio/Monster/LightFear/LF_Execute.LF_Execute"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Flee(TEXT("/Game/Audio/Monster/LightFear/LF_Flee.LF_Flee"));
	if (Swing.Succeeded()) AttackSound = Swing.Object;
	if (Bite.Succeeded()) ExecuteBiteSound = Bite.Object;
	if (Execute.Succeeded()) ExecuteSound = Execute.Object;
	// this execution sound is the jump scare shriek, so it is turned down like the others' shrieks
	ExecuteSoundVolume = 0.85f;
	if (Flee.Succeeded()) FleeSound = Flee.Object;

	if (RunAnim.Succeeded()) MoveAnimation = RunAnim.Object;
	if (WalkAnim.Succeeded()) WalkAnimation = WalkAnim.Object;
	if (IdleAnim.Succeeded()) IdleAnimation = IdleAnim.Object;
	// 맞으면 휘청이며 뒷걸음질칩니다(믹사모 좀비 피격 모션, 뿌리 이동은 지우고 몸을 직접 물러나게 합니다)
	static ConstructorHelpers::FObjectFinder<UAnimSequence> LightHitAnim(TEXT("/Game/Monster/LightSeeker/A_LightSeeker_Hit.A_LightSeeker_Hit"));
	if (LightHitAnim.Succeeded()) HitReactAnimation = LightHitAnim.Object;
	// 맞으면 짧게 신음하고, 죽을 때는 도망칠 때 울음을 길게 냅니다
	static ConstructorHelpers::FObjectFinder<USoundBase> HurtCry(TEXT("/Game/Audio/Monster/LightFear/LF_Hit.LF_Hit"));
	if (HurtCry.Succeeded()) HitSound = HurtCry.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DeathCry(TEXT("/Game/Audio/Monster/LightFear/LF_Death.LF_Death"));
	if (DeathCry.Succeeded()) DeathSound = DeathCry.Object;
	HitReactRate = 1.4f;
	HitReactDuration = 1.5f;
	HitStepBack = 60.0f;
	HitStepDelay = 0.2f;
	HitStepTime = 0.8f;
	if (AttackAnim.Succeeded()) AttackAnimation = AttackAnim.Object;
	if (ExecuteAnim.Succeeded()) ExecuteAnimation = ExecuteAnim.Object;
	// 한 대에 체력 전부: 맞으면 바로 처형입니다
	AttackDamage = 100.0f;
	if (Roar.Succeeded()) AlertSound = Roar.Object;

	// sees players from further off than the others: it has to be found before it is right on them
	SightRange = 4000.0f;

	// the red eye on the texture glows while hunting, like the light seeker's
	bGlowingEyes = true;
	EyeLocation = FVector(0.0f, 38.0f, 157.0f);

	// dimmer than the default, and only seen from about as far as a flashlight reaches
	EyeGlowIntensity = 15.0f;
	EyeLightIntensity = 1.0f;
	EyeShowDistance = 1500.0f;
	EyeShowFadeDistance = 300.0f;

	BodyScale = 1.37f;

	// the face light during the execution read too bright through the screen shader, so it is a little dimmer than the default
	ExecuteFaceLightIntensity = 15.0f;
	HeadBone = TEXT("Bone_023");
	WalkRelaxedHands = { TEXT("hand_r") };
	TongueBones = { TEXT("Bone_021"), TEXT("Bone_020"), TEXT("Bone_019") };
}

void ALightFearMonster::UpdateState()
{
	const float Now = GetWorld()->GetTimeSeconds();

	UpdateSeenPlayers();

	// an execution always plays out in full, light or not
	if (IsExecuting())
	{
		return;
	}

	// is light shining on us? drop everything and run, even in the middle of an attack or the roar
	TArray<ULightSourceComponent*> Lights;
	GetLightsShiningOnMe(Lights);

	if (Lights.Num() > 0)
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

			FleeFrom(Lights);
		}
		else if (!IsMoving())
		{
			// still lit at the end of the run, keep going
			FleeFrom(Lights);
		}

		ClearDebugTarget();
		return;
	}

	if (IsAttacking())
	{
		return;
	}

	// out of the light, keep running until well away from where it shone, not just out of its reach: each leg ends where the
	// walkable ground does, and the next picks up from there
	if (GetState() == EMonsterState::Flee)
	{
		const float Since = Now - FleeStartTime;
		const bool bFarEnough = FVector::Dist2D(GetActorLocation(), FleeOrigin) >= FleeDistance;
		if (Since < FleeDuration || (!bFarEnough && Since < FleeMaxDuration))
		{
			if (!IsMoving() && !bFarEnough)
			{
				FleeAwayFrom(FleeOrigin);
			}
			return;
		}
	}

	// the roar plays out in full before the chase
	if (IsAlerting() && Now < AlertEndTime)
	{
		return;
	}

	const bool bWasCalm = GetState() == EMonsterState::Wander || GetState() == EMonsterState::Linger;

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

		// first sight of a player while calm: stop, snap the head round to them and roar before the chase
		if (bWasCalm)
		{
			StartAlert(Target->GetActorLocation());
			return;
		}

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

void ALightFearMonster::UpdateSeenPlayers()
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

		const auto* Character = Cast<ADimhallowCharacter>(Player);
		if (!Player || (Character && !Character->CanPlay()) || (Health && Health->IsDead()) || Now - It.Value().LastSeenTime > LoseSightTime)
		{
			It.RemoveCurrent();
		}
	}
}

void ALightFearMonster::FleeFrom(const TArray<ULightSourceComponent*>& Lights)
{
	// run from where the lights shine from, remembered so the run carries on once we are out of the light
	FVector LightAt = FVector::ZeroVector;
	for (const ULightSourceComponent* Light : Lights)
	{
		LightAt += Light->GetSourceLocation() / FMath::Max(Lights.Num(), 1);
	}
	FleeOrigin = Lights.Num() > 0 ? LightAt : GetActorLocation() - GetActorForwardVector() * 100.0f;
	FleeAwayFrom(FleeOrigin);
}

bool ALightFearMonster::FleeAwayFrom(const FVector& Origin)
{
	FVector AwayDirection = (GetActorLocation() - Origin).GetSafeNormal2D();
	if (AwayDirection.IsNearlyZero())
	{
		AwayDirection = -GetActorForwardVector().GetSafeNormal2D();
	}

	// run straight away if possible, otherwise try turning to either side. The walkable area is only built around the
	// players, so a goal far off may have no ground under it yet; then a shorter run is tried, and the next one picks up from there
	static const float YawOffsets[] = { 0.0f, 45.0f, -45.0f, 90.0f, -90.0f };
	static const float Reaches[] = { 1.0f, 0.6f, 0.35f, 0.2f };

	for (const float Reach : Reaches)
	{
		for (const float YawOffset : YawOffsets)
		{
			FVector Goal = GetActorLocation() + AwayDirection.RotateAngleAxis(YawOffset, FVector::UpVector) * FleeDistance * Reach;
			if (ProjectToNav(Goal) && FVector::Dist2D(Goal, Origin) > FVector::Dist2D(GetActorLocation(), Origin) + 150.0f && MoveToward(Goal, FleeSpeed))
			{
				return true;
			}
		}
	}

	// nothing straight ahead has ground yet: take whichever reachable spot nearby leaves the origin furthest behind
	if (UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld()))
	{
		const float Now = FVector::Dist2D(GetActorLocation(), Origin);
		FVector Best = FVector::ZeroVector;
		float BestDistance = Now + 150.0f;
		for (int32 Try = 0; Try < 24; ++Try)
		{
			FNavLocation Spot;
			if (Nav->GetRandomReachablePointInRadius(GetActorLocation(), FleeDistance * 0.6f, Spot))
			{
				const float Distance = FVector::Dist2D(Spot.Location, Origin);
				if (Distance > BestDistance)
				{
					BestDistance = Distance;
					Best = Spot.Location;
				}
			}
		}
		if (!Best.IsZero() && MoveToward(Best, FleeSpeed))
		{
			return true;
		}
	}
	StopMove();
	return false;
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
