#include "Monster/SoundSeekerMonster.h"
#include "Monster/SoundSourceComponent.h"
#include "Engine/World.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Net/UnrealNetwork.h"
#include "CollisionQueryParams.h"

ASoundSeekerMonster::ASoundSeekerMonster()
{
	// the body hangs off a pivot, so it can be lifted onto a trunk or wall while the capsule waits on the ground below
	PerchPivot = CreateDefaultSubobject<USceneComponent>(TEXT("PerchPivot"));
	PerchPivot->SetupAttachment(GetCapsuleComponent());
	GetMesh()->SetupAttachment(PerchPivot);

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

	// the imported skin is so pale it glares white in the flashlight; this one darkens the texture (SkinTint)
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Skin(TEXT("/Game/Monster/SoundSeeker/SoundSeeker/Materials/M_SoundSeekerSkin.M_SoundSeekerSkin"));

	if (Skin.Succeeded())
	{
		GetMesh()->SetMaterial(0, Skin.Object);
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

	// the spider's motions barely bend the last joint, so the human hands would stay stiff in line with the forearms
	HandBones = { TEXT("3_R_021"), TEXT("7_R_024"), TEXT("11_R_027"), TEXT("15_R_030"),
		TEXT("3_L_033"), TEXT("7_L_036"), TEXT("11_L_039"), TEXT("15_L_042") };
}

void ASoundSeekerMonster::ApplyChasePose(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!Body || !Body->GetSkeletalMeshAsset() || HandBones.Num() == 0)
	{
		return;
	}

	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	const FTransform Component = Body->GetComponentTransform();
	// the pose is in the mesh's own units, with the body's floor at Z = 0; the settings are in world centimetres
	const float Scale = FMath::Max(Body->GetComponentScale().Z, KINDA_SMALL_NUMBER);
	const float PlantHeight = HandPlantHeight / Scale;
	const float LiftHeight = FMath::Max(HandLiftHeight / Scale, PlantHeight + KINDA_SMALL_NUMBER);
	const float DeltaTime = GetWorld()->GetDeltaSeconds();
	const float Follow = HandFollowTime > 0.0f ? 1.0f - FMath::Exp(-DeltaTime / HandFollowTime) : 1.0f;
	const float SurfaceFollow = HandSurfaceFollowTime > 0.0f ? 1.0f - FMath::Exp(-DeltaTime / HandSurfaceFollowTime) : 1.0f;
	const bool bFirstPose = HandDirections.Num() != HandBones.Num();
	HandDirections.SetNum(HandBones.Num());
	HandSurfacePoints.SetNum(HandBones.Num());
	HandSurfaceNormals.SetNum(HandBones.Num());
	HandSurfaceWeights.SetNum(HandBones.Num());

	// the arms reach for the real surface only where someone can see it, and never while falling
	const bool bReach = bHandsOnSurface && GetNetMode() != NM_DedicatedServer && Perch != ESoundSeekerPerch::Dropping && Body->WasRecentlyRendered(0.5f);
	// up on a trunk the arms also look sideways towards the body, where a round trunk curves away under them
	const bool bClinging = Perch != ESoundSeekerPerch::None && Perch != ESoundSeekerPerch::Dropping;
	// a lifted hand hangs towards the ground, whichever way the body is turned
	const FVector Gravity = Component.InverseTransformVectorNoScale(-FVector::ZAxisVector);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(SoundSeekerHands), true, this);
	const FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	const float Reach = HandSurfaceReach / Scale;

	for (int32 Index = 0; Index < HandBones.Num(); ++Index)
	{
		const int32 Wrist = Body->GetBoneIndex(HandBones[Index]);
		const int32 Elbow = Wrist != INDEX_NONE ? Skeleton.GetParentIndex(Wrist) : INDEX_NONE;
		const int32 Shoulder = Elbow != INDEX_NONE ? Skeleton.GetParentIndex(Elbow) : INDEX_NONE;
		int32 Tip = INDEX_NONE;
		for (int32 Bone = Wrist + 1; Wrist != INDEX_NONE && Bone < Skeleton.GetNum(); ++Bone)
		{
			if (Skeleton.GetParentIndex(Bone) == Wrist)
			{
				Tip = Bone;
				break;
			}
		}
		if (!Pose.IsValidIndex(Wrist) || !Pose.IsValidIndex(Elbow) || !Pose.IsValidIndex(Shoulder) || !Pose.IsValidIndex(Tip))
		{
			continue;
		}

		// --- find the surface under the hand: straight down from the wrist, then in towards the body
		const FVector Animated = Pose[Wrist].GetLocation();
		bool bFound = false;
		FVector SurfacePoint = FVector::ZeroVector;
		FVector SurfaceNormal = FVector::ZAxisVector;
		if (bReach)
		{
			FHitResult Hit;
			const FVector From = Component.TransformPosition(Animated + FVector::ZAxisVector * Reach * 0.3f);
			bFound = GetWorld()->LineTraceSingleByObjectType(Hit, From, Component.TransformPosition(Animated - FVector::ZAxisVector * Reach), Objects, Params);
			if (!bFound && bClinging)
			{
				const FVector Inward = FVector(0.0f, 0.0f, -Reach * 0.3f) - Animated;
				bFound = GetWorld()->LineTraceSingleByObjectType(Hit, From, Component.TransformPosition(Animated + Inward * 1.3f), Objects, Params);
			}
			if (bFound)
			{
				SurfacePoint = Component.InverseTransformPosition(Hit.ImpactPoint);
				SurfaceNormal = Component.InverseTransformVectorNoScale(Hit.ImpactNormal);
				// a face turned away from the body isn't something to stand on
				bFound = FVector::DotProduct(SurfaceNormal, FVector::ZAxisVector) > 0.15f;
			}
		}

		// ease the surface and how much the arm leans on it, so hands don't jump from one bump to the next
		float& Weight = HandSurfaceWeights[Index];
		FVector& Point = HandSurfacePoints[Index];
		FVector& Normal = HandSurfaceNormals[Index];
		if (bFirstPose || Normal.IsNearlyZero())
		{
			Point = FVector::ZeroVector;
			Normal = FVector::ZAxisVector;
		}
		if (bFound)
		{
			Point = FMath::Lerp(Point, SurfacePoint, SurfaceFollow);
			Normal = FMath::Lerp(Normal, SurfaceNormal, SurfaceFollow).GetSafeNormal(UE_SMALL_NUMBER, FVector::ZAxisVector);
		}
		Weight = FMath::FInterpConstantTo(Weight, bFound ? 1.0f : 0.0f, DeltaTime, 5.0f);

		// the floor the hand works against: the body's own floor plane, bent towards the real surface
		const FVector FloorPoint = FMath::Lerp(FVector::ZeroVector, Point, Weight);
		const FVector FloorNormal = FMath::Lerp(FVector::ZAxisVector, Normal, Weight).GetSafeNormal(UE_SMALL_NUMBER, FVector::ZAxisVector);

		// --- bend the arm so the wrist sits on that surface, as high above it as the animation has it above the body's floor
		if (Weight > KINDA_SMALL_NUMBER)
		{
			const FVector Target = FloorPoint + FloorNormal * FMath::Max(Animated.Z, HandSurfaceLift / Scale);
			const FVector A = Pose[Shoulder].GetLocation();
			const FVector B = Pose[Elbow].GetLocation();
			const float Upper = FVector::Dist(A, B);
			const float Lower = FVector::Dist(B, Animated);
			FVector ToTarget = FMath::Lerp(Animated, Target, Weight) - A;
			const float Distance = FMath::Clamp(ToTarget.Size(), FMath::Abs(Upper - Lower) + 0.1f, (Upper + Lower) * 0.999f);
			const FVector Along = ToTarget.GetSafeNormal();
			if (!Along.IsNearlyZero() && Upper > KINDA_SMALL_NUMBER && Lower > KINDA_SMALL_NUMBER)
			{
				// the elbow stays on the side it bends to now: out and up, like a spider's
				FVector Pole = (B - A) - Along * FVector::DotProduct(B - A, Along);
				Pole = Pole.GetSafeNormal(UE_SMALL_NUMBER, FloorNormal);
				const float CosA = FMath::Clamp((FMath::Square(Upper) + FMath::Square(Distance) - FMath::Square(Lower)) / (2.0f * Upper * Distance), -1.0f, 1.0f);
				const FVector NewElbow = A + Along * (Upper * CosA) + Pole * (Upper * FMath::Sqrt(1.0f - CosA * CosA));
				const FVector NewWrist = A + Along * Distance;

				TurnPoseBone(Skeleton, Pose, Shoulder, FQuat::FindBetweenNormals((B - A).GetSafeNormal(), (NewElbow - A).GetSafeNormal()));
				const FVector WristNow = Pose[Wrist].GetLocation();
				TurnPoseBone(Skeleton, Pose, Elbow, FQuat::FindBetweenNormals((WristNow - NewElbow).GetSafeNormal(), (NewWrist - NewElbow).GetSafeNormal()));
			}
		}

		// --- lay the hand: flat on the surface when planted, hanging limp when lifted
		const FVector WristAt = Pose[Wrist].GetLocation();
		const FVector Hand = Pose[Tip].GetLocation() - WristAt;
		const float Length = Hand.Size();
		const FVector Forearm = (WristAt - Pose[Elbow].GetLocation()).GetSafeNormal();
		if (Length < KINDA_SMALL_NUMBER || Forearm.IsNearlyZero())
		{
			continue;
		}

		// the way the arm reaches out along the surface, from the forearm, or the hand if the forearm points straight into it
		FVector Outward = (Forearm - FloorNormal * FVector::DotProduct(Forearm, FloorNormal)).GetSafeNormal();
		if (Outward.IsNearlyZero())
		{
			Outward = (Hand - FloorNormal * FVector::DotProduct(Hand, FloorNormal)).GetSafeNormal();
		}

		// lays a direction down so the fingertips stop at the surface rather than going through it.
		// A wrist pushed into the surface tips the hand up instead, so the fingers still rest on it
		const float Height = FVector::DotProduct(WristAt - FloorPoint, FloorNormal);
		auto OnFloor = [&](const FVector& Flat)
		{
			const float Drop = FMath::Clamp(Height, -Length * 0.7f, Length);
			const float Along = FMath::Sqrt(FMath::Max(FMath::Square(Length) - FMath::Square(Drop), FMath::Square(Length * 0.05f)));
			return (Flat * Along - FloorNormal * Drop).GetSafeNormal();
		};

		// planted: palm flat on the surface, reaching on out from the arm
		const FVector Planted = OnFloor(Outward);

		// lifted: the hand hangs limp, drooping from the line of the forearm towards the ground
		FVector Hanging = Forearm;
		const FVector Down = (Gravity - Forearm * FVector::DotProduct(Gravity, Forearm)).GetSafeNormal();
		if (!Down.IsNearlyZero())
		{
			const float Droop = FMath::DegreesToRadians(HandHangAngle);
			Hanging = Forearm * FMath::Cos(Droop) + Down * FMath::Sin(Droop);
		}

		const float Lift = FMath::SmoothStep(PlantHeight, LiftHeight, Height);
		FVector Wanted = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Planted, Hanging), Lift).RotateVector(Planted);

		// a hanging hand still never reaches through the surface
		if (Height + FVector::DotProduct(Wanted, FloorNormal) * Length < 0.0f)
		{
			Wanted = OnFloor((Wanted - FloorNormal * FVector::DotProduct(Wanted, FloorNormal)).GetSafeNormal(UE_SMALL_NUMBER, Outward));
		}

		// a wrist only bends so far
		const float Bend = FMath::Acos(FMath::Clamp(FVector::DotProduct(Forearm, Wanted), -1.0f, 1.0f));
		const float MaxBend = FMath::DegreesToRadians(HandMaxBend);
		if (Bend > MaxBend)
		{
			Wanted = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Forearm, Wanted), MaxBend / Bend).RotateVector(Forearm);
		}

		// ease towards it, so a landing step doesn't snap the hand flat in a single frame
		FVector& Direction = HandDirections[Index];
		Direction = bFirstPose ? Wanted : FMath::Lerp(Direction, Wanted, Follow).GetSafeNormal(KINDA_SMALL_NUMBER, Wanted);

		TurnPoseBone(Skeleton, Pose, Wrist, FQuat::FindBetweenNormals(Hand / Length, Direction));
	}
}

void ASoundSeekerMonster::BeginPlay()
{
	Super::BeginPlay();

	// spiders placed in a level before the pivot existed still have the body on the capsule
	if (GetMesh()->GetAttachParent() != PerchPivot)
	{
		GetMesh()->AttachToComponent(PerchPivot, FAttachmentTransformRules::KeepRelativeTransform);
	}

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
		bGoingToPerch = false;

		ClearDebugTarget();

		SetState(EMonsterState::Calm);

		// up on a trunk or wall it curls up and stays there
		if (Perch == ESoundSeekerPerch::None)
		{
			TickWander();
		}
		else
		{
			TickPerch(Now, true);
		}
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

	// clinging to a trunk or wall, or getting on or off one
	if (TickPerch(Now, false))
	{
		return;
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

void ASoundSeekerMonster::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ASoundSeekerMonster, Perch);
	DOREPLIFETIME(ASoundSeekerMonster, PerchPoint);
	DOREPLIFETIME(ASoundSeekerMonster, PerchNormal);
}

void ASoundSeekerMonster::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// every machine eases the body onto and off the surface by itself, from the replicated phase
	const bool bUp = Perch == ESoundSeekerPerch::Climbing || Perch == ESoundSeekerPerch::Perched;
	const float Time = GetPerchTime(Perch);
	PerchAlpha = FMath::FInterpConstantTo(PerchAlpha, bUp ? 1.0f : 0.0f, DeltaTime, 1.0f / FMath::Max(Time, KINDA_SMALL_NUMBER));

	if (Perch != ESoundSeekerPerch::None)
	{
		ShownPerch = Perch;
	}

	UpdatePerchPose();
}

void ASoundSeekerMonster::UpdatePerchPose()
{
	if (PerchAlpha <= 0.0f)
	{
		if (!PerchPivot->GetRelativeTransform().Equals(FTransform::Identity))
		{
			PerchPivot->SetRelativeTransform(FTransform::Identity);
		}
		return;
	}

	// where the body stands on the ground, as if it weren't perched
	const FTransform MeshRelative(GetBaseRotationOffset(), GetBaseTranslationOffset(), GetMesh()->GetRelativeScale3D());
	const FTransform Ground = MeshRelative * GetCapsuleComponent()->GetComponentTransform();

	// the body's up is the surface normal. Head down, its front (-Y) points down the surface
	const FVector Normal = FVector(PerchNormal).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Up = (FVector::ZAxisVector - Normal * FVector::DotProduct(FVector::ZAxisVector, Normal)).GetSafeNormal(UE_SMALL_NUMBER, FVector::ZAxisVector);
	const FQuat HeadDown = FRotationMatrix::MakeFromYZ(Up, Normal).ToQuat();
	const FQuat HeadUp = FRotationMatrix::MakeFromYZ(-Up, Normal).ToQuat();

	// the climb starts low on the surface, just above the floor the capsule stands on
	const FVector Top = FVector(PerchPoint) + Normal * PerchSurfaceGap;
	const float FloorZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Foot = Top - Up * ((Top.Z - FloorZ - 30.0f) / FMath::Max(Up.Z, 0.3f));

	const float Alpha = PerchAlpha;
	FVector Location = Top;
	FQuat Rotation = HeadDown;

	// a client that missed the fall still has the body come down the quick way
	const ESoundSeekerPerch Path = Perch != ESoundSeekerPerch::None ? Perch : ShownPerch == ESoundSeekerPerch::ClimbingDown ? ESoundSeekerPerch::ClimbingDown : ESoundSeekerPerch::Dropping;

	if (Path == ESoundSeekerPerch::Climbing || Path == ESoundSeekerPerch::Perched)
	{
		// walk onto the foot of the surface turning face up, climb, then spin round to hang head down
		if (Alpha < 0.25f)
		{
			const float T = FMath::SmoothStep(0.0f, 1.0f, Alpha / 0.25f);
			Location = FMath::Lerp(Ground.GetLocation(), Foot, T);
			Rotation = FQuat::Slerp(Ground.GetRotation(), HeadUp, T);
		}
		else if (Alpha < 0.8f)
		{
			Location = FMath::Lerp(Foot, Top, FMath::SmoothStep(0.0f, 1.0f, (Alpha - 0.25f) / 0.55f));
			Rotation = HeadUp;
		}
		else
		{
			// a half turn about the normal; a plain slerp couldn't tell which way to go round
			Rotation = FQuat(Normal, PI * FMath::SmoothStep(0.0f, 1.0f, (Alpha - 0.8f) / 0.2f)) * HeadUp;
		}
	}
	else if (Path == ESoundSeekerPerch::ClimbingDown)
	{
		// head first down the surface, then tip forward onto the ground facing away from it
		if (Alpha > 0.3f)
		{
			Location = FMath::Lerp(Top, Foot, FMath::SmoothStep(0.0f, 1.0f, (1.0f - Alpha) / 0.7f));
		}
		else
		{
			const float T = FMath::SmoothStep(0.0f, 1.0f, (0.3f - Alpha) / 0.3f);
			Location = FMath::Lerp(Foot, Ground.GetLocation(), T);
			Rotation = FQuat::Slerp(HeadDown, Ground.GetRotation(), T);
		}
	}
	else
	{
		// let go: falls away from the surface, speeding up, and twists round to land facing the noise
		const float T = 1.0f - Alpha;
		Location = FMath::Lerp(Top, Ground.GetLocation(), FMath::Sin(T * HALF_PI));
		Location.Z = FMath::Lerp(Top.Z, Ground.GetLocation().Z, T * T);
		Rotation = FQuat::Slerp(HeadDown, Ground.GetRotation(), FMath::SmoothStep(0.0f, 1.0f, T));
	}

	const FTransform MeshWorld(Rotation, Location, Ground.GetScale3D());
	PerchPivot->SetWorldTransform(MeshRelative.Inverse() * MeshWorld);
}

UAnimSequence* ASoundSeekerMonster::GetPostureAnimation(float& OutPlayRate) const
{
	switch (Perch)
	{
	case ESoundSeekerPerch::Climbing:
	case ESoundSeekerPerch::ClimbingDown:
		OutPlayRate = ClimbAnimationRate;
		return WalkAnimation;
	case ESoundSeekerPerch::Perched:
		OutPlayRate = 1.0f;
		return IdleAnimation;
	case ESoundSeekerPerch::Dropping:
		OutPlayRate = DropAnimationRate;
		return MoveAnimation;
	default:
		return nullptr;
	}
}

void ASoundSeekerMonster::SetPerch(ESoundSeekerPerch NewPerch, float Duration)
{
	Perch = NewPerch;
	PerchPhaseEndTime = GetWorld()->GetTimeSeconds() + Duration;
	OnRep_Perch();
}

void ASoundSeekerMonster::OnRep_Perch()
{
	// while the body is up on the surface, players walk freely past the empty capsule below it
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, Perch == ESoundSeekerPerch::None ? ECR_Block : ECR_Ignore);
}

bool ASoundSeekerMonster::TickPerch(float Now, bool bHold)
{
	// a noise makes it let go wherever it is on the surface, turned to land facing it
	auto Drop = [&]()
	{
		const FVector ToGoal = GoalLocation - GetActorLocation();
		if (!ToGoal.IsNearlyZero())
		{
			SetActorRotation(FRotator(0.0f, ToGoal.Rotation().Yaw, 0.0f));
		}
		SetState(EMonsterState::Chase);
		SetDebugTarget(GoalLocation);
		SetPerch(ESoundSeekerPerch::Dropping, GetPerchTime(ESoundSeekerPerch::Dropping));
	};

	switch (Perch)
	{
	case ESoundSeekerPerch::None:
	{
		if (bGoingToPerch)
		{
			// a noise comes first
			if (bHasGoal)
			{
				bGoingToPerch = false;
				NextPerchCheckTime = Now + PerchCheckInterval;
				return false;
			}

			SetState(EMonsterState::Wander);

			if (FVector::Dist2D(GetActorLocation(), PerchBase) > 60.0f && MoveToward(PerchBase, WanderSpeed, 30.0f))
			{
				return true;
			}

			bGoingToPerch = false;

			// got there: face the surface and climb. Couldn't get there: try again later
			if (FVector::Dist2D(GetActorLocation(), PerchBase) <= 120.0f)
			{
				StopMove();
				SetActorRotation(FRotator(0.0f, (-FVector(PerchNormal)).Rotation().Yaw, 0.0f));
				SetPerch(ESoundSeekerPerch::Climbing, GetPerchTime(ESoundSeekerPerch::Climbing));
				return true;
			}

			NextPerchCheckTime = Now + PerchCheckInterval;
			return false;
		}

		// now and then, while wandering about with nothing to hear, look for something to cling to
		if (!bHasGoal && GetState() == EMonsterState::Wander && !IsMoving() && Now >= NextPerchCheckTime)
		{
			NextPerchCheckTime = Now + PerchCheckInterval;

			FVector Point, Normal, Base;
			if (FMath::FRand() < PerchChance && FindPerchSpot(Point, Normal, Base))
			{
				PerchPoint = Point;
				PerchNormal = Normal;
				PerchBase = Base;
				bGoingToPerch = true;
				return true;
			}
		}
		return false;
	}

	case ESoundSeekerPerch::Climbing:
		if (bHasGoal)
		{
			Drop();
		}
		else if (Now >= PerchPhaseEndTime)
		{
			SetPerch(ESoundSeekerPerch::Perched, FMath::FRandRange(PerchDuration.X, FMath::Max(PerchDuration.X, PerchDuration.Y)));
		}
		return true;

	case ESoundSeekerPerch::Perched:
		if (bHasGoal)
		{
			Drop();
		}
		else if (bHold)
		{
			// calmed: stays up there until it can hear again
			PerchPhaseEndTime = FMath::Max(PerchPhaseEndTime, Now + 1.0f);
		}
		else if (Now >= PerchPhaseEndTime)
		{
			// climb down head first, landing facing away from the surface
			SetActorRotation(FRotator(0.0f, FVector(PerchNormal).Rotation().Yaw, 0.0f));
			SetPerch(ESoundSeekerPerch::ClimbingDown, GetPerchTime(ESoundSeekerPerch::ClimbingDown));
		}
		return true;

	case ESoundSeekerPerch::ClimbingDown:
		if (bHasGoal)
		{
			Drop();
		}
		else if (Now >= PerchPhaseEndTime)
		{
			SetPerch(ESoundSeekerPerch::None, 0.0f);
			NextPerchCheckTime = Now + PerchCooldown;
		}
		return true;

	case ESoundSeekerPerch::Dropping:
		if (Now < PerchPhaseEndTime)
		{
			return true;
		}
		// landed: off after the noise at once
		SetPerch(ESoundSeekerPerch::None, 0.0f);
		NextPerchCheckTime = Now + PerchCooldown;
		return false;
	}

	return false;
}

float ASoundSeekerMonster::GetPerchTime(ESoundSeekerPerch Phase) const
{
	// the times are for ClimbReferenceHeight; a higher perch is a longer climb, and a longer fall
	const float FloorZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Ratio = FMath::Max((PerchPoint.Z - FloorZ) / FMath::Max(ClimbReferenceHeight, 1.0f), 0.5f);

	switch (Phase)
	{
	case ESoundSeekerPerch::Climbing:
		return ClimbUpTime * Ratio;
	case ESoundSeekerPerch::ClimbingDown:
		return ClimbDownTime * Ratio;
	default:
		return DropTime * FMath::Sqrt(Ratio);
	}
}

bool ASoundSeekerMonster::FindPerchSpot(FVector& OutPoint, FVector& OutNormal, FVector& OutBase) const
{
	UWorld* World = GetWorld();
	const FVector Origin = GetActorLocation();
	const float FloorZ = Origin.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	// trees often have no simple collision, so the traces go against the triangles
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SoundSeekerPerch), true, this);
	const FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	const float MinFlat = FMath::Cos(FMath::DegreesToRadians(PerchMaxLean));

	// how high we'd like to go this time. A surface that ends lower has us cling lower
	const float MinHeight = PerchMinHeight;
	const float WantedHeight = FMath::Max(FMath::FRandRange(PerchHeightRange.X, FMath::Max(PerchHeightRange.X, PerchHeightRange.Y)), MinHeight);

	float BestDistance = TNumericLimits<float>::Max();
	bool bFound = false;
	const float StartAngle = FMath::FRandRange(0.0f, 2.0f * PI);

	for (int32 Try = 0; Try < PerchSearchTries; ++Try)
	{
		// look straight out at the lowest height we'd cling at, in evenly spread directions, so low walls are found too
		const float Angle = StartAngle + 2.0f * PI * Try / PerchSearchTries;
		const FVector Direction(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
		const FVector From(Origin.X, Origin.Y, FloorZ + MinHeight);

		FHitResult Hit;
		if (!World->LineTraceSingleByObjectType(Hit, From, From + Direction * PerchSearchRadius, Objects, Params) || Hit.Distance >= BestDistance)
		{
			continue;
		}

		// steep enough to climb, and facing back at us
		if (FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.0f).Size() < MinFlat || FVector::DotProduct(Hit.ImpactNormal, -Direction) < 0.3f)
		{
			continue;
		}
		const FVector Out = FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.0f).GetSafeNormal();
		const FVector Low = Hit.ImpactPoint;

		// wide enough to hold on to: the surface carries on to both sides. A round trunk curves away a little, a thin wall's end stops
		const FVector Side(-Out.Y, Out.X, 0.0f);
		auto IsWideEnough = [&](const FVector& At)
		{
			for (const float Sign : { -1.0f, 1.0f })
			{
				const FVector Beside = At + Side * (Sign * PerchMinWidth * 0.5f);
				FHitResult Edge;
				if (!World->LineTraceSingleByObjectType(Edge, Beside + Out * 60.0f, Beside - Out * 60.0f, Objects, Params)
					|| FMath::Abs(FVector::DotProduct(Edge.ImpactPoint - At, Out)) > 45.0f)
				{
					return false;
				}
			}
			return true;
		};
		if (!IsWideEnough(Low))
		{
			continue;
		}

		// somewhere to stand at its foot, on a floor about as far down as we looked from
		const FVector Stand = Low + Out * PerchStandOff;
		FHitResult Floor;
		if (!World->LineTraceSingleByObjectType(Floor, Stand, Stand - FVector(0.0f, 0.0f, MinHeight + 200.0f), Objects, Params)
			|| FMath::Abs(Low.Z - Floor.ImpactPoint.Z - MinHeight) > 80.0f)
		{
			continue;
		}
		const float SurfaceFloor = Floor.ImpactPoint.Z;

		FVector Base = Floor.ImpactPoint;
		if (!ProjectToNav(Base, FVector(100.0f, 100.0f, 250.0f)) || FVector::Dist2D(Base, Stand) > 100.0f)
		{
			continue;
		}

		// walk up the surface in steps to see how high it goes without a gap, from near the floor
		const float Step = 50.0f;
		float Top = 0.0f;
		bool bGap = false;
		for (float Height = Step; Height <= WantedHeight + PerchSurfaceAbove + KINDA_SMALL_NUMBER; Height += Step)
		{
			const FVector Along(Low.X, Low.Y, SurfaceFloor + Height);
			FHitResult Wall;
			if (!World->LineTraceSingleByObjectType(Wall, Along + Out * 60.0f, Along - Out * 60.0f, Objects, Params)
				|| FMath::Abs(FVector::DotProduct(Wall.ImpactPoint - Low, Out)) > 45.0f)
			{
				bGap = true;
				break;
			}
			Top = Height;
		}

		// a gap low down means there's nothing to climb from the floor. Otherwise cling as high as we wanted, or as the surface allows
		const float Height = bGap ? Top - PerchSurfaceAbove : WantedHeight;
		if (Height < MinHeight)
		{
			continue;
		}

		// the exact point and facing at that height
		const FVector At(Low.X, Low.Y, SurfaceFloor + Height);
		FHitResult Cling;
		if (!World->LineTraceSingleByObjectType(Cling, At + Out * 60.0f, At - Out * 60.0f, Objects, Params)
			|| FVector(Cling.ImpactNormal.X, Cling.ImpactNormal.Y, 0.0f).Size() < MinFlat
			|| !IsWideEnough(Cling.ImpactPoint))
		{
			continue;
		}

		BestDistance = Hit.Distance;
		OutPoint = Cling.ImpactPoint;
		OutNormal = Cling.ImpactNormal;
		OutBase = Base;
		bFound = true;
	}

	return bFound;
}
