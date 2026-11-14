#include "Monster/FaceClingerMonster.h"
#include "gogamesoCharacter.h"
#include "gogameso.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AFaceClingerMonster::AFaceClingerMonster()
{
	// a small thing crawling low; players walk straight through it so they can't bump into what they can't see
	SetBaseCapsuleSize(18.0f, 14.0f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	BaseEyeHeight = 8.0f;

	// the body is posed by hand, bone by bone; the base's animated body stays empty
	MaskMesh = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("MaskMesh"));
	MaskMesh->SetupAttachment(GetCapsuleComponent());
	MaskMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MaskMesh->SetCastShadow(false);
	MaskMesh->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Body(TEXT("/Game/Monster/FaceClinger/SK_FaceClinger.SK_FaceClinger"));
	if (Body.Succeeded()) MaskMesh->SetSkinnedAssetAndUpdate(Body.Object);

	// it moves without footsteps; only the giggle gives it away
	MoveSound = nullptr;
	// a stand-in giggle made up for now, until the real ones are recorded
	static ConstructorHelpers::FObjectFinder<USoundBase> Giggle(TEXT("/Game/Monster/FaceClinger/S_FaceClinger_Giggle_01.S_FaceClinger_Giggle_01"));
	if (Giggle.Succeeded()) GiggleSounds.Add(Giggle.Object);

	WanderSpeed = CrawlSpeed;
	ChaseSpeed = StalkSpeed;
	SightRange = 2500.0f;
}

void AFaceClingerMonster::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFaceClingerMonster, ClingVictim);
	DOREPLIFETIME(AFaceClingerMonster, LeapFrom);
	DOREPLIFETIME(AFaceClingerMonster, Puller);
	DOREPLIFETIME(AFaceClingerMonster, PullStartServerTime);
	DOREPLIFETIME(AFaceClingerMonster, PullSpot);
}

void AFaceClingerMonster::BeginPlay()
{
	Super::BeginPlay();

	// the base's stand-in cylinder shows when there is no animated body; this one is never seen
	TArray<UStaticMeshComponent*> Statics;
	GetComponents(Statics);
	for (UStaticMeshComponent* Static : Statics) Static->SetVisibility(false);

	// rest pose, eyes, jaw and legs, worked out once from the skeleton
	if (MaskMesh->GetSkinnedAsset())
	{
		const FReferenceSkeleton& Skeleton = MaskMesh->GetSkinnedAsset()->GetRefSkeleton();
		RestPose.SetNum(Skeleton.GetNum());
		for (int32 Bone = 0; Bone < Skeleton.GetNum(); ++Bone) RestPose[Bone] = GetRefComponentTransform(Skeleton, Bone);

		for (int32 Index = 0; Index < 8; ++Index)
		{
			const int32 Bone = MaskMesh->GetBoneIndex(*FString::Printf(TEXT("eye_%d"), Index));
			if (Bone == INDEX_NONE) break;
			FEyeState& Eye = Eyes.AddDefaulted_GetRef();
			Eye.Bone = Bone;
			Eye.NextMoveTime = FMath::FRandRange(0.0f, 0.5f);
		}
		JawBone = MaskMesh->GetBoneIndex(TEXT("jaw"));

		// the mask's back (the side on the face) is -Y, its top +Z
		const FVector Centre = RestPose.IsValidIndex(0) ? RestPose[0].GetLocation() : FVector::ZeroVector;
		for (int32 Index = 0; Index < 64; ++Index)
		{
			FLegState Leg;
			bool bFound = true;
			for (int32 Seg = 0; Seg < 3; ++Seg)
			{
				Leg.Bones[Seg] = MaskMesh->GetBoneIndex(*FString::Printf(TEXT("leg_%02d_%d"), Index, Seg + 1));
				bFound &= Leg.Bones[Seg] != INDEX_NONE;
			}
			if (!bFound) break;
			FVector Out = RestPose[Leg.Bones[0]].GetLocation() - Centre;
			Out.Y = 0.0f;
			Out = Out.GetSafeNormal();
			// turning about this axis by a positive angle brings the leg round towards the face it holds
			Leg.CurlAxis = FVector::CrossProduct(Out, -FVector::YAxisVector).GetSafeNormal();
			Leg.SwayAxis = -FVector::YAxisVector;
			Leg.Phase = FMath::FRandRange(0.0f, 2.0f * PI);
			Leg.NextTwitchTime = FMath::FRandRange(0.2f, 2.0f);
			Legs.Add(Leg);
		}
	}

	// the mask's own material (slot 0) writhes its inner muscles and body by moving vertices; quiet until it clings
	if (GetNetMode() != NM_DedicatedServer)
	{
		MaskMaterial = MaskMesh->CreateDynamicMaterialInstance(0);
		if (MaskMaterial) MaskMaterial->SetScalarParameterValue(TEXT("Writhe"), 0.0f);
	}

	if (HasAuthority())
	{
		GetCharacterMovement()->MaxWalkSpeed = CrawlSpeed;
	}
}

void AFaceClingerMonster::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority() && ClingVictim)
	{
		ReleaseOnServer(false);
	}
	Super::EndPlay(EndPlayReason);
}

void AFaceClingerMonster::PlaceMaskOnVictim()
{
	if (!ClingVictim)
	{
		return;
	}
	MaskMesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	// the mask's back (-Y) faces the face it's on; its top (+Z) stays up
	bMaskOnCamera = ClingVictim->IsLocallyControlled() && !ClingVictim->IsShowingOwnBody() && ClingVictim->GetFirstPersonCameraComponent();
	if (bMaskOnCamera)
	{
		// on the victim's own screen it sits just in front of the eyes, its inner face filling the view.
		// The camera looks along +X, so the mask's +Y points ahead
		MaskMesh->AttachToComponent(ClingVictim->GetFirstPersonCameraComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		MaskMesh->SetRelativeLocationAndRotation(FVector(ViewDistance, 0.0f, 0.0f), FRotator(0.0f, -90.0f, 0.0f));
	}
	else if (USkeletalMeshComponent* Body = ClingVictim->GetMesh())
	{
		// others see it over the victim's face, held on by the head. The place on the head is worked out from the rest pose,
		// so it sits the same however the head happens to be turned when the mask goes on (or the view switches)
		const int32 HeadIndex = Body->GetBoneIndex(TEXT("head"));
		if (HeadIndex == INDEX_NONE || !Body->GetSkeletalMeshAsset())
		{
			const FVector Forward = ClingVictim->GetActorForwardVector();
			MaskMesh->SetWorldLocationAndRotation(ClingVictim->GetPawnViewLocation() + Forward * FaceOffset, FRotationMatrix::MakeFromYZ(Forward, FVector::UpVector).Rotator());
			MaskMesh->AttachToComponent(Body, FAttachmentTransformRules::KeepWorldTransform);
			return;
		}
		const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
		FTransform HeadRest = FTransform::Identity;
		for (int32 Bone = HeadIndex; Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone)) HeadRest = HeadRest * Skeleton.GetRefBonePose()[Bone];
		// in the body mesh's space the face looks along the actor's forward and up is up
		const FTransform MeshToActor = Body->GetComponentTransform().GetRelativeTransform(ClingVictim->GetActorTransform());
		const FVector Ahead = MeshToActor.InverseTransformVectorNoScale(FVector::ForwardVector);
		const FVector Up = MeshToActor.InverseTransformVectorNoScale(FVector::UpVector);
		const FTransform OnFace(FRotationMatrix::MakeFromYZ(Ahead, Up).ToQuat(), HeadRest.GetLocation() + Ahead * (FaceOffset / FMath::Max(Body->GetComponentScale().X, KINDA_SMALL_NUMBER)));
		const FTransform OnHead = OnFace.GetRelativeTransform(HeadRest);
		MaskMesh->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Body->GetBoneName(HeadIndex));
		MaskMesh->SetRelativeLocationAndRotation(OnHead.GetLocation(), OnHead.GetRotation());
	}
}

void AFaceClingerMonster::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (HasAuthority())
	{
		TickClingOnServer();
	}

	if (GetNetMode() != NM_DedicatedServer)
	{
		UpdateGiggle();
		if (ClingVictim)
		{
			// the victim switching between their own eyes and a view of their body (third person, spectating) moves the mask between the camera and the head
			if (ClingVictim->IsLocallyControlled() && bMaskOnCamera == ClingVictim->IsShowingOwnBody())
			{
				PlaceMaskOnVictim();
			}
			UpdateMaskPose(DeltaTime);
		}
		UpdateMaskWrithe(DeltaTime);
	}
}

void AFaceClingerMonster::UpdateMaskWrithe(float DeltaTime)
{
	if (!MaskMaterial)
	{
		return;
	}
	float Target = 0.0f;
	if (ClingVictim)
	{
		Target = Puller ? MaskWritheWhilePulled : MaskWrithe;
		if (bMaskOnCamera) Target *= MaskWritheOwnViewScale;
	}
	// off a face it is hidden, so it can stop at once; on one it swells into writhing as it settles
	CurrentWrithe = ClingVictim ? FMath::FInterpConstantTo(CurrentWrithe, Target, DeltaTime, MaskWritheChangeRate) : 0.0f;
	MaskMaterial->SetScalarParameterValue(TEXT("Writhe"), CurrentWrithe);
}

void AFaceClingerMonster::UpdateState()
{
	const float Now = GetWorld()->GetTimeSeconds();

	// on a face: everything happens in TickClingOnServer
	if (ClingVictim)
	{
		return;
	}

	// just came off a face: get well away, then wander, leaving everyone alone until the rest is over
	if (Now < RestUntil)
	{
		StalkTarget = nullptr;
		ClearDebugTarget();
		if (GetState() == EMonsterState::Flee && IsMoving())
		{
			return;
		}
		SetState(EMonsterState::Wander);
		GetCharacterMovement()->MaxWalkSpeed = CrawlSpeed;
		TickWander();
		return;
	}

	// pick who to play with: someone in sight, up and about, with nothing on their face yet
	AgogamesoCharacter* Target = StalkTarget.Get();
	auto Usable = [](const AgogamesoCharacter* Player)
	{
		return Player && Player->CanPlay() && !Player->IsDowned() && !Player->IsBeingExecuted() && !Player->GetClingingMask();
	};
	TArray<APawn*> Visible;
	GetVisiblePlayers(Visible);
	if (!Usable(Target) || (!Visible.Contains(Target) && FVector::Dist(GetActorLocation(), Target->GetActorLocation()) > SightRange))
	{
		Target = nullptr;
		float Best = TNumericLimits<float>::Max();
		for (APawn* Pawn : Visible)
		{
			AgogamesoCharacter* Player = Cast<AgogamesoCharacter>(Pawn);
			const float Distance = Player ? FVector::Dist(GetActorLocation(), Player->GetActorLocation()) : Best;
			if (Usable(Player) && Distance < Best)
			{
				Best = Distance;
				Target = Player;
			}
		}
		if (Target && Target != StalkTarget.Get())
		{
			NextLeapRollTime = Now + FMath::FRandRange(LeapInterval.X, LeapInterval.Y);
			NextStalkMoveTime = 0.0f;
		}
		StalkTarget = Target;
	}

	if (!Target)
	{
		ClearDebugTarget();
		SetState(EMonsterState::Wander);
		GetCharacterMovement()->MaxWalkSpeed = CrawlSpeed;
		TickWander();
		return;
	}

	// hang around them, giggling, from a spot that keeps changing
	SetState(EMonsterState::Linger);
	SetDebugTarget(Target->GetActorLocation());
	const float Distance = FVector::Dist(GetActorLocation(), Target->GetActorLocation());
	if (Now >= NextStalkMoveTime || !IsMoving())
	{
		const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
		FVector Spot = Target->GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * FMath::FRandRange(StalkDistance.X, StalkDistance.Y);
		if (ProjectToNav(Spot))
		{
			MoveToward(Spot, StalkSpeed, 40.0f);
		}
		NextStalkMoveTime = Now + FMath::FRandRange(1.5f, 3.0f);
	}

	// every few seconds, maybe go for the face
	if (Now >= NextLeapRollTime)
	{
		NextLeapRollTime = Now + FMath::FRandRange(LeapInterval.X, LeapInterval.Y);
		// nothing solid between it and their face; checked from their eyes, since it sits too low to see over the grass itself
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(FaceClingerLeap), false, Target);
		Query.AddIgnoredActor(this);
		// what they hold (a flashlight in front of the face) doesn't count
		TArray<AActor*> Held;
		Target->GetAttachedActors(Held, true, true);
		Query.AddIgnoredActors(Held);
		const bool bClear = !GetWorld()->LineTraceSingleByChannel(Hit, Target->GetPawnViewLocation(), GetActorLocation() + FVector(0.0f, 0.0f, 40.0f), ECC_Visibility, Query);
		const bool bLeap = Distance <= LeapRange && bClear && FMath::FRand() < LeapChance;
		UE_LOG(Loggogameso, Verbose, TEXT("[FaceClinger][Server] %s leap roll at %.0f cm, clear %d (%s): %s"), *GetName(), Distance, bClear, *GetNameSafe(Hit.GetActor()), bLeap ? TEXT("leap") : TEXT("wait"));
		if (bLeap)
		{
			LatchOnServer(Target);
		}
	}
}

void AFaceClingerMonster::LatchOnServer(AgogamesoCharacter* Victim)
{
	if (!HasAuthority() || !Victim || ClingVictim)
	{
		return;
	}

	StopMove();
	SetState(EMonsterState::Attack);
	ClearDebugTarget();
	StalkTarget = nullptr;
	LeapFrom = GetActorLocation();
	ClingStartTime = GetWorld()->GetTimeSeconds();
	Puller = nullptr;

	// rides along with the victim from now on, out of everyone's way
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetActorLocation(Victim->GetActorLocation());

	ClingVictim = Victim;
	Victim->SetClingingMaskOnServer(this);
	OnRep_ClingVictim();
	ForceNetUpdate();
	UE_LOG(Loggogameso, Log, TEXT("[FaceClinger][Server] %s latched onto %s"), *GetName(), *Victim->GetName());
}

void AFaceClingerMonster::ReleaseOnServer(bool bRunOff)
{
	AgogamesoCharacter* Victim = ClingVictim;
	if (!HasAuthority() || !Victim)
	{
		return;
	}

	Victim->SetClingingMaskOnServer(nullptr);
	ClingVictim = nullptr;
	Puller = nullptr;

	// drop to the ground just behind them
	FVector Drop = Victim->GetActorLocation() - Victim->GetActorForwardVector() * 80.0f;
	ProjectToNav(Drop);
	SetActorLocation(Drop + FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.0f));
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	OnRep_ClingVictim();
	ForceNetUpdate();

	if (bRunOff)
	{
		// invisible again, it scuttles off and leaves everyone alone for a while
		RestUntil = GetWorld()->GetTimeSeconds() + RestTime;
		SetState(EMonsterState::Flee);
		const FVector Away = (GetActorLocation() - Victim->GetActorLocation()).GetSafeNormal2D();
		for (const float Yaw : { 0.0f, 40.0f, -40.0f, 90.0f, -90.0f, 180.0f })
		{
			FVector Goal = GetActorLocation() + (Away.IsNearlyZero() ? -Victim->GetActorForwardVector() : Away).RotateAngleAxis(Yaw, FVector::UpVector) * FleeDistance;
			if (ProjectToNav(Goal, FVector(1500.0f, 1500.0f, 1000.0f)) && MoveToward(Goal, FleeSpeed))
			{
				break;
			}
		}
	}
	UE_LOG(Loggogameso, Log, TEXT("[FaceClinger][Server] %s came off %s%s"), *GetName(), *Victim->GetName(), bRunOff ? TEXT(", running off") : TEXT(""));
}

void AFaceClingerMonster::TickClingOnServer()
{
	AgogamesoCharacter* Victim = ClingVictim;
	if (!Victim)
	{
		return;
	}

	// let go of anyone who is gone, escaped or already down
	if (!IsValid(Victim) || !Victim->CanPlay() || Victim->IsDowned())
	{
		ReleaseOnServer(true);
		return;
	}

	SetActorLocation(Victim->GetActorLocation());

	// a minute on the face and they pass out; the mask slips off and runs
	if (GetWorld()->GetTimeSeconds() - ClingStartTime >= ClingDownTime)
	{
		UE_LOG(Loggogameso, Log, TEXT("[FaceClinger][Server] %s held on for %.0f s, downing %s"), *GetName(), ClingDownTime, *Victim->GetName());
		ReleaseOnServer(true);
		Victim->DownPlayer();
		return;
	}

	// a teammate pulling: they have to stay close and up the whole time
	if (AgogamesoCharacter* Helper = Puller)
	{
		if (!IsValid(Helper) || !Helper->CanPlay() || Helper->IsDowned() || FVector::Dist(Helper->GetActorLocation(), Victim->GetActorLocation()) > PullReach)
		{
			Puller = nullptr;
			return;
		}
		if (GetPullProgress() >= 1.0f)
		{
			// pulled off. Now and then it springs straight onto the one who pulled it
			const bool bJump = FMath::FRand() < JumpToPullerChance;
			UE_LOG(Loggogameso, Log, TEXT("[FaceClinger][Server] %s pulled %s off %s%s"), *Helper->GetName(), *GetName(), *Victim->GetName(), bJump ? TEXT(", and it jumped onto them") : TEXT(""));
			ReleaseOnServer(!bJump);
			if (bJump)
			{
				LatchOnServer(Helper);
			}
		}
	}
}

void AFaceClingerMonster::StartPullOnServer(AgogamesoCharacter* Helper)
{
	if (!HasAuthority() || !ClingVictim || !Helper || Helper == ClingVictim || Puller)
	{
		return;
	}
	if (FVector::Dist(Helper->GetActorLocation(), ClingVictim->GetActorLocation()) > PullReach)
	{
		return;
	}
	Puller = Helper;
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	PullStartServerTime = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	// the puller steps up face to face with the victim, on the side the victim faces, at the puller's own height
	const FVector Ahead = ClingVictim->GetActorForwardVector().GetSafeNormal2D();
	PullSpot = ClingVictim->GetActorLocation() + Ahead * PullStanceDistance;
	PullSpot.Z = Helper->GetActorLocation().Z;
	ForceNetUpdate();
}

void AFaceClingerMonster::StopPullOnServer(AgogamesoCharacter* Helper)
{
	if (HasAuthority() && Puller && Puller == Helper)
	{
		Puller = nullptr;
		ForceNetUpdate();
	}
}

float AFaceClingerMonster::GetPullProgress() const
{
	if (!Puller)
	{
		return 0.0f;
	}
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const double Now = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	return FMath::Clamp(float(Now - PullStartServerTime) / FMath::Max(PullTime, 0.1f), 0.0f, 1.0f);
}

float AFaceClingerMonster::GetPullElapsed() const
{
	if (!Puller)
	{
		return 0.0f;
	}
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const double Now = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	return FMath::Max(0.0f, float(Now - PullStartServerTime));
}

float AFaceClingerMonster::GetPullTug() const
{
	if (!Puller)
	{
		return 0.0f;
	}
	const float Elapsed = GetPullElapsed();
	// each yank: a sharp jerk back over the first part of the beat, then easing forward again to brace for the next
	const float Beat = FMath::Frac(Elapsed * PullTugRate);
	const float Yank = Beat < 0.18f ? FMath::SmoothStep(0.0f, 0.18f, Beat) : 1.0f - FMath::SmoothStep(0.18f, 1.0f, Beat);
	const float Strength = FMath::Lerp(PullTugStartStrength, 1.0f, GetPullProgress());
	// no yanking until the hands have a hold
	return Yank * Strength * FMath::SmoothStep(PullGripTime, PullGripTime * 1.5f, Elapsed);
}

float AFaceClingerMonster::GetPullLift() const
{
	if (!Puller)
	{
		return 0.0f;
	}
	return PullLift * GetPullProgress() + PullTugLift * GetPullTug();
}

bool AFaceClingerMonster::GetGripPoints(FVector& OutA, FVector& OutB) const
{
	if (!ClingVictim || !MaskMesh->IsVisible())
	{
		return false;
	}
	const FTransform Mask = MaskMesh->GetComponentTransform();
	const FVector Lift(0.0f, GetPullLift(), 0.0f);
	OutA = Mask.TransformPosition(PullGripPoint + Lift);
	OutB = Mask.TransformPosition(FVector(-PullGripPoint.X, PullGripPoint.Y, PullGripPoint.Z) + Lift);
	return true;
}

bool AFaceClingerMonster::GetMaskAxes(FVector& OutFront, FVector& OutAcross, FVector& OutUp) const
{
	if (!ClingVictim || !MaskMesh->IsVisible())
	{
		return false;
	}
	// the mask's back (-Y) is on the face, so its front faces +Y
	const FQuat Turn = MaskMesh->GetComponentQuat();
	OutFront = Turn.RotateVector(FVector::YAxisVector);
	OutAcross = Turn.RotateVector(FVector::XAxisVector);
	OutUp = Turn.RotateVector(FVector::ZAxisVector);
	return true;
}

void AFaceClingerMonster::OnRep_ClingVictim()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	MaskMesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	if (!ClingVictim)
	{
		// invisible again
		MaskMesh->SetVisibility(false);
		MaskMesh->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		return;
	}

	LatchLocalTime = GetWorld()->GetTimeSeconds();
	MaskMesh->SetVisibility(true);
	PlaceMaskOnVictim();
	NextGiggleTime = GetWorld()->GetTimeSeconds() + 0.3f;
}

void AFaceClingerMonster::UpdateGiggle()
{
	const bool bActive = ClingVictim || GetState() == EMonsterState::Linger;
	const float Now = GetWorld()->GetTimeSeconds();
	if (!bActive || Now < NextGiggleTime)
	{
		return;
	}
	NextGiggleTime = Now + FMath::FRandRange(GiggleInterval.X, GiggleInterval.Y);
	USoundBase* GiggleSound = GiggleSounds.Num() > 0 ? GiggleSounds[FMath::RandRange(0, GiggleSounds.Num() - 1)].Get() : nullptr;
	if (GiggleSound)
	{
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(GiggleRadius);
		UGameplayStatics::PlaySoundAtLocation(this, GiggleSound, MaskMesh->IsVisible() ? MaskMesh->GetComponentLocation() : GetActorLocation(),
			1.0f, FMath::FRandRange(0.9f, 1.15f), 0.0f, Attenuation);
	}
}

void AFaceClingerMonster::UpdateMaskPose(float DeltaTime)
{
	if (!MaskMesh->GetSkinnedAsset() || RestPose.Num() == 0 || MaskMesh->BoneSpaceTransforms.Num() != RestPose.Num())
	{
		return;
	}
	const FReferenceSkeleton& Skeleton = MaskMesh->GetSkinnedAsset()->GetRefSkeleton();
	const float Now = GetWorld()->GetTimeSeconds();
	TArray<FTransform> Pose = RestPose;
	auto Turn = [&](int32 Bone, const FVector& Axis, float Degrees)
	{
		if (Pose.IsValidIndex(Bone) && !FMath::IsNearlyZero(Degrees))
		{
			TurnPoseBone(Skeleton, Pose, Bone, FQuat(Axis, FMath::DegreesToRadians(Degrees)));
		}
	};

	// being pulled: the whole mask peels off the face (+Y) and the legs clutch harder round the head to hang on
	const float Lift = GetPullLift();
	const float Clutch = PullLegClutch * FMath::Clamp(Lift / FMath::Max(PullLift + PullTugLift, 0.1f), 0.0f, 1.0f);

	// legs: curled in round the head, writhing out of step with each other, each jerking now and then
	for (FLegState& Leg : Legs)
	{
		if (Now >= Leg.NextTwitchTime)
		{
			Leg.TwitchStart = Now;
			Leg.NextTwitchTime = Now + FMath::FRandRange(0.4f, 2.5f);
		}
		const float SinceTwitch = Now - Leg.TwitchStart;
		const float Twitch = SinceTwitch < 0.05f ? SinceTwitch / 0.05f : FMath::Max(0.0f, 1.0f - (SinceTwitch - 0.05f) / 0.2f);
		const float Wave = FMath::Sin(Now * LegWritheRate * 2.0f * PI + Leg.Phase);
		const float Wave2 = FMath::Sin(Now * LegWritheRate * 3.1f * PI + Leg.Phase * 1.7f);
		Turn(Leg.Bones[0], Leg.CurlAxis, LegGripCurl * 0.5f + LegWrithe * Wave - LegTwitch * Twitch + Clutch * 0.6f);
		Turn(Leg.Bones[0], Leg.SwayAxis, LegWrithe * 0.5f * Wave2);
		Turn(Leg.Bones[1], Leg.CurlAxis, LegGripCurl * 0.6f + LegWrithe * 0.8f * Wave2 + LegTwitch * 0.6f * Twitch + Clutch * 0.4f);
		Turn(Leg.Bones[2], Leg.CurlAxis, LegGripCurl * 0.4f + LegWrithe * 0.6f * FMath::Sin(Now * LegWritheRate * 4.3f * PI + Leg.Phase * 2.3f));
	}

	// eyes, each on its own: snap to a side, a corner or the middle, tremble there, snap again
	static const FVector2D Directions[] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {0.7f, 0.7f}, {-0.7f, 0.7f}, {0.7f, -0.7f}, {-0.7f, -0.7f} };
	for (FEyeState& Eye : Eyes)
	{
		if (Now >= Eye.NextMoveTime)
		{
			Eye.Target = FMath::FRand() < EyeCentreChance ? FVector2D::ZeroVector : Directions[FMath::RandRange(0, 7)] * EyeDartAngle * FMath::FRandRange(0.7f, 1.0f);
			Eye.NextMoveTime = Now + FMath::FRandRange(EyeHoldTime.X, EyeHoldTime.Y);
		}
		// a dart takes a few hundredths of a second
		Eye.Look = FMath::Vector2DInterpTo(Eye.Look, Eye.Target, DeltaTime, 35.0f);
		const FVector2D Shake(FMath::FRandRange(-EyeTremble, EyeTremble), FMath::FRandRange(-EyeTremble, EyeTremble));
		const FVector2D Look = Eye.Look + Shake;
		// the eye looks along -Y: turning about Z swings it sideways, about X up and down
		Turn(Eye.Bone, FVector::ZAxisVector, Look.X);
		Turn(Eye.Bone, FVector::XAxisVector, Look.Y);
	}

	// jaw: bouts of teeth clacking together, then trembling half shut
	if (Now >= JawModeUntil)
	{
		bJawChattering = !bJawChattering || FMath::FRand() < 0.3f;
		JawModeUntil = Now + (bJawChattering ? FMath::FRandRange(0.5f, 1.4f) : FMath::FRandRange(0.4f, 1.0f));
	}
	const float Jaw = bJawChattering
		? JawChatterAngle * FMath::Abs(FMath::Sin(Now * JawChatterRate * PI))
		: JawChatterAngle * 0.25f + FMath::FRandRange(-JawTremble, JawTremble);
	// negative about X swings the lower jaw out towards the face it covers
	Turn(JawBone, FVector::XAxisVector, -Jaw);

	if (Lift > 0.0f)
	{
		for (FTransform& Bone : Pose) Bone.AddToTranslation(FVector(0.0f, Lift, 0.0f));
	}

	// the leap: flies in from where it jumped, then shudders on
	const float SinceLatch = Now - LatchLocalTime;
	if (SinceLatch < LeapTime && ClingVictim && !ClingVictim->IsLocallyControlled())
	{
		const float Alpha = FMath::SmoothStep(0.0f, 1.0f, SinceLatch / LeapTime);
		const FVector Offset = (FVector(LeapFrom) - MaskMesh->GetComponentLocation()) * (1.0f - Alpha);
		const FTransform Component = MaskMesh->GetComponentTransform();
		const FVector LocalOffset = Component.InverseTransformVector(Offset);
		for (FTransform& Bone : Pose) Bone.AddToTranslation(LocalOffset);
	}

	for (int32 Bone = 0; Bone < Pose.Num(); ++Bone)
	{
		const int32 Parent = Skeleton.GetParentIndex(Bone);
		MaskMesh->BoneSpaceTransforms[Bone] = Parent == INDEX_NONE ? Pose[Bone] : Pose[Bone].GetRelativeTransform(Pose[Parent]);
	}
	MaskMesh->MarkRefreshTransformDirty();
}
