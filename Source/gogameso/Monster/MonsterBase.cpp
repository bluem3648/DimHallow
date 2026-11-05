#include "Monster/MonsterBase.h"
#include "gogamesoCharacter.h"
#include "Match/RoundState.h"
#include "Monster/HealthComponent.h"
#include "Monster/LightSourceComponent.h"
#include "Monster/LightSourceSubsystem.h"
#include "AIController.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Animation/AnimSequence.h"
#include "TwoBoneIK.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "Engine/DamageEvents.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "DrawDebugHelpers.h"
#include "TimerManager.h"

namespace
{
	/** Moves every bone below Bone the same way Bone moved, from Before to where it is now in Pose */
	void CarryChildren(const FReferenceSkeleton& Skeleton, TArray<FTransform>& Pose, int32 Bone, const FTransform& Before)
	{
		const FTransform Move = Before.Inverse() * Pose[Bone];

		// parents always come before their children
		for (int32 Child = Bone + 1; Child < Pose.Num() && Child < Skeleton.GetNum(); ++Child)
		{
			for (int32 Parent = Skeleton.GetParentIndex(Child); Parent != INDEX_NONE; Parent = Skeleton.GetParentIndex(Parent))
			{
				if (Parent == Bone)
				{
					Pose[Child] = Pose[Child] * Move;
					break;
				}
			}
		}
	}

	/** Turns a bone about its own root and carries everything below it along */
	void TurnBone(const FReferenceSkeleton& Skeleton, TArray<FTransform>& Pose, int32 Bone, const FQuat& Turn)
	{
		const FTransform Before = Pose[Bone];
		Pose[Bone].SetRotation((Turn * Before.GetRotation()).GetNormalized());
		CarryChildren(Skeleton, Pose, Bone, Before);
	}

	/** Reference pose of a bone in component space */
	FTransform RefComponentTransform(const FReferenceSkeleton& Skeleton, int32 Bone)
	{
		FTransform Result = FTransform::Identity;

		for (; Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone))
		{
			Result = Result * Skeleton.GetRefBonePose()[Bone];
		}

		return Result;
	}
}

AMonsterBase::AMonsterBase()
{
	PrimaryActorTick.bCanEverTick = true;

	// let a plain AI controller drive placed and spawned monsters
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// turn towards the direction of travel
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 540.0f, 0.0f);

	BaseCapsuleRadius = GetCapsuleComponent()->GetUnscaledCapsuleRadius();
	BaseCapsuleHalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();

	// create the placeholder body, sized to fill the capsule
	PlaceholderMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderMesh"));
	PlaceholderMesh->SetupAttachment(GetCapsuleComponent());
	PlaceholderMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		PlaceholderMesh->SetStaticMesh(CylinderMesh.Object);

		const float Radius = GetCapsuleComponent()->GetUnscaledCapsuleRadius();
		const float HalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
		PlaceholderMesh->SetRelativeScale3D(FVector(Radius / 50.0f, Radius / 50.0f, HalfHeight / 50.0f));
	}
}

void AMonsterBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AMonsterBase, State);
	DOREPLIFETIME(AMonsterBase, AttackCount);
	DOREPLIFETIME(AMonsterBase, bHasDebugTarget);
	DOREPLIFETIME(AMonsterBase, DebugTargetLocation);
}

void AMonsterBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// grow the capsule with the body and keep the feet on its bottom
	const float HalfHeight = BaseCapsuleHalfHeight * BodyScale;
	GetCapsuleComponent()->SetCapsuleSize(BaseCapsuleRadius * BodyScale, HalfHeight);
	GetMesh()->SetRelativeScale3D(FVector(BodyScale));
	GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -HalfHeight));
	PlaceholderMesh->SetRelativeScale3D(FVector(BaseCapsuleRadius / 50.0f, BaseCapsuleRadius / 50.0f, BaseCapsuleHalfHeight / 50.0f) * BodyScale);

	PlaceholderMesh->SetVisibility(!HasAnimatedBody());
}

void AMonsterBase::BeginPlay()
{
	Super::BeginPlay();

	// every machine animates the body itself, driven by the replicated movement
	if (HasAnimatedBody())
	{
		PlayingAnimation = MoveAnimation;
		GetMesh()->PlayAnimation(MoveAnimation, true);
		GetMesh()->SetPlayRate(0.0f);

		MouthPoseHandle = GetMesh()->RegisterOnBoneTransformsFinalizedDelegate(
			FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &AMonsterBase::ApplyFacePose));
	}

	// AI only runs on the server
	if (HasAuthority())
	{
		GetCharacterMovement()->MaxWalkSpeed = WanderSpeed;

		GetWorld()->GetTimerManager().SetTimer(PerceptionTimer, this, &AMonsterBase::UpdateStateIfPlaying, PerceptionInterval, true);
	}
}

void AMonsterBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	GetMesh()->UnregisterOnBoneTransformsFinalizedDelegate(MouthPoseHandle);

	GetWorld()->GetTimerManager().ClearTimer(PerceptionTimer);
	GetWorld()->GetTimerManager().ClearTimer(AttackTimer);
}

void AMonsterBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdateMoveAnimation();

#if ENABLE_DRAW_DEBUG
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	FString TypeName = GetClass()->GetName();
	TypeName.RemoveFromEnd(TEXT("_C"));
	TypeName.RemoveFromEnd(TEXT("Monster"));

	if (!bShowDebug)
	{
		// just the monster type above the head
		if (bShowName)
		{
			DrawDebugString(GetWorld(), FVector(0.0f, 0.0f, HalfHeight + 40.0f), TypeName, this, FColor::White, 0.0f, true, 1.5f);
		}

		return;
	}

	FString Label;
	FColor Color = FColor::White;

	switch (State)
	{
	case EMonsterState::Wander:
		Label = TEXT("Wander");
		Color = FColor::Green;
		break;
	case EMonsterState::Chase:
		Label = TEXT("Chase");
		Color = FColor::Orange;
		break;
	case EMonsterState::Attack:
		Label = TEXT("Attack");
		Color = FColor::Red;
		break;
	case EMonsterState::Flee:
		Label = TEXT("Flee");
		Color = FColor::Cyan;
		break;
	case EMonsterState::Linger:
		Label = TEXT("Linger");
		Color = FColor::Yellow;
		break;
	case EMonsterState::Calm:
		Label = TEXT("Calm");
		Color = FColor::Blue;
		break;
	}

	const float Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();

	// monster type and state above the head, body colored by state
	DrawDebugString(GetWorld(), FVector(0.0f, 0.0f, HalfHeight + 40.0f), FString::Printf(TEXT("%s: %s"), *TypeName, *Label), this, Color, 0.0f, true, 1.5f);
	DrawDebugCapsule(GetWorld(), GetActorLocation(), HalfHeight, Radius, FQuat::Identity, Color, false, -1.0f, 0, 2.0f);

	// line to whatever we're going after
	if (bHasDebugTarget)
	{
		DrawDebugLine(GetWorld(), GetActorLocation(), DebugTargetLocation, FColor::Magenta, false, -1.0f, 0, 3.0f);
		DrawDebugSphere(GetWorld(), DebugTargetLocation, 25.0f, 8, FColor::Magenta, false, -1.0f, 0, 3.0f);
	}

	// sight cone
	const float ConeAngle = FMath::DegreesToRadians(SightHalfAngle);
	DrawDebugCone(GetWorld(), GetPawnViewLocation(), GetActorForwardVector(), SightRange, ConeAngle, ConeAngle, 12, Color, false, -1.0f, 0, 0.5f);
#endif
}

float AMonsterBase::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float ActualDamage = Super::TakeDamage(Damage, DamageEvent, EventInstigator, DamageCauser);

	// monsters never hurt each other
	if (HasAuthority() && Damage > 0.0f && !Cast<AMonsterBase>(DamageCauser))
	{
		OnHit(Damage, EventInstigator, DamageCauser);
	}

	return ActualDamage;
}

void AMonsterBase::SetState(EMonsterState NewState)
{
	if (State == NewState)
	{
		return;
	}

	State = NewState;

	// each state requests its own moves
	StopMove();

	bWanderMoving = false;
	NextWanderTime = 0.0f;
}

bool AMonsterBase::HasAnimatedBody() const
{
	return MoveAnimation && GetMesh()->GetSkeletalMeshAsset();
}

void AMonsterBase::UpdateMoveAnimation()
{
	if (!HasAnimatedBody())
	{
		return;
	}

	// stand idle when stopped, walk while wandering slowly, run while chasing or moving fast
	const float Speed = GetVelocity().Size2D();
	const bool bCalm = State != EMonsterState::Chase;
	const bool bIdle = IdleAnimation && bCalm && Speed < MoveAnimationMinSpeed;
	const bool bWalk = WalkAnimation && bCalm && Speed <= WalkMaxSpeed;
	bWalking = bIdle || bWalk;
	bIdling = bIdle;
	UAnimSequence* Wanted = bIdle ? IdleAnimation.Get() : bWalk ? WalkAnimation.Get() : MoveAnimation.Get();

	// the swing plays out on its own while attacking; walking and running take over again once the attack is done
	// the attack count can arrive a moment before the state does, so a freshly started swing counts even before the state catches up
	bPlayingAttack = AttackAnimation && PlayingAnimation == AttackAnimation
		&& (State == EMonsterState::Attack || GetWorld()->GetTimeSeconds() - AttackAnimationStartTime < 0.5f);

	if (bPlayingAttack)
	{
		bWalking = false;
		bIdling = false;
	}
	else if (PlayingAnimation != Wanted)
	{
		// the new animation fades in from wherever the old one left the body
		BlendFromPose = LastAnimatedPose;
		BlendStartTime = GetWorld()->GetTimeSeconds();

		PlayingAnimation = Wanted;
		GetMesh()->PlayAnimation(Wanted, true);
	}

	// look sharply from one spot to the next while calm, and straight ahead while chasing
	const float LookNow = GetWorld()->GetTimeSeconds();

	if (!bWalking)
	{
		LookAroundTarget = FVector2D::ZeroVector;
	}
	else if (LookNow >= NextLookAroundTime)
	{
		const float Scale = bIdle ? 1.0f : LookAroundWalkScale;
		LookAroundTarget = FVector2D(FMath::FRandRange(-LookAroundAngle, LookAroundAngle), FMath::FRandRange(-LookAroundPitch, LookAroundPitch)) * Scale;
		NextLookAroundTime = LookNow + FMath::FRandRange(LookAroundIntervalMin, LookAroundIntervalMax);
	}

	LookAround = FMath::Vector2DInterpTo(LookAround, LookAroundTarget, GetWorld()->GetDeltaSeconds(), LookAroundSpeed);

	// the idle keeps its own pace; moves follow the speed and pause on the spot rather than moving in place
	if (bPlayingAttack)
	{
		// PlayAttackAnimation set the rate
	}
	else if (bIdle)
	{
		GetMesh()->SetPlayRate(1.0f);
	}
	else
	{
		const float AnimationSpeed = bWalk ? WalkAnimationSpeed : MoveAnimationSpeed;
		GetMesh()->SetPlayRate(Speed >= MoveAnimationMinSpeed ? Speed / AnimationSpeed : 0.0f);
	}

	// State is replicated, so every machine opens the jaw for the attack
	const float AttackTarget = State == EMonsterState::Attack ? 1.0f : 0.0f;
	JawAttackAlpha = FMath::FInterpTo(JawAttackAlpha, AttackTarget, GetWorld()->GetDeltaSeconds(), JawAttackBlendSpeed);

	// a walk is slow enough that the head can stay locked ahead the whole time; in an attack it stares at the target
	HeadSpeedAlpha = bPlayingAttack ? AttackHeadStabilize / FMath::Max(HeadStabilize, KINDA_SMALL_NUMBER)
		: bWalking ? 1.0f : FMath::Clamp(Speed / MoveAnimationSpeed, 0.0f, 1.0f);

	// attacks will bring their own arm swing, so the reach is for the chase alone
	ArmReachAlpha = FMath::FInterpTo(ArmReachAlpha, State == EMonsterState::Chase ? 1.0f : 0.0f, GetWorld()->GetDeltaSeconds(), ArmReachBlendSpeed);

	// every machine picks its own twitches; they are only for show
	const float Now = GetWorld()->GetTimeSeconds();

	if (HeadTwitchAngle > 0.0f && Now >= NextHeadTwitchTime)
	{
		HeadTwitchStartTime = Now;
		HeadTwitchAxis = FVector(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-0.3f, 0.3f), FMath::FRandRange(-1.0f, 1.0f)).GetSafeNormal();
		NextHeadTwitchTime = Now + FMath::FRandRange(HeadTwitchIntervalMin, HeadTwitchIntervalMax);
	}
}

void AMonsterBase::ApplyFacePose()
{
	// the engine hands these out read-only, but changing them right after the animation finishes still draws this frame
	TArray<FTransform>& Pose = const_cast<TArray<FTransform>&>(GetMesh()->GetComponentSpaceTransforms());

	ApplyBodyPose(Pose);
	ApplyHeadPose(Pose);
	ApplyMouthPose(Pose);

	// ease out of the last pose before the switch into the new one, adjustments and all, so posture changes fade in too
	const float BlendTime = GetWorld()->GetTimeSeconds() - BlendStartTime;

	if (AnimationBlendTime > 0.0f && BlendTime < AnimationBlendTime && BlendFromPose.Num() == Pose.Num())
	{
		const float Alpha = FMath::SmoothStep(0.0f, 1.0f, BlendTime / AnimationBlendTime);

		for (int32 Bone = 0; Bone < Pose.Num(); ++Bone)
		{
			FTransform Blended;
			Blended.Blend(BlendFromPose[Bone], Pose[Bone], Alpha);
			Pose[Bone] = Blended;
		}
	}

	LastAnimatedPose = Pose;
}

void AMonsterBase::ApplyBodyPose(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();

	ApplyWalkPose(Pose);

	// in the attack the whole body tips forward from the hips; the legs are put back on the ground below
	if (bPlayingAttack && !FMath::IsNearlyZero(AttackBodyLean))
	{
		const int32 Hips = Body->GetBoneIndex(TEXT("pelvis"));

		if (Pose.IsValidIndex(Hips))
		{
			TurnBone(Skeleton, Pose, Hips, FQuat(FVector::XAxisVector, -FMath::DegreesToRadians(AttackBodyLean)));
		}
	}

	// the body faces +Y with +X to its left, so bending about X tips the chest forward
	if (SpineBones.Num() > 0)
	{
		const float Hunch = SpineHunch + (bWalking ? WalkExtraHunch : 0.0f) + (bPlayingAttack ? AttackExtraHunch : 0.0f);
		const FQuat Bend(FVector::XAxisVector, -FMath::DegreesToRadians(Hunch / SpineBones.Num()));

		for (const FName& Name : SpineBones)
		{
			const int32 Bone = Body->GetBoneIndex(Name);

			if (Pose.IsValidIndex(Bone))
			{
				const FTransform Before = Pose[Bone];
				Pose[Bone].SetRotation(Bend * Before.GetRotation());
				CarryChildren(Skeleton, Pose, Bone, Before);
			}
		}
	}

	// the chest turns a little towards where the head is looking
	if (SpineBones.Num() > 0 && !LookAround.IsNearlyZero())
	{
		const int32 Chest = Body->GetBoneIndex(SpineBones.Last());

		if (Pose.IsValidIndex(Chest))
		{
			TurnBone(Skeleton, Pose, Chest, FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(LookAround.X * LookAroundChestShare)));
		}
	}

	if (bPlayingAttack && AttackFootPlant > 0.0f)
	{
		LowerHipsToGround(Pose);
	}

	ApplyLegWeight(Pose, true);
	ApplyLegWeight(Pose, false);

	if (ArmReachAlpha > KINDA_SMALL_NUMBER)
	{
		ApplyArmReach(Pose, true);
		ApplyArmReach(Pose, false);
	}
}

void AMonsterBase::ApplyWalkPose(TArray<FTransform>& Pose)
{
	if (!bWalking)
	{
		// start from the walk's own pose next time
		SteadyBones.Reset();
		return;
	}

	USkeletalMeshComponent* Body = GetMesh();
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();

	// the spine keeps a little of its sway, the arms almost none of their swing. Parents come before their children
	TArray<TPair<FName, float>, TInlineAllocator<12>> Steadied;

	for (const FName& Bone : SpineBones)
	{
		Steadied.Emplace(Bone, WalkBodySway);
	}

	for (const TCHAR* Bone : { TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r") })
	{
		Steadied.Emplace(Bone, WalkArmSwing);
	}

	// a zero quaternion marks a bone that has no steady pose yet
	if (SteadyBones.Num() != Steadied.Num())
	{
		SteadyBones.Init(FQuat(0.0f, 0.0f, 0.0f, 0.0f), Steadied.Num());
	}

	// each bone leans towards a slowly following average of itself, which takes the swing out
	const float Follow = 1.0f - FMath::Exp(-GetWorld()->GetDeltaSeconds() / WalkSwaySmoothing);

	for (int32 i = 0; i < Steadied.Num(); ++i)
	{
		const int32 Bone = Body->GetBoneIndex(Steadied[i].Key);
		const int32 Parent = Pose.IsValidIndex(Bone) ? Skeleton.GetParentIndex(Bone) : INDEX_NONE;

		if (!Pose.IsValidIndex(Parent))
		{
			continue;
		}

		const FTransform Before = Pose[Bone];
		FTransform Local = Before.GetRelativeTransform(Pose[Parent]);
		const FQuat Animated = Local.GetRotation();

		FQuat& Steady = SteadyBones[i];
		Steady = Steady.SizeSquared() < 0.5f ? Animated : FQuat::Slerp(Steady, Animated, Follow);

		Local.SetRotation(FQuat::Slerp(Steady, Animated, Steadied[i].Value));
		Pose[Bone] = Local * Pose[Parent];
		CarryChildren(Skeleton, Pose, Bone, Before);
	}

	// the body faces +Y with +X to its left: turning about X swings a hanging arm forward, turning about Y brings it in towards the side
	for (const bool bLeft : { true, false })
	{
		const int32 Upper = Body->GetBoneIndex(bLeft ? TEXT("upperarm_l") : TEXT("upperarm_r"));

		if (Pose.IsValidIndex(Upper))
		{
			const FQuat Forward(FVector::XAxisVector, FMath::DegreesToRadians(WalkArmForward));
			const FQuat Drop(FVector::YAxisVector, FMath::DegreesToRadians(WalkElbowDrop) * (bLeft ? 1.0f : -1.0f));
			TurnBone(Skeleton, Pose, Upper, Forward * Drop);
		}
	}

	// open the fingers of the listed hands to their rest pose. Parents come before their children, so each finger joint builds on the one before
	const TArray<FTransform>& RefPose = Skeleton.GetRefBonePose();

	for (const FName& HandName : WalkRelaxedHands)
	{
		const int32 Hand = Body->GetBoneIndex(HandName);

		if (!Pose.IsValidIndex(Hand))
		{
			continue;
		}

		for (int32 Bone = Hand + 1; Bone < Pose.Num() && Bone < Skeleton.GetNum(); ++Bone)
		{
			bool bOnHand = false;

			for (int32 Parent = Skeleton.GetParentIndex(Bone); Parent != INDEX_NONE; Parent = Skeleton.GetParentIndex(Parent))
			{
				if (Parent == Hand)
				{
					bOnHand = true;
					break;
				}
			}

			if (bOnHand)
			{
				Pose[Bone] = RefPose[Bone] * Pose[Skeleton.GetParentIndex(Bone)];
			}
		}
	}
}

void AMonsterBase::ApplyLegWeight(TArray<FTransform>& Pose, bool bLeft)
{
	USkeletalMeshComponent* Body = GetMesh();
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();

	const int32 Thigh = Body->GetBoneIndex(bLeft ? TEXT("thigh_l") : TEXT("thigh_r"));
	const int32 Calf = Body->GetBoneIndex(bLeft ? TEXT("calf_l") : TEXT("calf_r"));
	const int32 Foot = Body->GetBoneIndex(bLeft ? TEXT("foot_l") : TEXT("foot_r"));
	const int32 Pelvis = Skeleton.GetParentIndex(Thigh);

	if (!Pose.IsValidIndex(Thigh) || !Pose.IsValidIndex(Calf) || !Pose.IsValidIndex(Foot) || !Pose.IsValidIndex(Pelvis))
	{
		return;
	}

	// shorten the stride by pulling the hip's swing part of the way back to its rest pose
	const FTransform ThighBefore = Pose[Thigh];
	FTransform Local = ThighBefore.GetRelativeTransform(Pose[Pelvis]);
	Local.SetRotation(FQuat::Slerp(Skeleton.GetRefBonePose()[Thigh].GetRotation(), Local.GetRotation(), LegSwingScale));
	Pose[Thigh] = Local * Pose[Pelvis];
	CarryChildren(Skeleton, Pose, Thigh, ThighBefore);

	// the body faces +Y, so a foot behind the hip has the lower Y. The further back it is, the closer to the ground it stays
	const float Behind = FMath::Clamp((Pose[Thigh].GetLocation().Y - Pose[Foot].GetLocation().Y) / BackKickBlendDistance, 0.0f, 1.0f);
	const float Ground = RefComponentTransform(Skeleton, Foot).GetLocation().Z;
	FVector Target = Pose[Foot].GetLocation();
	const float Lift = bPlayingAttack ? 1.0f - AttackFootPlant : FMath::Lerp(1.0f, BackKickScale, Behind);
	Target.Z = Ground + FMath::Max(0.0f, Target.Z - Ground) * Lift;

	// the knee bends in the same plane the animation had it in, and the foot keeps its angle
	const FTransform FootBefore = Pose[Foot];
	const FVector Knee = Pose[Calf].GetLocation();
	AnimationCore::SolveTwoBoneIK(Pose[Thigh], Pose[Calf], Pose[Foot], Knee, Target, false, 1.0, 1.0);
	// planted for the attack, the foot stands on its toes the way the rest pose has it; otherwise it keeps the animation's angle
	const FQuat FootRest = RefComponentTransform(Skeleton, Foot).GetRotation();
	Pose[Foot].SetRotation(bPlayingAttack ? FQuat::Slerp(FootBefore.GetRotation(), FootRest, AttackFootPlant) : FootBefore.GetRotation());
	CarryChildren(Skeleton, Pose, Foot, FootBefore);

	// the toes bend back to the rest pose too, so the foot stands on them instead of lying flat
	if (bPlayingAttack && AttackFootPlant > 0.0f)
	{
		const int32 Ball = Body->GetBoneIndex(bLeft ? TEXT("ball_l") : TEXT("ball_r"));

		if (Pose.IsValidIndex(Ball) && Skeleton.GetParentIndex(Ball) == Foot)
		{
			const FTransform BallBefore = Pose[Ball];
			FTransform Planted = Skeleton.GetRefBonePose()[Ball] * Pose[Foot];
			Planted.SetRotation(FQuat::Slerp(BallBefore.GetRotation(), Planted.GetRotation(), AttackFootPlant));
			Pose[Ball] = Planted;
			CarryChildren(Skeleton, Pose, Ball, BallBefore);
		}
	}
}

void AMonsterBase::LowerHipsToGround(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();

	// how far short of the ground the longer-stretched leg falls, with the foot pulled straight down
	float Drop = 0.0f;
	int32 Pelvis = INDEX_NONE;

	for (const bool bLeft : { true, false })
	{
		const int32 Thigh = Body->GetBoneIndex(bLeft ? TEXT("thigh_l") : TEXT("thigh_r"));
		const int32 Calf = Body->GetBoneIndex(bLeft ? TEXT("calf_l") : TEXT("calf_r"));
		const int32 Foot = Body->GetBoneIndex(bLeft ? TEXT("foot_l") : TEXT("foot_r"));

		if (!Pose.IsValidIndex(Thigh) || !Pose.IsValidIndex(Calf) || !Pose.IsValidIndex(Foot))
		{
			return;
		}

		Pelvis = Skeleton.GetParentIndex(Thigh);
		const float Length = FVector::Dist(Pose[Thigh].GetLocation(), Pose[Calf].GetLocation()) + FVector::Dist(Pose[Calf].GetLocation(), Pose[Foot].GetLocation());
		FVector Target = Pose[Foot].GetLocation();
		Target.Z = RefComponentTransform(Skeleton, Foot).GetLocation().Z;
		// keep a little bend in the knee
		Drop = FMath::Max(Drop, FVector::Dist(Pose[Thigh].GetLocation(), Target) - Length * 0.97f);
	}

	if (Drop <= 0.0f || !Pose.IsValidIndex(Pelvis))
	{
		return;
	}

	const FTransform Before = Pose[Pelvis];
	Pose[Pelvis].AddToTranslation(FVector(0.0f, 0.0f, -Drop * AttackFootPlant));
	CarryChildren(Skeleton, Pose, Pelvis, Before);
}

void AMonsterBase::ApplyArmReach(TArray<FTransform>& Pose, bool bLeft)
{
	USkeletalMeshComponent* Body = GetMesh();
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();

	const int32 Upper = Body->GetBoneIndex(bLeft ? TEXT("upperarm_l") : TEXT("upperarm_r"));
	const int32 Lower = Body->GetBoneIndex(bLeft ? TEXT("lowerarm_l") : TEXT("lowerarm_r"));
	const int32 Hand = Body->GetBoneIndex(bLeft ? TEXT("hand_l") : TEXT("hand_r"));

	if (!Pose.IsValidIndex(Upper) || !Pose.IsValidIndex(Lower) || !Pose.IsValidIndex(Hand))
	{
		return;
	}

	// mirror the offsets for the right side, and take turns lunging each hand forward
	const float Outward = bLeft ? 1.0f : -1.0f;
	const float Phase = GetWorld()->GetTimeSeconds() * ArmGrabRate * UE_TWO_PI + (bLeft ? 0.0f : UE_PI);
	const FVector Shoulder = Pose[Upper].GetLocation();
	const FVector Reach = ArmReachOffset + FVector(0.0f, ArmGrabDistance * FMath::Sin(Phase), 0.0f);
	const FVector Effector = Shoulder + FVector(Reach.X * Outward, Reach.Y, Reach.Z);
	const FVector ElbowTarget = Shoulder + FVector(ArmReachElbowHint.X * Outward, ArmReachElbowHint.Y, ArmReachElbowHint.Z);

	FTransform UpperTo = Pose[Upper], LowerTo = Pose[Lower], HandTo = Pose[Hand];
	AnimationCore::SolveTwoBoneIK(UpperTo, LowerTo, HandTo, ElbowTarget, Effector, false, 1.0, 1.0);

	// the hand's own finger and palm directions, worked out from the rest pose
	const TCHAR* Side = bLeft ? TEXT("l") : TEXT("r");
	const int32 Middle = Body->GetBoneIndex(FName(FString::Printf(TEXT("middle_01_%s"), Side)));
	const int32 Thumb = Body->GetBoneIndex(FName(FString::Printf(TEXT("thumb_01_%s"), Side)));

	if (Pose.IsValidIndex(Middle) && Pose.IsValidIndex(Thumb))
	{
		const FTransform HandRest = RefComponentTransform(Skeleton, Hand);
		const FVector FingersRest = (RefComponentTransform(Skeleton, Middle).GetLocation() - HandRest.GetLocation()).GetSafeNormal();
		const FVector ThumbRest = (RefComponentTransform(Skeleton, Thumb).GetLocation() - HandRest.GetLocation()).GetSafeNormal();
		FVector PalmRest = FVector::CrossProduct(FingersRest, ThumbRest).GetSafeNormal();

		// at rest the palm faces the body
		if (PalmRest.X * Outward > 0.0f)
		{
			PalmRest = -PalmRest;
		}

		// fingers pitched up or down from straight ahead, the palm facing the ground and rolled in towards the other hand as if to close on the target
		const float Pitch = FMath::DegreesToRadians(ClawFingerPitch);
		const float Roll = FMath::DegreesToRadians(ClawPalmTurnIn);
		const FVector Fingers(0.0f, FMath::Cos(Pitch), FMath::Sin(Pitch));
		const FVector Down = (-FVector::ZAxisVector + Fingers * Fingers.Z).GetSafeNormal();
		const FVector Inward = FVector::CrossProduct(Fingers, Down).GetSafeNormal() * (FVector::CrossProduct(Fingers, Down).X * Outward > 0.0f ? -1.0f : 1.0f);
		const FVector Palm = (Down * FMath::Cos(Roll) + Inward * FMath::Sin(Roll)).GetSafeNormal();

		const FQuat RestFrame = FRotationMatrix::MakeFromXY(FingersRest, PalmRest).ToQuat();
		const FQuat ReachFrame = FRotationMatrix::MakeFromXY(Fingers, Palm).ToQuat();
		HandTo.SetRotation(ReachFrame * RestFrame.Inverse() * HandRest.GetRotation());
	}
	else
	{
		// no fingers to aim, so the hand just keeps its angle to the forearm
		HandTo.SetRotation(LowerTo.GetRotation() * Pose[Lower].GetRotation().Inverse() * Pose[Hand].GetRotation());
	}

	const FTransform HandBefore = Pose[Hand];
	Pose[Upper].Blend(Pose[Upper], UpperTo, ArmReachAlpha);
	Pose[Lower].Blend(Pose[Lower], LowerTo, ArmReachAlpha);
	Pose[Hand].Blend(Pose[Hand], HandTo, ArmReachAlpha);
	CarryChildren(Skeleton, Pose, Hand, HandBefore);

	if (!Pose.IsValidIndex(Middle) || !Pose.IsValidIndex(Thumb))
	{
		return;
	}

	// spread the fingers wide and hook them like claws, flexing as if itching to grab
	const FVector PalmNow = (Pose[Middle].GetLocation() - Pose[Hand].GetLocation()).GetSafeNormal();
	const FVector ThumbSide = Pose[Thumb].GetLocation() - Pose[Middle].GetLocation();
	FVector PalmNormal = FVector::CrossProduct(PalmNow, ThumbSide).GetSafeNormal();

	// the palm faces down while reaching
	if (PalmNormal.Z > 0.0f)
	{
		PalmNormal = -PalmNormal;
	}

	const float Flex = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * ArmGrabRate * UE_TWO_PI + (bLeft ? 0.0f : UE_PI));
	const float Curl = FMath::DegreesToRadians((ClawCurl + ClawFlex * Flex) * ArmReachAlpha);

	struct FFinger { const TCHAR* Name; float Spread; float CurlScale; };
	static const FFinger Fingers[] = {
		{ TEXT("thumb"), 2.5f, 0.5f }, { TEXT("index"), 1.0f, 1.0f }, { TEXT("middle"), 0.0f, 1.0f },
		{ TEXT("ring"), -1.0f, 1.0f }, { TEXT("pinky"), -2.0f, 1.0f } };

	for (const FFinger& Finger : Fingers)
	{
		int32 Joints[3];

		for (int32 Joint = 0; Joint < 3; ++Joint)
		{
			Joints[Joint] = Body->GetBoneIndex(FName(FString::Printf(TEXT("%s_%02d_%s"), Finger.Name, Joint + 1, Side)));
		}

		if (!Pose.IsValidIndex(Joints[0]) || !Pose.IsValidIndex(Joints[2]))
		{
			continue;
		}

		// fan out about the palm normal, towards the thumb side for positive spread
		const FVector Direction = (Pose[Joints[1]].GetLocation() - Pose[Joints[0]].GetLocation()).GetSafeNormal();
		const float SpreadSign = FVector::DotProduct(FVector::CrossProduct(PalmNormal, Direction), ThumbSide) > 0.0f ? 1.0f : -1.0f;
		TurnBone(Skeleton, Pose, Joints[0], FQuat(PalmNormal, SpreadSign * FMath::DegreesToRadians(ClawSpread * Finger.Spread * ArmReachAlpha)));

		// bend each joint towards the palm. The last joint has no bone after it, so it bends across the segment before it
		for (int32 Joint = 0; Joint < 3; ++Joint)
		{
			const int32 From = Joint < 2 ? Joints[Joint] : Joints[1];
			const int32 To = Joint < 2 ? Joints[Joint + 1] : Joints[2];

			if (!Pose.IsValidIndex(Joints[Joint]) || !Pose.IsValidIndex(From) || !Pose.IsValidIndex(To))
			{
				continue;
			}

			const FVector Along = (Pose[To].GetLocation() - Pose[From].GetLocation()).GetSafeNormal();
			const FVector Hinge = FVector::CrossProduct(Along, PalmNormal).GetSafeNormal();
			TurnBone(Skeleton, Pose, Joints[Joint], FQuat(Hinge, Curl * Finger.CurlScale));
		}
	}
}

void AMonsterBase::ApplyHeadPose(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	const int32 Head = Body->GetBoneIndex(HeadBone);

	if (!Pose.IsValidIndex(Head))
	{
		return;
	}

	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();

	// the head's rest orientation looks straight ahead; hold it there while the body heaves underneath
	FTransform Rest = FTransform::Identity;

	for (int32 Bone = Head; Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone))
	{
		Rest = Rest * Skeleton.GetRefBonePose()[Bone];
	}

	const FTransform Before = Pose[Head];
	FQuat Rotation = FQuat::Slerp(Before.GetRotation(), Rest.GetRotation(), FMath::Clamp(HeadStabilize * HeadSpeedAlpha, 0.0f, 1.0f));

	// turn to wherever it is looking around: up or down about the side axis, then left or right about the up axis
	if (!LookAround.IsNearlyZero())
	{
		const FQuat Yaw(FVector::ZAxisVector, FMath::DegreesToRadians(LookAround.X));
		const FQuat Pitch(FVector::XAxisVector, FMath::DegreesToRadians(LookAround.Y));
		Rotation = Yaw * Pitch * Rotation;
	}

	// a sharp jerk that snaps out and eases back. The head stays locked on during an attack
	const float TwitchTime = GetWorld()->GetTimeSeconds() - HeadTwitchStartTime;

	if (TwitchTime < HeadTwitchDuration && !bPlayingAttack)
	{
		const float Twitch = FMath::Sin(UE_PI * FMath::Pow(TwitchTime / HeadTwitchDuration, 0.4f));
		Rotation = FQuat(HeadTwitchAxis, FMath::DegreesToRadians(HeadTwitchAngle * Twitch)) * Rotation;
	}

	Pose[Head].SetRotation(Rotation.GetNormalized());

	// everything on the head turns with it
	CarryChildren(Skeleton, Pose, Head, Before);
}

void AMonsterBase::ApplyMouthPose(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	const int32 Jaw = Body->GetBoneIndex(JawBone);

	if (!Pose.IsValidIndex(Jaw))
	{
		return;
	}

	const float Time = GetWorld()->GetTimeSeconds();
	const float Breath = 0.5f + 0.5f * FMath::Sin(Time * JawBreathRate * UE_TWO_PI);
	const float Open = FMath::Lerp(JawRestOpen + JawBreathOpen * Breath, JawAttackOpen, JawAttackAlpha);

	// the jaw's own side axis is its hinge; turning its front downwards opens the mouth
	const FTransform JawBefore = Pose[Jaw];
	const FVector Side = JawBefore.GetUnitAxis(EAxis::X);
	const FVector Up = JawBefore.GetUnitAxis(EAxis::Z);
	Pose[Jaw] = FTransform(FQuat(FVector::XAxisVector, -FMath::DegreesToRadians(Open))) * JawBefore;

	// the tongue rests on the jaw, so it swings down with it before swaying on its own
	const FTransform JawMove = JawBefore.Inverse() * Pose[Jaw];

	TArray<int32> Tongue;

	for (const FName& Bone : TongueBones)
	{
		const int32 Index = Body->GetBoneIndex(Bone);

		if (Pose.IsValidIndex(Index))
		{
			Pose[Index] = Pose[Index] * JawMove;
			Tongue.Add(Index);
		}
	}

	// each bone turns about its own root and carries the bones after it, lagging a little behind the one before
	for (int32 i = 0; i < Tongue.Num(); ++i)
	{
		const float Phase = Time * TongueSwayRate * UE_TWO_PI - i * 0.8f;
		const FQuat Sway = FQuat(Side, FMath::DegreesToRadians(TongueSwayAngle * FMath::Sin(Phase)))
			* FQuat(Up, FMath::DegreesToRadians(TongueSideSwayAngle * FMath::Sin(Phase * 0.7f)));
		const FVector Pivot = Pose[Tongue[i]].GetLocation();

		for (int32 j = i; j < Tongue.Num(); ++j)
		{
			FTransform& Bone = Pose[Tongue[j]];
			Bone.SetLocation(Pivot + Sway.RotateVector(Bone.GetLocation() - Pivot));
			Bone.SetRotation(Sway * Bone.GetRotation());
		}
	}
}

void AMonsterBase::TickWander()
{
	TickWanderAround(GetActorLocation(), WanderRadius);
}

void AMonsterBase::TickWanderAround(const FVector& Origin, float Radius)
{
	const float Now = GetWorld()->GetTimeSeconds();

	// still walking to the last point?
	if (bWanderMoving)
	{
		if (IsMoving())
		{
			return;
		}

		// arrived: wait a while before the next move
		bWanderMoving = false;
		NextWanderTime = Now + FMath::FRandRange(WanderWaitMin, WanderWaitMax);
		return;
	}

	if (Now < NextWanderTime)
	{
		return;
	}

	FVector WanderPoint;

	if (PickWanderPoint(Origin, Radius, WanderPoint) && MoveToward(WanderPoint, WanderSpeed))
	{
		bWanderMoving = true;
	}
	else
	{
		// nowhere to go right now, try again shortly
		NextWanderTime = Now + 1.0f;
	}
}

bool AMonsterBase::PickWanderPoint(const FVector& Origin, float Radius, FVector& OutPoint) const
{
	UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(GetWorld());

	if (!NavSystem)
	{
		return false;
	}

	for (int32 Try = 0; Try < FMath::Max(WanderPointTries, 1); ++Try)
	{
		FNavLocation NavLocation;

		if (NavSystem->GetRandomReachablePointInRadius(Origin, Radius, NavLocation) && IsWanderPointAllowed(NavLocation.Location))
		{
			OutPoint = NavLocation.Location;
			return true;
		}
	}

	return false;
}

bool AMonsterBase::MoveToward(const FVector& Goal, float Speed, float AcceptanceRadius)
{
	AAIController* AI = GetAIController();

	if (!AI)
	{
		return false;
	}

	GetCharacterMovement()->MaxWalkSpeed = Speed;

	// already heading there? just report whether we're still on the way
	if (bHasMoveGoal && FVector::DistSquared(Goal, LastMoveGoal) < FMath::Square(25.0f))
	{
		return IsMoving();
	}

	LastMoveGoal = Goal;
	bHasMoveGoal = true;

	// partial paths are allowed so we get as close as possible to unreachable goals
	const EPathFollowingRequestResult::Type Result = AI->MoveToLocation(Goal, AcceptanceRadius, false, true, true, false, nullptr, true);

	return Result == EPathFollowingRequestResult::RequestSuccessful;
}

void AMonsterBase::StopMove()
{
	bHasMoveGoal = false;

	if (AAIController* AI = GetAIController())
	{
		AI->StopMovement();
	}
}

bool AMonsterBase::IsMoving() const
{
	const AAIController* AI = GetAIController();

	return AI && AI->GetMoveStatus() != EPathFollowingStatus::Idle;
}

bool AMonsterBase::ProjectToNav(FVector& InOutPoint, const FVector& Extent) const
{
	const UNavigationSystemV1* NavSystem = UNavigationSystemV1::GetCurrent(GetWorld());
	FNavLocation NavLocation;

	if (NavSystem && NavSystem->ProjectPointToNavigation(InOutPoint, NavLocation, Extent))
	{
		InOutPoint = NavLocation.Location;
		return true;
	}

	return false;
}

bool AMonsterBase::CanSeePoint(const FVector& Point, const AActor* IgnoreActor, bool bIgnoreCone, float Range) const
{
	const FVector Eyes = GetPawnViewLocation();
	const FVector ToPoint = Point - Eyes;

	// in range?
	if (ToPoint.SizeSquared() > FMath::Square(Range > 0.0f ? Range : SightRange))
	{
		return false;
	}

	// inside the sight cone?
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(SightHalfAngle));

	if (!bIgnoreCone && FVector::DotProduct(GetActorForwardVector(), ToPoint.GetSafeNormal()) < MinDot)
	{
		return false;
	}

	// anything in the way?
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(MonsterSight), false, this);

	if (IgnoreActor)
	{
		QueryParams.AddIgnoredActor(IgnoreActor);
	}

	return !GetWorld()->LineTraceTestByChannel(Eyes, Point, ECC_Visibility, QueryParams);
}

void AMonsterBase::GetVisiblePlayers(TArray<APawn*>& OutPlayers) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;

		if (!PlayerPawn)
		{
			continue;
		}

		const auto* Player = Cast<AgogamesoCharacter>(PlayerPawn);
		if (Player && !Player->CanPlay()) continue;
		// skip dead players
		const UHealthComponent* Health = PlayerPawn->FindComponentByClass<UHealthComponent>();

		if (Health && Health->IsDead())
		{
			continue;
		}

		if (CanSeePoint(PlayerPawn->GetActorLocation(), PlayerPawn))
		{
			OutPlayers.Add(PlayerPawn);
		}
	}
}

void AMonsterBase::GetLightsShiningOnMe(TArray<ULightSourceComponent*>& OutLights) const
{
	const ULightSourceSubsystem* LightSources = GetWorld()->GetSubsystem<ULightSourceSubsystem>();

	if (!LightSources)
	{
		return;
	}

	for (const TWeakObjectPtr<ULightSourceComponent>& WeakSource : LightSources->GetLightSources())
	{
		ULightSourceComponent* Source = WeakSource.Get();

		if (Source && IsLightSourceRelevant(Source) && Source->IsActorLit(this))
		{
			OutLights.Add(Source);
		}
	}
}

void AMonsterBase::SetDebugTarget(const FVector& Location)
{
	// only worth replicating while someone can see it
	if (bShowDebug)
	{
		bHasDebugTarget = true;
		DebugTargetLocation = Location;
	}
}

void AMonsterBase::ClearDebugTarget()
{
	bHasDebugTarget = false;
}

void AMonsterBase::StartAttack(const FVector& AimLocation)
{
	if (!HasAuthority() || !ARoundState::IsPlaying(GetWorld())) return;
	if (bAttacking)
	{
		return;
	}

	SetState(EMonsterState::Attack);
	StopMove();

	// face the aim location, turning left and right only. If we're standing right on it, keep facing the way we came
	AttackDirection = (AimLocation - GetActorLocation()).GetSafeNormal2D();

	if (AttackDirection.IsNearlyZero())
	{
		AttackDirection = GetActorForwardVector().GetSafeNormal2D();
	}

	SetActorRotation(FRotator(0.0f, AttackDirection.Rotation().Yaw, 0.0f));

	bAttacking = true;

	// every machine plays the swing; clients start it when the count arrives
	++AttackCount;
	PlayAttackAnimation();

	GetWorld()->GetTimerManager().SetTimer(AttackTimer, this, &AMonsterBase::DealAttackDamage, FMath::Max(AttackWindup, KINDA_SMALL_NUMBER), false);
}

void AMonsterBase::OnRep_AttackCount()
{
	PlayAttackAnimation();
}

void AMonsterBase::PlayAttackAnimation()
{
	if (!AttackAnimation || !GetMesh()->GetSkeletalMeshAsset() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// blend in from whatever the body was doing
	BlendFromPose = LastAnimatedPose;
	BlendStartTime = GetWorld()->GetTimeSeconds();

	// start early enough that the swing reaches the front just as the windup ends and the damage lands
	const float Start = FMath::Max(AttackAnimationHitTime - AttackWindup * AttackAnimationRate, 0.0f);
	PlayingAnimation = AttackAnimation;
	bPlayingAttack = true;
	AttackAnimationStartTime = GetWorld()->GetTimeSeconds();
	GetMesh()->PlayAnimation(AttackAnimation, false);
	GetMesh()->SetPosition(Start, false);
	GetMesh()->SetPlayRate(AttackAnimationRate);
}

void AMonsterBase::CancelAttack()
{
	bAttacking = false;

	GetWorld()->GetTimerManager().ClearTimer(AttackTimer);
}

void AMonsterBase::DealAttackDamage()
{
	if (!HasAuthority() || !ARoundState::IsPlaying(GetWorld())) { CancelAttack(); return; }
	// damage every pawn with health in the arc in front. The attack plays out even if nobody is there
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(MonsterAttack), false, this);

	GetWorld()->OverlapMultiByObjectType(Overlaps, GetActorLocation(), FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(AttackHitRadius), QueryParams);

	// let every player see the attack land
	MulticastAttackLanded(AttackDirection);

	const float MinDot = FMath::Cos(FMath::DegreesToRadians(AttackHitHalfAngle));

	TSet<AActor*> DamagedActors;

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* HitActor = Overlap.GetActor();

		if (!HitActor || DamagedActors.Contains(HitActor) || !HitActor->FindComponentByClass<UHealthComponent>())
		{
			continue;
		}

		// monsters never hurt each other
		if (HitActor->IsA<AMonsterBase>())
		{
			continue;
		}

		// only hit what's inside the arc. Anything standing right on top of us has no direction, so it always counts
		const FVector ToTarget = (HitActor->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();

		if (!ToTarget.IsNearlyZero() && FVector::DotProduct(AttackDirection, ToTarget) < MinDot)
		{
			continue;
		}

        const auto* Player = Cast<AgogamesoCharacter>(HitActor);
        if (Player && !Player->CanPlay()) continue;
        // Overlap checks alone can hit a player through a wall. Check obstruction at impact time.
        FHitResult Obstruction;
        FCollisionQueryParams VisibilityParams(SCENE_QUERY_STAT(MonsterAttackOcclusion), false, this);
        VisibilityParams.AddIgnoredActor(HitActor);
        if (GetWorld()->LineTraceSingleByChannel(Obstruction, GetPawnViewLocation(), HitActor->GetActorLocation(), ECC_Visibility, VisibilityParams)) continue;
		DamagedActors.Add(HitActor);

		UGameplayStatics::ApplyDamage(HitActor, AttackDamage, GetController(), this, UDamageType::StaticClass());
	}

	GetWorld()->GetTimerManager().SetTimer(AttackTimer, this, &AMonsterBase::FinishAttack, FMath::Max(AttackCooldown, KINDA_SMALL_NUMBER), false);
}

void AMonsterBase::MulticastAttackLanded_Implementation(FVector_NetQuantizeNormal Direction)
{
#if ENABLE_DRAW_DEBUG
	// flash the damage arc
	if (bShowDebug)
	{
		if (AttackHitHalfAngle < 90.0f)
		{
			const float ArcAngle = FMath::DegreesToRadians(AttackHitHalfAngle);
			DrawDebugCone(GetWorld(), GetActorLocation(), Direction, AttackHitRadius, ArcAngle, ArcAngle, 16, FColor::Red, false, 0.5f, 0, 3.0f);
		}
		else
		{
			DrawDebugSphere(GetWorld(), GetActorLocation(), AttackHitRadius, 16, FColor::Red, false, 0.5f, 0, 3.0f);
		}
	}
#endif
}

void AMonsterBase::FinishAttack()
{
	bAttacking = false;

	// decide what to do next only while the round is active
	UpdateStateIfPlaying();
}

AAIController* AMonsterBase::GetAIController() const
{
	return Cast<AAIController>(GetController());
}

void AMonsterBase::UpdateStateIfPlaying()
{
    if (!HasAuthority()) return;
    if (!ARoundState::IsPlaying(GetWorld())) { CancelAttack(); StopMove(); return; }
    UpdateState();
}
