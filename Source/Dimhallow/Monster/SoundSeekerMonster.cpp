#include "Monster/SoundSeekerMonster.h"
#include "Items/MonsterDropItem.h"
#include "Monster/SoundSourceComponent.h"
#include "Monster/MonsterSafeZone.h"
#include "Engine/World.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Net/UnrealNetwork.h"
#include "CollisionQueryParams.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "DimhallowCharacter.h"
#include "Camera/CameraComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

ASoundSeekerMonster::ASoundSeekerMonster()
{
	// 쉘터의 큰 리프트에서 시체가 팔리는 값. 잡기 어려운 괴물일수록 비쌉니다
	CorpseValue = 250;
	// 죽은 자리 옆에 떨어지는 전리품. 판매 리프트에서 팔 수 있습니다
	DropItemClass = ASpiderEarItem::StaticClass();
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

	// 맞으면 앞몸을 뒤로 젖히며 앞다리를 들어 움츠렸다가 제자리로 돌아옵니다. 맞은 반대쪽으로 반걸음 물러납니다
	static ConstructorHelpers::FObjectFinder<UAnimSequence> HitAnim(TEXT("/Game/Monster/SoundSeeker/A_SoundSeeker_Hit.A_SoundSeeker_Hit"));
	if (HitAnim.Succeeded()) HitReactAnimation = HitAnim.Object;
	HitReactDuration = 0.83f;
	HitReactRate = 1.0f;
	HitStepBack = 50.0f;
	HitStepDelay = 0.03f;
	HitStepTime = 0.35f;
	// 맞으면 짧게 끼익하고, 죽을 때는 공격 소리를 늘여 길게 웁니다
	static ConstructorHelpers::FObjectFinder<USoundBase> HurtCry(TEXT("/Game/Audio/Monster/SoundSeeker/SS_Hit.SS_Hit"));
	if (HurtCry.Succeeded()) HitSound = HurtCry.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DeathCry(TEXT("/Game/Audio/Monster/SoundSeeker/SS_Death.SS_Death"));
	if (DeathCry.Succeeded()) DeathSound = DeathCry.Object;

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

	// played slower than the ground it covers, with the swing widened by StrideScale, so each step is a long sweep
	// rather than a scurry. The run is the same walk sped up, but not all the way to the chase speed, or the legs blur
	WalkAnimationSpeed = 120.0f;
	MoveAnimationSpeed = 240.0f;

	// a small wet, sticky press as each hand takes hold, its pitch varied a little each time
	// single wet presses cut from one recording, also what the execution sounds like, hand after hand
	for (int32 Index = 1; Index <= 8; ++Index)
	{
		const FString Path = FString::Printf(TEXT("/Game/Audio/Monster/SoundSeeker/SS_Squelch_%02d.SS_Squelch_%02d"), Index, Index);
		ConstructorHelpers::FObjectFinder<USoundBase> Squelch(*Path);
		if (Squelch.Succeeded()) GrabSounds.Add(Squelch.Object);
	}

	// its own scuttle, one tap per leg end coming down, instead of the light monsters' steps
	FootstepSounds.Reset();
	for (int32 Index = 1; Index <= 10; ++Index)
	{
		const FString Path = FString::Printf(TEXT("/Game/Audio/Monster/SoundSeeker/SS_Step_%02d.SS_Step_%02d"), Index, Index);
		ConstructorHelpers::FObjectFinder<USoundBase> Step(*Path);
		if (Step.Succeeded()) FootstepSounds.Add(Step.Object);
	}
	FootstepBones = { TEXT("3_R_end_061"), TEXT("7_R_end_067"), TEXT("11_R_end_062"), TEXT("15_R_end_056"),
		TEXT("3_L_end_00"), TEXT("7_L_end_065"), TEXT("11_L_end_055"), TEXT("15_L_end_058") };
	FootstepMinGap = 0.09f;

	// mutterings now and then while it roams
	for (int32 Index = 1; Index <= 5; ++Index)
	{
		const FString Path = FString::Printf(TEXT("/Game/Audio/Monster/SoundSeeker/SS_Idle_%02d.SS_Idle_%02d"), Index, Index);
		ConstructorHelpers::FObjectFinder<USoundBase> Idle(*Path);
		if (Idle.Succeeded()) IdleSounds.Add(Idle.Object);
	}
	static ConstructorHelpers::FObjectFinder<USoundBase> Swing(TEXT("/Game/Audio/Monster/SoundSeeker/SS_Attack.SS_Attack"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Land(TEXT("/Game/Audio/Monster/SoundSeeker/SS_Land.SS_Land"));
	if (Swing.Succeeded()) AttackSound = Swing.Object;
	if (Land.Succeeded()) LandSound = Land.Object;
	// the shriek of the light monsters' kills as it catches someone
	static ConstructorHelpers::FObjectFinder<USoundBase> ScreamA(TEXT("/Game/Audio/Monster/LightSeeker/LS_Execute.LS_Execute"));
	static ConstructorHelpers::FObjectFinder<USoundBase> ScreamB(TEXT("/Game/Audio/Monster/LightFear/LF_Execute.LF_Execute"));
	if (ScreamA.Succeeded()) ExecuteScreamSounds.Add(ScreamA.Object);
	if (ScreamB.Succeeded()) ExecuteScreamSounds.Add(ScreamB.Object);

	// catching a player wraps them up rather than just hurting them. The idle holds the legs while the arms work
	ExecuteAnimation = IdleAnimation;
	ExecuteAnimationRate = 1.0f;
	ExecuteHoldDistance = 150.0f;
	// 맞으면 30씩 깎이고, 체력이 0이 되는 한 대에서 손바닥으로 덮어 처형합니다
	AttackDamage = 30.0f;
	// 쓰러진 몸이 지형을 뚫고 빠지지 않게 늘 시체 밑에 보이지 않는 판을 깝니다
	RagdollFloorMinBoneScale = 0.0f;

	// a scurrying walk, paused mid step, looks frozen; stand idle when blocked while hunting
	bIdleWhenStoppedHunting = true;

	// the spider's motions barely bend the last joint, so the human hands would stay stiff in line with the forearms
	HandBones = { TEXT("3_R_021"), TEXT("7_R_024"), TEXT("11_R_027"), TEXT("15_R_030"),
		TEXT("3_L_033"), TEXT("7_L_036"), TEXT("11_L_039"), TEXT("15_L_042") };
}

void ASoundSeekerMonster::ApplyStride(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	const float DeltaTime = GetWorld()->GetDeltaSeconds();
	const float Follow = 1.0f - FMath::Exp(-DeltaTime / FMath::Max(StrideMeanTime, 0.05f));
	const bool bFirst = StrideMeans.Num() != HandBones.Num() * 2;
	StrideMeans.SetNum(HandBones.Num() * 2);

	// only on the ground and on the move; standing still or clinging keeps the motion as it is
	const float Speed = GetVelocity().Size2D();
	const float Amount = Perch == ESoundSeekerPerch::None ? FMath::Clamp(Speed / FMath::Max(WalkAnimationSpeed, 1.0f), 0.0f, 1.0f) : 0.0f;
	const float Scale = 1.0f + (FMath::Lerp(StrideScale, ChaseStrideScale, ChaseAlpha) - 1.0f) * Amount;

	for (int32 Index = 0; Index < HandBones.Num(); ++Index)
	{
		const int32 Wrist = Body->GetBoneIndex(HandBones[Index]);
		const int32 Elbow = Wrist != INDEX_NONE ? Skeleton.GetParentIndex(Wrist) : INDEX_NONE;
		const int32 Shoulder = Elbow != INDEX_NONE ? Skeleton.GetParentIndex(Elbow) : INDEX_NONE;
		const int32 Joints[2] = { Shoulder, Elbow };

		for (int32 Slot = 0; Slot < 2; ++Slot)
		{
			const int32 Bone = Joints[Slot];
			const int32 Parent = Bone != INDEX_NONE ? Skeleton.GetParentIndex(Bone) : INDEX_NONE;
			if (!Pose.IsValidIndex(Bone) || !Pose.IsValidIndex(Parent))
			{
				continue;
			}

			// the joint's turn against its parent, and the middle it swings about
			const FQuat Local = Pose[Parent].GetRotation().Inverse() * Pose[Bone].GetRotation();
			FQuat& Mean = StrideMeans[Index * 2 + Slot];
			Mean = bFirst || Mean.IsIdentity() ? Local : FQuat::Slerp(Mean, Local, Follow).GetNormalized();

			if (Scale <= 1.0f + KINDA_SMALL_NUMBER)
			{
				continue;
			}

			// push the turn further from the middle the same way it is already going
			FVector Axis;
			float Angle;
			(Mean.Inverse() * Local).GetNormalized().ToAxisAndAngle(Axis, Angle);
			if (Angle > UE_PI)
			{
				Angle -= UE_TWO_PI;
			}
			const FQuat Wide = Mean * FQuat(Axis, Angle * Scale);

			// turn the joint about its own root and carry the rest of the leg with it
			const FTransform Before = Pose[Bone];
			const FQuat Turn = (Pose[Parent].GetRotation() * Wide) * Before.GetRotation().Inverse();
			const FVector Pivot = Before.GetLocation();
			for (int32 Child = Bone; Child < Pose.Num(); ++Child)
			{
				bool bBelow = Child == Bone;
				for (int32 Up = Skeleton.GetParentIndex(Child); !bBelow && Up != INDEX_NONE; Up = Skeleton.GetParentIndex(Up))
				{
					bBelow = Up == Bone;
				}
				if (bBelow)
				{
					Pose[Child].SetLocation(Pivot + Turn.RotateVector(Pose[Child].GetLocation() - Pivot));
					Pose[Child].SetRotation((Turn * Pose[Child].GetRotation()).GetNormalized());
				}
			}
		}
	}
}

void ASoundSeekerMonster::ApplyDeadPose(TArray<FTransform>& Pose)
{
	// 죽은 몸은 손을 바닥에 붙이지 않습니다(축 늘어진 시체 손이 움직여 보였습니다). 쓰러지기 전 잠깐은 팔을 오그립니다
	USkeletalMeshComponent* Body = GetMesh();
	if (Body && Body->GetSkeletalMeshAsset() && HandBones.Num() > 0 && !Body->IsSimulatingPhysics() && DeathStartTime >= 0.0f) ApplyDeathCurl(Pose);
}

void ASoundSeekerMonster::ApplyChasePose(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!Body || !Body->GetSkeletalMeshAsset() || HandBones.Num() == 0)
	{
		return;
	}
	if (IsDead()) return;

	// the chase look comes in on every machine; State is replicated
	ChaseAlpha = FMath::FInterpTo(ChaseAlpha, GetState() == EMonsterState::Chase && Perch == ESoundSeekerPerch::None ? 1.0f : 0.0f, GetWorld()->GetDeltaSeconds(), ChaseBlendSpeed);

	ApplyStride(Pose);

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

	// after the hands are on the ground: the clawing arms come up off it, and the body wrenches round on the rest
	ApplyClaws(Pose);
	ApplyBodyTwist(Pose);
}

void ASoundSeekerMonster::ReachArm(TArray<FTransform>& Pose, FName Hand, const FVector& Target, float Alpha)
{
	USkeletalMeshComponent* Body = GetMesh();
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 Wrist = Body->GetBoneIndex(Hand);
	const int32 Elbow = Wrist != INDEX_NONE ? Skeleton.GetParentIndex(Wrist) : INDEX_NONE;
	const int32 Shoulder = Elbow != INDEX_NONE ? Skeleton.GetParentIndex(Elbow) : INDEX_NONE;
	if (Alpha <= KINDA_SMALL_NUMBER || !Pose.IsValidIndex(Wrist) || !Pose.IsValidIndex(Elbow) || !Pose.IsValidIndex(Shoulder))
	{
		return;
	}

	const FVector A = Pose[Shoulder].GetLocation();
	const FVector B = Pose[Elbow].GetLocation();
	const FVector C = Pose[Wrist].GetLocation();
	const float Upper = FVector::Dist(A, B);
	const float Lower = FVector::Dist(B, C);
	if (Upper < KINDA_SMALL_NUMBER || Lower < KINDA_SMALL_NUMBER)
	{
		return;
	}

	// two bone reach, the elbow kept up and out to its own side like a spider's
	const FVector ToTarget = FMath::Lerp(C, Target, FMath::Clamp(Alpha, 0.0f, 1.0f)) - A;
	const float Distance = FMath::Clamp(ToTarget.Size(), FMath::Abs(Upper - Lower) + 0.1f, (Upper + Lower) * 0.999f);
	const FVector Along = ToTarget.GetSafeNormal();
	if (Along.IsNearlyZero())
	{
		return;
	}
	const FVector Out(A.X >= 0.0f ? 1.0f : -1.0f, 0.0f, 1.0f);
	const FVector Pole = (Out - Along * FVector::DotProduct(Out, Along)).GetSafeNormal(UE_SMALL_NUMBER, FVector::ZAxisVector);
	const float CosA = FMath::Clamp((FMath::Square(Upper) + FMath::Square(Distance) - FMath::Square(Lower)) / (2.0f * Upper * Distance), -1.0f, 1.0f);
	const FVector NewElbow = A + Along * (Upper * CosA) + Pole * (Upper * FMath::Sqrt(1.0f - CosA * CosA));
	const FVector NewWrist = A + Along * Distance;

	TurnPoseBone(Skeleton, Pose, Shoulder, FQuat::FindBetweenNormals((B - A).GetSafeNormal(), (NewElbow - A).GetSafeNormal()));
	const FVector WristNow = Pose[Wrist].GetLocation();
	TurnPoseBone(Skeleton, Pose, Elbow, FQuat::FindBetweenNormals((WristNow - NewElbow).GetSafeNormal(), (NewWrist - NewElbow).GetSafeNormal()));
}

void ASoundSeekerMonster::ApplyClaws(TArray<FTransform>& Pose)
{
	if (ChaseAlpha <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	USkeletalMeshComponent* Body = GetMesh();
	// the pose is in the mesh's own units; the settings are in world centimetres. The body faces -Y with +Z up
	const float Scale = FMath::Max(Body->GetComponentScale().Z, KINDA_SMALL_NUMBER);
	const float Time = GetWorld()->GetTimeSeconds();

	for (int32 Index = 0; Index < ClawHands.Num(); ++Index)
	{
		const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
		const int32 Wrist = Body->GetBoneIndex(ClawHands[Index]);
		const int32 Elbow = Wrist != INDEX_NONE ? Skeleton.GetParentIndex(Wrist) : INDEX_NONE;
		const int32 Shoulder = Elbow != INDEX_NONE ? Skeleton.GetParentIndex(Elbow) : INDEX_NONE;
		if (!Pose.IsValidIndex(Shoulder))
		{
			continue;
		}

		// each grab reaches up and out ahead, then rakes down and back towards the body, the two arms taking turns
		const FVector A = Pose[Shoulder].GetLocation();
		const float Side = A.X >= 0.0f ? 1.0f : -1.0f;
		const float Phase = Time * ClawRate * UE_TWO_PI + Index * UE_PI;
		const float Forward = ClawReach.Y + ClawSweep.X * FMath::Sin(Phase);
		const float Up = ClawReach.Z + ClawSweep.Y * FMath::Cos(Phase);
		ReachArm(Pose, ClawHands[Index], A + FVector(Side * ClawReach.X, -Forward, Up) / Scale, ChaseAlpha);
	}
}

void ASoundSeekerMonster::ApplyBodyTwist(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	const int32 Root = Body->GetBoneIndex(TEXT("body_018"));
	if (!Pose.IsValidIndex(Root))
	{
		return;
	}

	// pick a new angle to snap to every so often, now and then straight again
	const float Now = GetWorld()->GetTimeSeconds();
	if (ChaseAlpha <= KINDA_SMALL_NUMBER)
	{
		TwistTarget = FRotator::ZeroRotator;
	}
	else if (Now >= NextTwistTime)
	{
		TwistTarget = FMath::FRand() < TwistReturnChance ? FRotator::ZeroRotator : FRotator(
			FMath::FRandRange(-TwistAngles.Y, TwistAngles.Y), FMath::FRandRange(-TwistAngles.X, TwistAngles.X), FMath::FRandRange(-TwistAngles.Z, TwistAngles.Z));
		NextTwistTime = Now + FMath::FRandRange(TwistInterval.X, TwistInterval.Y);
	}

	const float DeltaTime = GetWorld()->GetDeltaSeconds();
	const float Snap = 1.0f - FMath::Exp(-DeltaTime / FMath::Max(TwistSnapTime, 0.01f));
	TwistNow = FMath::Lerp(TwistNow, TwistTarget * ChaseAlpha, Snap);
	if (TwistNow.IsNearlyZero(0.01f))
	{
		return;
	}

	// the body turns about its own bone; the legs keep their places, so the flesh wrenches round on them.
	// The body faces -Y with +X to its side: yaw turns about Z, pitch tips the front about X, roll rolls it about Y
	const FQuat Turn = FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(TwistNow.Yaw))
		* FQuat(FVector::XAxisVector, FMath::DegreesToRadians(TwistNow.Pitch))
		* FQuat(FVector::YAxisVector, FMath::DegreesToRadians(TwistNow.Roll));
	Pose[Root].SetRotation((Turn * Pose[Root].GetRotation()).GetNormalized());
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

void ASoundSeekerMonster::SettleInNest(const FVector& Centre, float Radius)
{
	if (!HasAuthority()) return;
	bLivesInNest = true;
	WanderRadius = Radius;
	SetWanderAnchor(Centre);
}

void ASoundSeekerMonster::HangInNest(const FVector& Point, const FVector& Normal)
{
	if (!HasAuthority()) return;
	bHasNestPerch = true;
	NestPerchPoint = Point;
	NestPerchNormal = Normal;
	NestPerchBase = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	PerchPoint = Point;
	PerchNormal = Normal;
	PerchBase = NestPerchBase;
	SetPerch(ESoundSeekerPerch::Perched, PerchDuration.Y);
	// already up there: no climb to watch
	PerchAlpha = 1.0f;
	ShownPerch = Perch;
	UpdatePerchPose();
}

void ASoundSeekerMonster::DressAsDecoration(USkeletalMeshComponent* Body, const FVector& Point, const FVector& Normal, const FVector& Head) const
{
	if (!Body) return;
	const USkeletalMeshComponent* Own = GetMesh();
	Body->SetSkeletalMeshAsset(Own->GetSkeletalMeshAsset());
	for (int32 Slot = 0; Slot < Own->GetNumMaterials(); ++Slot) Body->SetMaterial(Slot, Own->GetMaterial(Slot));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->SetCanEverAffectNavigation(false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;

	// the same pose as a perched one: its up is the surface normal, and its front is -Y
	const FVector Out = Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	Body->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZY(Out, -Head).ToQuat(), Point + Out * PerchSurfaceGap, FVector(BodyScale)));
	if (IdleAnimation)
	{
		Body->PlayAnimation(IdleAnimation, true);
		// each breathes in its own time
		Body->SetPosition(FMath::FRandRange(0.0f, IdleAnimation->GetPlayLength()), false);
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

bool ASoundSeekerMonster::CanSwingBack() const
{
	// 나무나 벽에 붙어 있거나 오르내리는 중에는 되받아치지 않습니다. 땅에 있을 때만 휘두릅니다
	return SoundPerch == ESoundSeekerPerch::None && Super::CanSwingBack();
}

void ASoundSeekerMonster::UpdateState()
{
	const float Now = GetWorld()->GetTimeSeconds();

	// crawling over walls and roofs, or up on a roof listening, plays out on its own
	if (TickSurface(Now))
	{
		return;
	}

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

		// a noise behind a closed door: go and pound on it rather than over the roof
		if (GoKnockOnDoorInto(GoalLocation))
		{
			return;
		}

		// a noise from inside a building is gone after over its roof; a wall in the way is climbed over rather than gone a long way round
		// a spider of the nest that is under the cave's roof itself runs along the tunnels instead
		if (Now >= NextClimbCheckTime && !(bLivesInNest && IsUnderRoof(GetActorLocation())))
		{
			NextClimbCheckTime = Now + ClimbCheckInterval;

			const bool bIndoors = IsUnderRoof(GoalLocation);
			TArray<FSoundSeekerSurfaceStep> Path;
			int32 WayUp = 0;

			if (bIndoors)
			{
				// look straight at it first, then to either side, so an open door doesn't hide the walls
				for (const float Yaw : { 0.0f, 25.0f, -25.0f, 50.0f, -50.0f })
				{
					if (BuildClimbPath(GoalLocation, true, Yaw, Path, WayUp))
					{
						// remember the way up, to come back down it
						RoofWayUp.Reset();
						for (int32 Index = 0; Index < FMath::Min(WayUp, Path.Num()); ++Index)
						{
							RoofWayUp.Add(Path[Index]);
						}
						StartSurfacePath(Path, true);
						return;
					}
				}
			}
			else if (BuildClimbPath(GoalLocation, false, 0.0f, Path, WayUp) && NeedsToClimb(GoalLocation))
			{
				StartSurfacePath(Path, false);
				return;
			}
		}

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

void ASoundSeekerMonster::OnGaveUpDoor()
{
	// it went quiet behind the door: the next noise brings us back
	bHasGoal = false;
	GoalInstigator.Reset();
	bLingerAfterAttack = false;
}

void ASoundSeekerMonster::HearSound(const FMonsterSound& Sound)
{
	// monsters are deaf to the noises they and other monsters make. Those are for players to hear
	if (Cast<AMonsterBase>(Sound.Instigator.Get()))
	{
		return;
	}

	// noise made inside a safe zone such as the shelter does not get out
	if (AMonsterSafeZone::IsPointSafe(this, Sound.Location))
	{
		return;
	}

	// 목소리는 마이크 음량으로 판단합니다. 일정 데시벨보다 작으면 가까워도 흘려듣고, 그 이상이면 반응합니다.
	// 음량을 모르는 목소리와 다른 소리는 들리는 거리로 크기를 봅니다
	if (Sound.Kind == EMonsterSoundKind::Voice && Sound.Decibels <= 0.0f)
	{
		if (Sound.Decibels < MinVoiceDecibels) return;
	}
	else if (Sound.Radius < QuietestHeardRadius)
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

	// a playing music box drowns out every noise made within its range, so nothing in there carries outside
	const USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>();
	if (Subsystem && Subsystem->IsPointCalmed(Sound.Location))
	{
		return;
	}

	bHasGoal = true;
	GoalInstigator = Sound.Instigator;
	LastHeardTime = GetWorld()->GetTimeSeconds();

	GoalLocation = Sound.Location;
	ProjectToNav(GoalLocation);
}

void ASoundSeekerMonster::DazeFor(float Seconds)
{
	if (HasAuthority()) DazedUntil = GetWorld()->GetTimeSeconds() + Seconds;
}

bool ASoundSeekerMonster::IsCalmed() const
{
	if (GetWorld()->GetTimeSeconds() < DazedUntil) return true;
	const USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>();

	return Subsystem && Subsystem->IsPointCalmed(GetActorLocation());
}

void ASoundSeekerMonster::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ASoundSeekerMonster, Perch);
	DOREPLIFETIME(ASoundSeekerMonster, PerchPoint);
	DOREPLIFETIME(ASoundSeekerMonster, PerchNormal);
	DOREPLIFETIME(ASoundSeekerMonster, SurfacePath);
	DOREPLIFETIME(ASoundSeekerMonster, SurfacePathId);
}

void ASoundSeekerMonster::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// 죽은 몸은 쓰러진 채로 아무것도 하지 않습니다
	if (IsDead()) return;

	UpdateGrabSounds();
	UpdateIdleAndLandSounds();

	// every machine eases the body onto and off the surface by itself, from the replicated phase
	const bool bUp = Perch == ESoundSeekerPerch::Climbing || Perch == ESoundSeekerPerch::Perched;
	const float Time = GetPerchTime(Perch);
	PerchAlpha = FMath::FInterpConstantTo(PerchAlpha, bUp ? 1.0f : 0.0f, DeltaTime, 1.0f / FMath::Max(Time, KINDA_SMALL_NUMBER));

	if (Perch != ESoundSeekerPerch::None)
	{
		ShownPerch = Perch;
	}

	// over walls and roofs the body follows the replicated path; everything else is the perch's
	if (Perch == ESoundSeekerPerch::Crossing || Perch == ESoundSeekerPerch::Roof)
	{
		UpdateSurfacePose();
	}
	else
	{
		UpdatePerchPose();
	}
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
	case ESoundSeekerPerch::Crossing:
		OutPlayRate = CrossAnimationRate;
		return WalkAnimation;
	case ESoundSeekerPerch::Roof:
		OutPlayRate = 1.0f;
		return IdleAnimation;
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

			// one with its own place in a nest always goes back to it
			if (bHasNestPerch)
			{
				PerchPoint = NestPerchPoint;
				PerchNormal = NestPerchNormal;
				PerchBase = NestPerchBase;
				bGoingToPerch = true;
				return true;
			}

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
		else if (bHold || bHasNestPerch)
		{
			// calmed, or at home in its nest: stays up there until it hears something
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

	case ESoundSeekerPerch::Crossing:
	case ESoundSeekerPerch::Roof:
		// TickSurface looks after these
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

void ASoundSeekerMonster::OnRep_SurfacePathId()
{
	SurfaceStartTime = GetWorld()->GetTimeSeconds();
}

void ASoundSeekerMonster::StartSurfacePath(const TArray<FSoundSeekerSurfaceStep>& Path, bool bToRoof)
{
	StopMove();
	SurfacePath = Path;
	bSurfaceToRoof = bToRoof;
	++SurfacePathId;
	OnRep_SurfacePathId();
	SetPerch(ESoundSeekerPerch::Crossing, 0.0f);
}

float ASoundSeekerMonster::GetSurfaceLength() const
{
	float Length = 0.0f;
	for (int32 Index = 1; Index < SurfacePath.Num(); ++Index)
	{
		Length += FVector::Dist(SurfacePath[Index - 1].Point, SurfacePath[Index].Point);
	}
	return Length;
}

float ASoundSeekerMonster::GetSurfaceDistance() const
{
	if (Perch == ESoundSeekerPerch::Roof)
	{
		return GetSurfaceLength();
	}
	return FMath::Min((GetWorld()->GetTimeSeconds() - SurfaceStartTime) * ClimbSpeed, GetSurfaceLength());
}

void ASoundSeekerMonster::GetSurfaceAt(float Distance, FVector& OutPoint, FVector& OutNormal, FVector& OutForward) const
{
	OutPoint = SurfacePath.Num() > 0 ? FVector(SurfacePath[0].Point) : GetActorLocation();
	OutNormal = FVector::UpVector;
	OutForward = GetActorForwardVector();
	if (SurfacePath.Num() < 2)
	{
		return;
	}

	// the point and normal: along the segment the distance falls on, the normal turning from one end's to the other's
	auto At = [&](float D, FVector& Point, FVector& Normal)
	{
		D = FMath::Clamp(D, 0.0f, TNumericLimits<float>::Max());
		for (int32 Index = 1; Index < SurfacePath.Num(); ++Index)
		{
			const FVector A = SurfacePath[Index - 1].Point;
			const FVector B = SurfacePath[Index].Point;
			const float Length = FVector::Dist(A, B);
			if (D <= Length || Index == SurfacePath.Num() - 1)
			{
				const float T = Length > KINDA_SMALL_NUMBER ? FMath::Clamp(D / Length, 0.0f, 1.0f) : 1.0f;
				Point = FMath::Lerp(A, B, T);
				Normal = FMath::Lerp(FVector(SurfacePath[Index - 1].Normal), FVector(SurfacePath[Index].Normal), FMath::SmoothStep(0.0f, 1.0f, T)).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
				return;
			}
			D -= Length;
		}
	};

	At(Distance, OutPoint, OutNormal);

	// the heading from a little behind to a little ahead, so corners are rounded rather than snapped round
	FVector Behind, Ahead, Unused;
	At(Distance - 30.0f, Behind, Unused);
	At(Distance + 30.0f, Ahead, Unused);
	const FVector Heading = Ahead - Behind;
	const FVector Along = (Heading - OutNormal * FVector::DotProduct(Heading, OutNormal)).GetSafeNormal();
	if (!Along.IsNearlyZero())
	{
		OutForward = Along;
	}
}

void ASoundSeekerMonster::UpdateSurfacePose()
{
	if (SurfacePath.Num() < 2)
	{
		return;
	}

	FVector Point, Normal, Forward;
	GetSurfaceAt(GetSurfaceDistance(), Point, Normal, Forward);

	// belly on the surface, front (-Y) along the way it goes
	const FTransform MeshRelative(GetBaseRotationOffset(), GetBaseTranslationOffset(), GetMesh()->GetRelativeScale3D());
	const FQuat Rotation = FRotationMatrix::MakeFromYZ(-Forward, Normal).ToQuat();
	const FTransform MeshWorld(Rotation, Point, (MeshRelative * GetCapsuleComponent()->GetComponentTransform()).GetScale3D());
	PerchPivot->SetWorldTransform(MeshRelative.Inverse() * MeshWorld);
}

bool ASoundSeekerMonster::TickSurface(float Now)
{
	if (Perch == ESoundSeekerPerch::Crossing)
	{
		if (GetSurfaceDistance() < GetSurfaceLength() - KINDA_SMALL_NUMBER)
		{
			return true;
		}

		// up on the roof now, listening
		if (bSurfaceToRoof)
		{
			SetPerch(ESoundSeekerPerch::Roof, 0.0f);
			NextRoofMoveTime = Now + FMath::FRandRange(1.0f, 2.0f);
			return true;
		}

		// back on the ground where the path ends: the capsule goes there, facing the way we came down
		FVector Point, Normal, Forward;
		GetSurfaceAt(GetSurfaceLength(), Point, Normal, Forward);
		SetActorLocation(Point + FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), false, nullptr, ETeleportType::TeleportPhysics);
		const FVector Flat = Forward.GetSafeNormal2D();
		if (!Flat.IsNearlyZero())
		{
			SetActorRotation(FRotator(0.0f, Flat.Rotation().Yaw, 0.0f));
		}
		SetPerch(ESoundSeekerPerch::None, 0.0f);
		NextClimbCheckTime = Now + 1.5f;
		return false;
	}

	if (Perch != ESoundSeekerPerch::Roof || SurfacePath.Num() == 0)
	{
		return false;
	}

	const FVector Here = SurfacePath.Last().Point;
	const bool bQuiet = Now - LastHeardTime > RoofGiveUpTime;
	const bool bOutside = bHasGoal && !IsUnderRoof(GoalLocation);

	// nothing heard from inside for too long, or the noise is outside now: back down the way we came
	if (!bHasGoal || bQuiet || bOutside)
	{
		if (bQuiet)
		{
			bHasGoal = false;
			ClearDebugTarget();
			SetState(EMonsterState::Wander);
		}

		TArray<FSoundSeekerSurfaceStep> Down;
		if (RoofWayUp.Num() > 0)
		{
			BuildRoofPath(Here, RoofWayUp.Last().Point, Down);
			for (int32 Index = RoofWayUp.Num() - 1; Index >= 0; --Index)
			{
				Down.Add(RoofWayUp[Index]);
			}
		}
		if (Down.Num() < 2)
		{
			Down = { SurfacePath.Last(), SurfacePath[0] };
		}
		StartSurfacePath(Down, false);
		return true;
	}

	SetState(EMonsterState::Chase);

	// prowl about above the noise, going straight over to it when it moves
	if (Now >= NextRoofMoveTime)
	{
		FVector Target = GoalLocation;
		if (FVector::Dist2D(Here, GoalLocation) < 150.0f)
		{
			const float Angle = FMath::FRandRange(0.0f, UE_TWO_PI);
			Target += FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * FMath::FRandRange(RoofProwlRadius * 0.4f, RoofProwlRadius);
		}
		NextRoofMoveTime = Now + FMath::FRandRange(1.2f, 2.5f);

		TArray<FSoundSeekerSurfaceStep> Path;
		if (BuildRoofPath(Here, Target, Path) && Path.Num() > 1)
		{
			StartSurfacePath(Path, true);
		}
	}
	return true;
}

bool ASoundSeekerMonster::IsUnderRoof(const FVector& Point) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SoundSeekerRoof), true, this);
	const FVector From = Point + FVector(0.0f, 0.0f, 60.0f);
	FHitResult Hit;
	return GetWorld()->LineTraceSingleByObjectType(Hit, From, From + FVector(0.0f, 0.0f, IndoorCheckHeight), FCollisionObjectQueryParams(ECC_WorldStatic), Params);
}

bool ASoundSeekerMonster::NeedsToClimb(const FVector& Goal) const
{
	const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), GetActorLocation(), Goal, const_cast<ASoundSeekerMonster*>(this));
	if (!Path || !Path->IsValid() || Path->IsPartial())
	{
		return true;
	}
	return Path->GetPathLength() > FVector::Dist2D(GetActorLocation(), Goal) * ClimbDetourRatio + 200.0f;
}

bool ASoundSeekerMonster::BuildRoofPath(const FVector& From, const FVector& To, TArray<FSoundSeekerSurfaceStep>& OutPath) const
{
	OutPath.Reset();
	UWorld* World = GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SoundSeekerRoofPath), true, this);
	const FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	const float FloorZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	FSoundSeekerSurfaceStep Start;
	Start.Point = From;
	Start.Normal = FVector::UpVector;
	OutPath.Add(Start);

	// straight across in steps, each dropped onto the roof from above. It stops where the roof ends
	const FVector Flat(To.X - From.X, To.Y - From.Y, 0.0f);
	const int32 Steps = FMath::FloorToInt(Flat.Size() / ClimbStep);
	for (int32 Step = 1; Step <= Steps; ++Step)
	{
		const FVector At = From + Flat * (float(Step) / Steps);
		FHitResult Hit;
		if (!World->LineTraceSingleByObjectType(Hit, FVector(At.X, At.Y, From.Z + 250.0f), FVector(At.X, At.Y, FloorZ - 50.0f), Objects, Params)
			|| Hit.ImpactPoint.Z < FloorZ + 100.0f)
		{
			break;
		}
		FSoundSeekerSurfaceStep Point;
		Point.Normal = Hit.ImpactNormal;
		Point.Point = Hit.ImpactPoint + Hit.ImpactNormal * PerchSurfaceGap;
		OutPath.Add(Point);
	}
	return OutPath.Num() > 1;
}

bool ASoundSeekerMonster::BuildClimbPath(const FVector& Goal, bool bStopAboveGoal, float YawOffset, TArray<FSoundSeekerSurfaceStep>& OutPath, int32& OutWayUp) const
{
	OutPath.Reset();
	OutWayUp = 0;
	UWorld* World = GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SoundSeekerClimb), true, this);
	const FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	const FVector Origin = GetActorLocation();
	const float FloorZ = Origin.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	const FVector Look = (Goal - Origin).GetSafeNormal2D().RotateAngleAxis(YawOffset, FVector::UpVector);
	if (Look.IsNearlyZero())
	{
		return false;
	}

	auto Add = [&](const FVector& Point, const FVector& Normal)
	{
		FSoundSeekerSurfaceStep Step;
		Step.Normal = Normal;
		Step.Point = Point + Normal * PerchSurfaceGap;
		OutPath.Add(Step);
	};

	// a steep face close ahead, low down
	FHitResult Hit;
	const FVector Low(Origin.X, Origin.Y, FloorZ + 60.0f);
	if (!World->LineTraceSingleByObjectType(Hit, Low, Low + Look * ClimbCheckDistance, Objects, Params) || FMath::Abs(Hit.ImpactNormal.Z) > 0.5f)
	{
		return false;
	}
	const FVector Out = FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.0f).GetSafeNormal();
	const FVector Wall = Hit.ImpactPoint;
	if (Out.IsNearlyZero())
	{
		return false;
	}

	// wide, not a tree trunk: the face carries on to both sides
	const FVector Side(-Out.Y, Out.X, 0.0f);
	for (const float Sign : { -1.0f, 1.0f })
	{
		const FVector Beside = Wall + Side * (Sign * ClimbMinWidth * 0.5f);
		FHitResult Edge;
		if (!World->LineTraceSingleByObjectType(Edge, Beside + Out * 80.0f, Beside - Out * 80.0f, Objects, Params)
			|| FMath::Abs(FVector::DotProduct(Edge.ImpactPoint - Wall, Out)) > 60.0f)
		{
			return false;
		}
	}

	// over the top, square to the face: each step dropped onto it from above anything we'd climb
	const FVector Across = -Out;
	const float Above = FloorZ + ClimbOverMaxHeight + 150.0f;
	TArray<FHitResult> Top;
	FVector FarGround = FVector::ZeroVector;
	bool bFarSide = false;
	for (float Along = 15.0f; Along <= ClimbMaxAcross; Along += ClimbStep)
	{
		const FVector At = Wall + Across * Along;
		FHitResult Down;
		if (!World->LineTraceSingleByObjectType(Down, FVector(At.X, At.Y, Above), FVector(At.X, At.Y, FloorZ - 100.0f), Objects, Params))
		{
			return false;
		}
		if (Down.ImpactPoint.Z > FloorZ + ClimbOverMaxHeight)
		{
			// too tall to climb
			return false;
		}
		if (Down.ImpactPoint.Z <= FloorZ + 100.0f)
		{
			FarGround = Down.ImpactPoint;
			bFarSide = true;
			break;
		}
		Top.Add(Down);

		// up on a roof above the noise: far enough
		if (bStopAboveGoal && FVector::DotProduct(At - Goal, Across) >= 0.0f)
		{
			break;
		}
	}
	if (Top.Num() == 0 || (!bStopAboveGoal && !bFarSide))
	{
		return false;
	}

	// from where we stand to the foot of the face, up it, and onto the top
	Add(FVector(Origin.X, Origin.Y, FloorZ), FVector::UpVector);
	Add(FVector(Wall.X, Wall.Y, FloorZ) + Out * 40.0f, FVector::UpVector);
	Add(FVector(Wall.X, Wall.Y, FloorZ + 15.0f), Out);
	Add(FVector(Wall.X, Wall.Y, Top[0].ImpactPoint.Z - 25.0f), Out);
	// the way up ends at the first point on top
	OutWayUp = OutPath.Num() + 1;
	for (const FHitResult& Step : Top)
	{
		Add(Step.ImpactPoint, Step.ImpactNormal);
	}

	if (bStopAboveGoal)
	{
		return true;
	}

	// down the far face, found by looking back at it from the ground beyond, and on to somewhere to stand
	const FVector LastTop = Top.Last().ImpactPoint;
	FVector FarWall = FVector(LastTop.X, LastTop.Y, FarGround.Z) + Across * 10.0f;
	FVector FarOut = Across;
	FHitResult Back;
	const FVector Beyond(FarGround.X, FarGround.Y, FarGround.Z + 60.0f);
	if (World->LineTraceSingleByObjectType(Back, Beyond, Beyond - Across * (ClimbStep * 2.0f), Objects, Params) && FMath::Abs(Back.ImpactNormal.Z) < 0.5f)
	{
		FarWall = Back.ImpactPoint;
		FarOut = FVector(Back.ImpactNormal.X, Back.ImpactNormal.Y, 0.0f).GetSafeNormal(UE_SMALL_NUMBER, Across);
	}
	FVector Landing = FVector(FarWall.X, FarWall.Y, FarGround.Z) + FarOut * 60.0f;
	FVector OnNav = Landing;
	if (!ProjectToNav(OnNav, FVector(150.0f, 150.0f, 200.0f)) || FVector::Dist2D(OnNav, Landing) > 150.0f)
	{
		return false;
	}

	Add(FVector(FarWall.X, FarWall.Y, LastTop.Z - 25.0f), FarOut);
	Add(FVector(FarWall.X, FarWall.Y, FarGround.Z + 15.0f), FarOut);
	Add(FVector(OnNav.X, OnNav.Y, FarGround.Z), FVector::UpVector);
	return true;
}

FVector ASoundSeekerMonster::GetExecuteLookTarget() const
{
	// the caught player stares into the flesh and the ears, then, pressed against it, straight ahead into the hands crowding over the face
	const FVector Flesh = GetMesh()->GetSocketLocation(TEXT("body_018")) + FVector(0.0f, 0.0f, 40.0f);
	const APawn* Victim = ExecuteVictim;
	if (!Victim)
	{
		return Flesh;
	}
	const float Down = FMath::DegreesToRadians(FaceLookDown);
	const FVector Ahead = Victim->GetPawnViewLocation()
		+ (Victim->GetActorForwardVector().GetSafeNormal2D() * FMath::Cos(Down) - FVector::UpVector * FMath::Sin(Down)) * 150.0f;
	return FMath::Lerp(Flesh, Ahead, FMath::SmoothStep(float(WrapPullTime.X), FaceCoverStart, GetExecuteTime()));
}

bool ASoundSeekerMonster::ShouldBlackOutVictim(const FVector& Eyes) const
{
	// dark the moment the last hand closes over the face
	return GetExecuteTime() >= GetFaceCoveredTime();
}

float ASoundSeekerMonster::GetVictimHurtFlash() const
{
	// each hand digging in floods the edges with blood, easing off to a little more than before
	const float Time = GetExecuteTime();
	float Blood = 0.0f;
	int32 Held = 0;
	for (int32 Index = 0; Index < WrapTimes.Num(); ++Index)
	{
		const float Grip = WrapTimes[Index] + WrapReachTime * 0.8f;
		if (Time < Grip)
		{
			continue;
		}
		++Held;
		Blood = FMath::Max(Blood, GrabBloodPulse * FMath::Exp(-(Time - Grip) / FMath::Max(GrabBloodEase, 0.01f)));
	}
	return FMath::Clamp(Blood + GrabBloodPerHand * Held, 0.0f, 1.0f);
}

float ASoundSeekerMonster::GetFaceCoveredTime() const
{
	return FaceCoverStart + FaceCoverStagger * FMath::Max(WrapHands.Num() - 1, 0) + FaceCoverTime * 0.8f;
}

void ASoundSeekerMonster::UpdateExecutionHold()
{
	ADimhallowCharacter* Victim = Cast<ADimhallowCharacter>(ExecuteVictim);
	if (!Victim)
	{
		return;
	}

	// every machine places the player by the same timetable, from where the spider stands and faces
	if (WrapPlannedStart != ExecuteStartTime)
	{
		WrapPlannedStart = ExecuteStartTime;
		const FVector Facing = GetActorForwardVector().GetSafeNormal2D();
		WrapGrabLocation = GetActorLocation() + Facing * ExecuteHoldDistance;
		WrapGrabLocation.Z = Victim->GetActorLocation().Z;
		WrapGrabYaw = (-Facing).Rotation().Yaw;
	}

	// pulled in against the flesh and lifted a little off the ground
	const float Time = GetExecuteTime();
	const float Pull = FMath::SmoothStep(float(WrapPullTime.X), float(WrapPullTime.Y), Time);
	const FVector Facing = GetActorForwardVector().GetSafeNormal2D();
	FVector Held = GetActorLocation() + Facing * WrapHoldDistance;
	Held.Z = WrapGrabLocation.Z + WrapLift;
	Victim->SetActorLocationAndRotation(FMath::Lerp(WrapGrabLocation, Held, Pull), FRotator(0.0f, WrapGrabYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
}

void ASoundSeekerMonster::ApplyExecutionPose(TArray<FTransform>& Pose)
{
	const ADimhallowCharacter* Victim = Cast<ADimhallowCharacter>(ExecuteVictim);
	USkeletalMeshComponent* Body = GetMesh();
	const int32 Root = Body->GetBoneIndex(TEXT("body_018"));
	if (!Victim || !Pose.IsValidIndex(Root))
	{
		return;
	}

	const float Time = GetExecuteTime();
	const FTransform Component = Body->GetComponentTransform();

	// the front of the body rears up as it pounces, then leans in over the player once they are pulled close.
	// Only the body turns; the legs stay where they are. The body faces -Y, so turning about +X lowers the front and lifts the back
	const float Rear = FMath::SmoothStep(0.0f, WrapRearTime, Time) * (1.0f - FMath::SmoothStep(float(WrapPullTime.X), float(WrapPullTime.Y), Time));
	const float Lean = FMath::SmoothStep(float(WrapPullTime.X), float(WrapPullTime.Y), Time);
	const float Pitch = -WrapRearAngle * Rear + WrapLeanAngle * Lean;
	Pose[Root].SetRotation((FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Pitch)) * Pose[Root].GetRotation()).GetNormalized());

	// as the hands go for the face the body rises up on its back legs, front tipped up, carrying the other arms with it.
	// The back legs stay planted. The body faces -Y, so turning about -X lifts the front
	const float Rise = FMath::SmoothStep(FaceCoverStart - 0.3f, FaceCoverStart + 0.3f, Time);
	if (Rise > KINDA_SMALL_NUMBER)
	{
		const FReferenceSkeleton& RiseSkeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
		const float Scale = FMath::Max(Body->GetComponentScale().Z, KINDA_SMALL_NUMBER);
		const FVector Pivot = Pose[Root].GetLocation();
		const FQuat Tip(FVector::XAxisVector, -FMath::DegreesToRadians(FaceRisePitch * Rise));
		const FVector Lift(0.0f, 0.0f, FaceRiseHeight * Rise / Scale);
		TArray<int32> Anchors;
		for (const FName& Name : FaceRiseAnchors)
		{
			Anchors.Add(Body->GetBoneIndex(Name));
		}
		for (int32 Bone = Root; Bone < Pose.Num(); ++Bone)
		{
			// the body and everything on it, apart from the anchored legs
			bool bOnBody = Bone == Root;
			bool bAnchored = false;
			for (int32 Up = Bone; Up != INDEX_NONE && !bOnBody; Up = RiseSkeleton.GetParentIndex(Up))
			{
				bAnchored |= Anchors.Contains(Up);
				bOnBody |= RiseSkeleton.GetParentIndex(Up) == Root;
			}
			if (!bOnBody || bAnchored)
			{
				continue;
			}
			Pose[Bone].SetLocation(Pivot + Lift + Tip.RotateVector(Pose[Bone].GetLocation() - Pivot));
			Pose[Bone].SetRotation((Tip * Pose[Bone].GetRotation()).GetNormalized());
		}
	}

	// the hands take hold one after another, each resting on the outside of the bone it grabs. Then one after another
	// they let go and crowd in front of the face, round the edges first and closing in on the middle, nearer each time
	const USkeletalMeshComponent* VictimBody = Victim->GetMesh();
	const FVector Middle = Component.GetLocation();
	// the hands gather in front of where the player actually sees from: the first person camera on their own machine
	const UCameraComponent* Camera = Victim->GetFirstPersonCameraComponent();
	const FVector Eyes = Camera ? Camera->GetComponentLocation() : Victim->GetPawnViewLocation();
	const FVector Ahead = Victim->GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Ahead).GetSafeNormal();
	const int32 Count = FMath::Min3(WrapHands.Num(), WrapTargets.Num(), WrapTimes.Num());
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Grab = FMath::SmoothStep(WrapTimes[Index], WrapTimes[Index] + WrapReachTime, Time);
		const float FaceStart = FaceCoverStart + FaceCoverStagger * Index;
		const float Face = FMath::SmoothStep(FaceStart, FaceStart + FaceCoverTime, Time);
		if (Grab <= KINDA_SMALL_NUMBER && Face <= KINDA_SMALL_NUMBER)
		{
			continue;
		}

		const int32 Wrist = Body->GetBoneIndex(WrapHands[Index]);
		const float Side = Pose.IsValidIndex(Wrist) && Pose[Wrist].GetLocation().X < 0.0f ? -1.0f : 1.0f;

		// the hold: each arm keeps to its own side, an arm on the body's +X side grabbing the side of the bone towards there
		const FVector Bone = VictimBody && VictimBody->GetBoneIndex(WrapTargets[Index]) != INDEX_NONE
			? VictimBody->GetSocketLocation(WrapTargets[Index]) : Victim->GetActorLocation();
		const FVector SideWay = Component.TransformVectorNoScale(FVector(Side, 0.0f, 0.0f));
		const FVector Hold = Bone + (Middle - Bone).GetSafeNormal2D() * WrapHandOffset + SideWay * WrapSideOffset;

		// the place over the face: its own patch of the screen, the corners first, each hand nearer the eyes than the one before.
		// The view looks a little down, so the patches are laid out across and up the view itself
		const float Order = Count > 1 ? float(Index) / float(Count - 1) : 1.0f;
		// each arm takes a patch on the side of the screen it comes in from, so no two arms cross over in front of the eyes
		FVector2D Slot = FaceCoverSlots.IsValidIndex(Index) ? FaceCoverSlots[Index] : FVector2D::ZeroVector;
		Slot.X = FMath::Abs(Slot.X) * (FVector::DotProduct(SideWay, Right) >= 0.0f ? 1.0f : -1.0f);
		const float Down = FMath::DegreesToRadians(FaceLookDown);
		const FVector ViewAhead = Ahead * FMath::Cos(Down) - FVector::UpVector * FMath::Sin(Down);
		const FVector ViewUp = Ahead * FMath::Sin(Down) + FVector::UpVector * FMath::Cos(Down);
		const float Reach = FaceCoverDepths.IsValidIndex(Index) ? FaceCoverDepths[Index] : FMath::Lerp(float(FaceCoverDistance.X), float(FaceCoverDistance.Y), Order);
		// at a 90 degree view a point this far ahead sees this far to either side, and a little over half that up and down
		const FVector Over = Eyes + ViewAhead * Reach + Right * (Slot.X * Reach) + ViewUp * (Slot.Y * Reach * 0.56f);

		ReachArm(Pose, WrapHands[Index], Component.InverseTransformPosition(FMath::Lerp(Hold, Over, Face)), FMath::Max(Grab, Face));

		// over the face the hand spreads flat across it, fingers up and out from the middle
		int32 Tip = INDEX_NONE;
		for (int32 Bone2 = Wrist + 1; Wrist != INDEX_NONE && Bone2 < Skeleton.GetNum(); ++Bone2)
		{
			if (Skeleton.GetParentIndex(Bone2) == Wrist)
			{
				Tip = Bone2;
				break;
			}
		}
		if (Face > KINDA_SMALL_NUMBER && Pose.IsValidIndex(Wrist) && Pose.IsValidIndex(Tip) && WrapPalmNormals.IsValidIndex(Index))
		{
			// the hand as it is now: fingers along wrist to tip, palm from its measured normal
			const FQuat WristNow = Pose[Wrist].GetRotation();
			const FVector Finger = (Pose[Tip].GetLocation() - Pose[Wrist].GetLocation()).GetSafeNormal();
			FVector Palm = WristNow.RotateVector(WrapPalmNormals[Index]);
			Palm = (Palm - Finger * FVector::DotProduct(Palm, Finger)).GetSafeNormal();

			// as wanted: fingers up and out from the middle of the view, the palm (or the back of the hand, whichever is nearer) flat to the eyes
			const FVector Out = Right * Slot.X + ViewUp * Slot.Y;
			// fingers up, leaned over by the hand's own tilt towards its side of the screen, so no two hands stand the same way
			const float SideSign = Slot.X > KINDA_SMALL_NUMBER ? 1.0f : Slot.X < -KINDA_SMALL_NUMBER ? -1.0f : (Index % 2 == 0 ? 1.0f : -1.0f);
			const float Tilt = FaceCoverTilts.IsValidIndex(Index) ? FaceCoverTilts[Index] : 0.0f;
			const FVector Leaned = FQuat(ViewAhead, FMath::DegreesToRadians(Tilt * SideSign)).RotateVector((ViewUp + Out * 0.3f).GetSafeNormal());
			const FVector WantedFinger = Component.InverseTransformVectorNoScale(Leaned);
			FVector WantedPalm = Component.InverseTransformVectorNoScale(-ViewAhead);
			WantedPalm = (WantedPalm - WantedFinger * FVector::DotProduct(WantedPalm, WantedFinger)).GetSafeNormal();
			if (FVector::DotProduct(Palm, WantedPalm) < 0.0f)
			{
				WantedPalm = -WantedPalm;
			}

			if (!Finger.IsNearlyZero() && !Palm.IsNearlyZero() && !WantedPalm.IsNearlyZero())
			{
				const FQuat From = FRotationMatrix::MakeFromXY(Finger, Palm).ToQuat();
				const FQuat To = FRotationMatrix::MakeFromXY(WantedFinger, WantedPalm).ToQuat();
				TurnPoseBone(Skeleton, Pose, Wrist, FQuat::Slerp(FQuat::Identity, (To * From.Inverse()).GetNormalized(), Face));
			}
		}
	}
}

void ASoundSeekerMonster::UpdateIdleAndLandSounds()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// a thud as it lands from a drop off a wall or a roof
	if (SoundPerch == ESoundSeekerPerch::Dropping && Perch != ESoundSeekerPerch::Dropping)
	{
		PlayMonsterSound(LandSound, MoveSoundRadius, 1.0f, NAME_None, 0.05f);
	}
	SoundPerch = Perch;

	// mutters now and then while roaming the ground, never while hunting or killing
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bRoaming = Perch == ESoundSeekerPerch::None && !ExecuteVictim && (GetState() == EMonsterState::Wander || GetState() == EMonsterState::Linger);
	if (!bRoaming || IdleSounds.Num() == 0)
	{
		NextIdleSoundTime = FMath::Max(NextIdleSoundTime, Now + IdleSoundInterval.X * 0.5f);
		return;
	}
	if (Now >= NextIdleSoundTime)
	{
		NextIdleSoundTime = Now + FMath::FRandRange(IdleSoundInterval.X, IdleSoundInterval.Y);
		PlayMonsterSound(IdleSounds[FMath::RandRange(0, IdleSounds.Num() - 1)], IdleSoundRadius, IdleSoundVolume, NAME_None, 0.06f);
	}
}

void ASoundSeekerMonster::UpdateGrabSounds()
{
	if (!ExecuteVictim || GrabSounds.Num() == 0 || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// a new execution starts the hands over
	if (GrabSoundsExecuteStart != ExecuteStartTime)
	{
		GrabSoundsExecuteStart = ExecuteStartTime;
		GrabSoundsPlayed = 0;
	}

	// each hand squelches where it lands, the moment it takes hold, the same time as its flash of blood
	const float Time = GetExecuteTime();
	while (GrabSoundsPlayed < FMath::Min(WrapTimes.Num(), WrapHands.Num()) && Time >= WrapTimes[GrabSoundsPlayed] + WrapReachTime * 0.8f)
	{
		USoundBase* Sound = GrabSounds[FMath::RandRange(0, GrabSounds.Num() - 1)];
		const FVector Where = GetMesh()->GetSocketLocation(WrapHands[GrabSoundsPlayed]);
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(GrabSoundRadius);
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Where, FRotator::ZeroRotator, GrabSoundVolume, FMath::FRandRange(0.85f, 1.15f), 0.0f, Attenuation);
		++GrabSoundsPlayed;
	}
}

void ASoundSeekerMonster::ApplyDeathCurl(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	const float Time = GetWorld()->GetTimeSeconds() - DeathStartTime;
	// 처음 0.3초 사이에 확 오그라들고, 그동안 떨림은 점점 잦아듭니다
	const float Curl = FMath::SmoothStep(0.0f, FMath::Max(DeathThrashTime * 0.35f, 0.05f), Time);
	const float Shudder = DeathShudderAngle * (1.0f - FMath::Clamp(Time / FMath::Max(DeathThrashTime, 0.05f), 0.0f, 1.0f));
	// 포즈는 메시 자기 공간이고 몸 바닥이 Z = 0입니다. 팔 끝이 위·안쪽으로 접히는 방향으로 굽힙니다
	const FVector Up = FVector::UpVector;
	// 여러 팔이 함께 매달린 뼈(몸통)는 굽히지 않습니다. 굽히면 몸 전체가 뒤집힙니다
	TMap<int32, int32> Shared;
	for (const FName& Name : HandBones)
		for (int32 Bone = Skeleton.FindBoneIndex(Name); Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone)) ++Shared.FindOrAdd(Bone);
	// 팔이 접혀 몸을 받치지 못하니 몸통이 바닥으로 내려앉습니다. 모든 팔이 매달린 가장 아래 뼈를 내립니다
	int32 Torso = INDEX_NONE;
	for (int32 Bone = Skeleton.FindBoneIndex(HandBones[0]); Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone))
		if (Shared.FindRef(Bone) >= HandBones.Num()) { Torso = Bone; break; }
	if (Pose.IsValidIndex(Torso))
	{
		const FTransform Before = Pose[Torso];
		const float Height = Before.GetLocation().Z;
		Pose[Torso].SetLocation(Before.GetLocation() - FVector(0.0f, 0.0f, Height * DeathDropShare * Curl * Curl));
		CarryPoseChildren(Skeleton, Pose, Torso, Before);
	}
	for (int32 Arm = 0; Arm < HandBones.Num(); ++Arm)
	{
		const int32 Wrist = Skeleton.FindBoneIndex(HandBones[Arm]);
		if (Wrist == INDEX_NONE || !Pose.IsValidIndex(Wrist)) continue;
		TArray<int32, TInlineAllocator<6>> Chain;
		for (int32 Bone = Wrist; Bone != INDEX_NONE && Chain.Num() < DeathCurlJoints && Shared.FindRef(Bone) < 2; Bone = Skeleton.GetParentIndex(Bone)) Chain.Insert(Bone, 0);
		if (Chain.Num() < 2) continue;
		const FVector Out = (Pose[Wrist].GetLocation() - Pose[Chain[0]].GetLocation()).GetSafeNormal2D();
		if (Out.IsNearlyZero()) continue;
		const FVector Axis = FVector::CrossProduct(Up, Out).GetSafeNormal();
		// 팔마다 떨림 박자를 엇갈려 제각각 경련하듯 보이게 합니다
		const float Twitch = Shudder * FMath::Sin(Time * 38.0f + Arm * 1.7f);
		for (int32 Joint = 0; Joint < Chain.Num(); ++Joint)
		{
			const int32 Bone = Chain[Joint];
			const float Angle = -(DeathCurlAngle * Curl + Twitch);
			const FQuat Bend(Axis, FMath::DegreesToRadians(Angle));
			const FTransform Before = Pose[Bone];
			Pose[Bone].SetRotation(Bend * Before.GetRotation());
			CarryPoseChildren(Skeleton, Pose, Bone, Before);
		}
	}
}
