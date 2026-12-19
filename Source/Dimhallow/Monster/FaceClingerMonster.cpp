#include "Monster/FaceClingerMonster.h"
#include "DimhallowCharacter.h"
#include "Dimhallow.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Monster/HealthComponent.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "UObject/ConstructorHelpers.h"

AFaceClingerMonster::AFaceClingerMonster()
{
	// 죽일 수 없는 괴물이라 팔 시체도 없습니다
	CorpseValue = 0;
	// 휘둘러 공격하는 괴물이 아니라 맞아도 되받아치지 않습니다
	bSwingBackWhenHit = false;
	// a small thing crawling low; players walk straight through it so they can't bump into what they can't see
	SetBaseCapsuleSize(18.0f, 14.0f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	BaseEyeHeight = 8.0f;

	// the body is posed by hand, bone by bone; the base's animated body stays empty
	MaskFillLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MaskFillLight"));
	MaskFillLight->SetupAttachment(GetCapsuleComponent());
	MaskFillLight->SetIntensityUnits(ELightUnits::Candelas);
	MaskFillLight->SetAttenuationRadius(45.0f);
	MaskFillLight->SetCastShadows(false);
	MaskFillLight->SetVisibility(false);
	MaskMesh = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("MaskMesh"));
	MaskMesh->SetupAttachment(GetCapsuleComponent());
	MaskMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MaskMesh->SetCastShadow(false);
	MaskMesh->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Body(TEXT("/Game/Monster/FaceClinger/SK_FaceClinger.SK_FaceClinger"));
	if (Body.Succeeded()) MaskMesh->SetSkinnedAssetAndUpdate(Body.Object);

	// it moves without footsteps; only the giggle gives it away
	MoveSound = nullptr;
	FootstepSounds.Reset();
	static ConstructorHelpers::FObjectFinder<USoundBase> Near1(TEXT("/Game/Audio/Monster/FaceClinger/FC_Near_01.FC_Near_01"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Near2(TEXT("/Game/Audio/Monster/FaceClinger/FC_Near_02.FC_Near_02"));
	if (Near1.Succeeded()) GiggleSounds.Add(Near1.Object);
	if (Near2.Succeeded()) GiggleSounds.Add(Near2.Object);
	static ConstructorHelpers::FObjectFinder<USoundBase> Cling1(TEXT("/Game/Audio/Monster/FaceClinger/FC_Cling_01.FC_Cling_01"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Cling2(TEXT("/Game/Audio/Monster/FaceClinger/FC_Cling_02.FC_Cling_02"));
	static ConstructorHelpers::FObjectFinder<USoundBase> ClingLoop(TEXT("/Game/Audio/Monster/FaceClinger/FC_ClingLoop.FC_ClingLoop"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Execute1(TEXT("/Game/Audio/Monster/FaceClinger/FC_Execute_01.FC_Execute_01"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Execute2(TEXT("/Game/Audio/Monster/FaceClinger/FC_Execute_02.FC_Execute_02"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Pull(TEXT("/Game/Audio/Monster/FaceClinger/FC_Pull.FC_Pull"));
	// it lands on the face with the same wet start as the light seeker's kill
	static ConstructorHelpers::FObjectFinder<USoundBase> Latch(TEXT("/Game/Audio/Monster/LightSeeker/LS_Execute.LS_Execute"));
	if (Cling1.Succeeded()) ClingSounds.Add(Cling1.Object);
	if (Cling2.Succeeded()) ClingSounds.Add(Cling2.Object);
	if (ClingLoop.Succeeded()) ClingLoopSound = ClingLoop.Object;
	if (Execute1.Succeeded()) ExecuteSounds.Add(Execute1.Object);
	if (Execute2.Succeeded()) ExecuteSounds.Add(Execute2.Object);
	if (Pull.Succeeded()) PullSound = Pull.Object;
	if (Latch.Succeeded()) LatchSound = Latch.Object;

	// blood for the execution: plain drops drawn in world space, so they fly and lie where they land whatever the mask does
	BloodDrops = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("BloodDrops"));
	BloodDrops->SetupAttachment(GetCapsuleComponent());
	BloodDrops->SetUsingAbsoluteLocation(true);
	BloodDrops->SetUsingAbsoluteRotation(true);
	BloodDrops->SetUsingAbsoluteScale(true);
	BloodDrops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BloodDrops->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Drop(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Drop.Succeeded()) BloodDrops->SetStaticMesh(Drop.Object);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> DropMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (DropMaterial.Succeeded()) BloodDrops->SetMaterial(0, DropMaterial.Object);
	for (int32 Index = 1; Index <= 3; ++Index)
	{
		const FString Path = FString::Printf(TEXT("/Game/Audio/Monster/FaceClinger/FC_BloodSpurt_%02d.FC_BloodSpurt_%02d"), Index, Index);
		ConstructorHelpers::FObjectFinder<USoundBase> Spurt(*Path);
		if (Spurt.Succeeded()) BloodSpurtSounds.Add(Spurt.Object);
	}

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
	DOREPLIFETIME(AFaceClingerMonster, Holder);
	DOREPLIFETIME(AFaceClingerMonster, HeldStartServerTime);
	DOREPLIFETIME(AFaceClingerMonster, HopFrom);
	DOREPLIFETIME(AFaceClingerMonster, HopTo);
	DOREPLIFETIME(AFaceClingerMonster, HopStartServerTime);
	DOREPLIFETIME(AFaceClingerMonster, CurrentClingDownTime);
	DOREPLIFETIME(AFaceClingerMonster, ClingStartServerTime);
	DOREPLIFETIME(AFaceClingerMonster, ExecuteStartServerTime);
}

void AFaceClingerMonster::BeginPlay()
{
	Super::BeginPlay();

	// the base's stand-in cylinder shows when there is no animated body; this one is never seen
	TArray<UStaticMeshComponent*> Statics;
	GetComponents(Statics);
	for (UStaticMeshComponent* Static : Statics) if (Static != BloodDrops) Static->SetVisibility(false);
	BloodDrops->SetWorldTransform(FTransform::Identity);
	if (UMaterialInstanceDynamic* BloodMaterial = BloodDrops->CreateDynamicMaterialInstance(0))
	{
		BloodMaterial->SetVectorParameterValue(TEXT("Color"), BloodColor);
	}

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
	StopClingSounds();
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
	bMaskOnCamera = ClingVictim->GetFirstPersonViewer() && !ClingVictim->IsShowingOwnBody() && ClingVictim->GetFirstPersonCameraComponent();
	if (bMaskOnCamera)
	{
		// on the victim's own screen it sits just in front of the eyes, its inner face filling the view.
		// The camera looks along +X, so the mask's +Y points ahead
		MaskMesh->AttachToComponent(ClingVictim->GetFirstPersonCameraComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		MaskMesh->SetRelativeLocationAndRotation(FVector(ViewDistance, 0.0f, 0.0f), FRotator(0.0f, -90.0f, 0.0f));
		// lit evenly from just behind the eyes, so looking up at a dark sky or down at the ground doesn't darken it
		MaskFillLight->AttachToComponent(ClingVictim->GetFirstPersonCameraComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		MaskFillLight->SetRelativeLocation(FVector(-2.0f, 0.0f, 2.0f));
		MaskFillLight->SetIntensity(MaskFillIntensity);
		MaskFillLight->SetVisibility(true);
	}
	else if (USkeletalMeshComponent* Body = ClingVictim->GetMesh())
	{
		MaskFillLight->SetVisibility(false);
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
	// 죽은 몸은 쓰러진 채로 아무것도 하지 않습니다
	if (IsDead()) return;

	if (HasAuthority())
	{
		TickClingOnServer();
	}

	if (GetNetMode() != NM_DedicatedServer)
	{
		UpdateGiggle();
		UpdateClingSounds();
		if (ClingVictim)
		{
			// the victim switching between their own eyes and a view of their body (third person, spectating), or a spectator here starting or
			// stopping to watch them, moves the mask between the camera and the head
			if (bMaskOnCamera != (ClingVictim->GetFirstPersonViewer() && !ClingVictim->IsShowingOwnBody()))
			{
				PlaceMaskOnVictim();
			}
			if (bMaskOnCamera)
			{
				// as time runs out it creeps closer over the victim's eyes
				float Dread, Frenzy;
				GetOwnViewDread(Dread, Frenzy);
				float Distance = FMath::Lerp(ViewDistance, DreadViewDistance, FMath::SmoothStep(0.0f, 1.0f, Dread));
				// the execution: it rams in towards the eyes and keeps shuddering there
				const float Execute = GetExecuteProgress();
				if (Execute >= 0.0f)
				{
					const float SinceStart = Execute * ExecuteTime;
					Distance -= ExecuteRamDistance * FMath::SmoothStep(0.0f, 1.0f, SinceStart / ExecuteRamTime) + FMath::FRandRange(0.0f, 0.6f);
				}
				MaskMesh->SetRelativeLocation(FVector(Distance, 0.0f, 0.0f));
			}
			UpdateMaskPose(DeltaTime);
		}
		else if (Holder || IsHopping())
		{
			// pulled off: thrashing in the puller's hands, or hopping down off them
			PlaceMaskOffFace();
			UpdateMaskPose(DeltaTime);
		}
		else if (MaskMesh->IsVisible())
		{
			// landed from the hop (or the hold ended without one): invisible again
			MaskMesh->SetVisibility(false);
			MaskMesh->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		}
		UpdateMaskWrithe(DeltaTime);
		UpdateBlood(DeltaTime);
	}
}

double AFaceClingerMonster::ServerNow() const
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

float AFaceClingerMonster::GetClingProgress() const
{
	if (!ClingVictim || CurrentClingDownTime <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Clamp(static_cast<float>((ServerNow() - ClingStartServerTime) / CurrentClingDownTime), 0.0f, 1.0f);
}

void AFaceClingerMonster::GetOwnViewDread(float& OutDread, float& OutFrenzy) const
{
	OutDread = 0.0f;
	OutFrenzy = 0.0f;
	// only the victim, looking out through the mask, sees time running out; everyone else sees it as before
	if (!ClingVictim || !bMaskOnCamera)
	{
		return;
	}
	const float Progress = GetClingProgress();
	const float FrenzyStart = FMath::Max(FrenzyStartProgress, DreadStartProgress);
	OutDread = FMath::Clamp((Progress - DreadStartProgress) / FMath::Max(FrenzyStart - DreadStartProgress, KINDA_SMALL_NUMBER), 0.0f, 1.0f);
	OutFrenzy = FMath::Clamp((Progress - FrenzyStart) / FMath::Max(1.0f - FrenzyStart, KINDA_SMALL_NUMBER), 0.0f, 1.0f);
}

float AFaceClingerMonster::GetExecuteProgress() const
{
	if (!IsKillingVictim())
	{
		return -1.0f;
	}
	return FMath::Clamp(static_cast<float>((ServerNow() - ExecuteStartServerTime) / FMath::Max(ExecuteTime, 0.1f)), 0.0f, 1.0f);
}

bool AFaceClingerMonster::GetOwnViewExecuteGain(float FromGreenBlue, FVector2D& OutRedAndGreenBlue) const
{
	const float Execute = GetExecuteProgress();
	if (!bMaskOnCamera || Execute < 0.0f)
	{
		return false;
	}
	// the view floods red, then the red sinks into black
	const float GreenBlue = FMath::Lerp(FromGreenBlue, 0.0f, FMath::SmoothStep(0.0f, ExecuteRedShare, Execute));
	const float Light = 1.0f - FMath::SmoothStep(ExecuteBlackShare, 1.0f, Execute);
	OutRedAndGreenBlue = FVector2D(Light, GreenBlue * Light);
	return true;
}

void AFaceClingerMonster::UpdateBlood(float DeltaTime)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const float Execute = GetExecuteProgress();
	const float SinceStart = Execute >= 0.0f ? Execute * ExecuteTime : -1.0f;

	// spurts from the moment the mask rams in, until it lets go: every so often a few thick jets gush out for a moment
	if (bBloodSpurts && SinceStart >= ExecuteRamTime * 0.6f && Now >= NextSpurtTime && ClingVictim)
	{
		NextSpurtTime = Now + FMath::FRandRange(BloodSpurtInterval.X, BloodSpurtInterval.Y);
		SpurtUntil = Now + BloodSpurtLength;
		if (BloodSpurtSounds.Num() > 0)
		{
			PlayMaskSound(BloodSpurtSounds[FMath::RandRange(0, BloodSpurtSounds.Num() - 1)], FMath::FRandRange(0.7f, 1.0f), 0.15f);
		}
		Jets.Reset();
		const int32 JetCount = FMath::RandRange(FMath::Max(BloodJetsPerSpurt.X, 1), FMath::Max(BloodJetsPerSpurt.X, BloodJetsPerSpurt.Y));
		for (int32 Index = 0; Index < JetCount; ++Index)
		{
			FBloodJet& Jet = Jets.AddDefaulted_GetRef();
			Jet.Angle = FMath::FRandRange(0.0f, 2.0f * PI);
			Jet.Speed = FMath::FRandRange(BloodSpeed.X, BloodSpeed.Y);
		}
		// the floor below them, for the drops to land on
		const FVector Feet = ClingVictim->GetActorLocation();
		SpurtFloorZ = Feet.Z - ClingVictim->GetSimpleCollisionHalfHeight();
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(FaceClingerBlood), false, ClingVictim);
		Params.AddIgnoredActor(this);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Feet, Feet - FVector(0.0f, 0.0f, 400.0f), ECC_Visibility, Params))
		{
			SpurtFloorZ = Hit.ImpactPoint.Z;
		}
	}

	// on the victim's own screen the mask fills the view, and the drops would only burst in front of their eyes
	if (Now < SpurtUntil && ClingVictim && !bMaskOnCamera)
	{
		const FTransform Mask = MaskMesh->GetComponentTransform();
		// each jet comes from between the rim and the face, out sideways, away from the face (+Y) and a little up, weakening as it ends
		const float Left = FMath::Clamp((SpurtUntil - Now) / FMath::Max(BloodSpurtLength, 0.02f), 0.0f, 1.0f);
		for (FBloodJet& Jet : Jets)
		{
			const FVector Radial(FMath::Cos(Jet.Angle), 0.0f, FMath::Sin(Jet.Angle) * 1.2f);
			const FVector From = Mask.TransformPosition(Radial * BloodRimRadius + FVector(0.0f, -2.0f, 0.0f));
			const FVector Out = Mask.TransformVectorNoScale((Radial + FVector(0.0f, 0.7f, 0.0f)).GetSafeNormal());
			Jet.Owed += BloodDropsPerSecond * DeltaTime;
			for (; Jet.Owed >= 1.0f; Jet.Owed -= 1.0f)
			{
				FBloodDrop& Drop = Blood.AddDefaulted_GetRef();
				Drop.Location = From + FMath::VRand() * 0.8f;
				// most run in the stream; a few break off as a fine spray round it
				const bool bSpray = FMath::FRand() < BloodSprayShare;
				const FVector Direction = (Out + FMath::VRand() * (bSpray ? BloodSpraySpread : BloodJetSpread) + FVector(0.0f, 0.0f, 0.2f)).GetSafeNormal();
				Drop.Velocity = Direction * Jet.Speed * FMath::Lerp(0.55f, 1.0f, Left) * FMath::FRandRange(0.85f, 1.1f) + ClingVictim->GetVelocity();
				Drop.Size = FMath::FRandRange(BloodDropSize.X, BloodDropSize.Y) * (bSpray ? 0.5f : 1.0f);
				Drop.FloorZ = SpurtFloorZ;
				Drop.BornAt = Now;
				Drop.Life = FMath::FRandRange(BloodMistLife.X, BloodMistLife.Y);
			}
		}
	}

	if (Blood.Num() == 0)
	{
		return;
	}

	// fly under gravity
	BloodDrops->ClearInstances();
	TArray<FTransform> Instances;
	Instances.Reserve(Blood.Num());
	for (int32 Index = Blood.Num() - 1; Index >= 0; --Index)
	{
		FBloodDrop& Drop = Blood[Index];
		// a fine mist: the air brakes it hard, so it bursts out, hangs and drifts down, and is gone in a moment
		if (Now - Drop.BornAt >= Drop.Life)
		{
			Blood.RemoveAtSwap(Index);
			continue;
		}
		Drop.Velocity *= FMath::Exp(-BloodDrag * DeltaTime);
		Drop.Velocity.Z -= 980.0f * DeltaTime;
		Drop.Location += Drop.Velocity * DeltaTime;
		// soaks away once it reaches the ground
		if (Drop.Location.Z <= Drop.FloorZ)
		{
			Blood.RemoveAtSwap(Index);
			continue;
		}
		// the sphere is a metre across. A drop is drawn as a streak along its flight, as long as the way it travels in a moment,
		// centred half a streak back so it trails behind the drop, and shrinking away towards the end of its life in the air
		const float Scale = Drop.Size * 0.01f;
		const float Fade = FMath::Clamp((Drop.BornAt + Drop.Life - Now) / FMath::Max(Drop.Life * 0.4f, 0.01f), 0.0f, 1.0f);
		const float Width = Scale * Fade;
		const float Length = FMath::Clamp(Drop.Velocity.Size() * BloodStreakTime, Drop.Size, BloodStreakMaxLength) * Fade;
		const FVector Back = Drop.Velocity.GetSafeNormal() * (Length * 0.5f);
		Instances.Emplace(Drop.Velocity.Rotation(), Drop.Location - Back, FVector(Length * 0.01f, Width, Width));
	}
	BloodDrops->AddInstances(Instances, false, true);
}

float AFaceClingerMonster::GetDreadTempo() const
{
	float Dread, Frenzy;
	GetOwnViewDread(Dread, Frenzy);
	return FMath::Lerp(FMath::Lerp(1.0f, DreadTempo, Dread), FrenzyTempo, Frenzy);
}

FTransform AFaceClingerMonster::GetHeldTransform() const
{
	if (!Holder)
	{
		return GetActorTransform();
	}
	// held out in front at chest height, its front (+Y) still facing the one who pulled it off, its top up
	const FVector Ahead = Holder->GetActorForwardVector().GetSafeNormal2D();
	const FVector Location = Holder->GetPawnViewLocation() + Ahead * HeldOffset.X - FVector::UpVector * HeldOffset.Y;
	return FTransform(FRotationMatrix::MakeFromYZ(-Ahead, FVector::UpVector).ToQuat(), Location);
}

bool AFaceClingerMonster::IsHopping() const
{
	return HopStartServerTime >= 0.0 && ServerNow() - HopStartServerTime < HopTime;
}

bool AFaceClingerMonster::IsFrighteningToSee() const
{
	return Super::IsFrighteningToSee() && MaskMesh && MaskMesh->IsVisible();
}

void AFaceClingerMonster::PlaceMaskOffFace()
{
	if (!MaskMesh->IsVisible() || MaskMesh->GetAttachParent())
	{
		MaskMesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		MaskMesh->SetVisibility(true);
	}
	const double Now = ServerNow();
	if (Holder)
	{
		// thrashing: quick jerks every way and sharp twists, now and then a violent spasm
		const FTransform Held = GetHeldTransform();
		const float T = float(Now - HeldStartServerTime);
		const float Spasm = 1.0f + 1.5f * FMath::Pow(FMath::Max(0.0f, FMath::Sin(T * 5.3f)), 4.0f);
		const float A = FMath::Sin(T * 17.0f), B = FMath::Sin(T * 23.0f + 1.3f), C = FMath::Sin(T * 11.0f + 2.1f);
		const FVector Shake = FVector(A, 0.35f * C, 0.7f * B) * HeldShake * Spasm;
		const FQuat Twist = FRotator(B * HeldTwist * 0.5f, C * HeldTwist * 0.6f, A * HeldTwist).Quaternion();
		MaskMesh->SetWorldLocationAndRotation(Held.TransformPosition(Shake), Held.GetRotation() * FQuat::Slerp(FQuat::Identity, Twist, FMath::Min(Spasm, 1.5f) / 1.5f));
		return;
	}
	// the hop: an arc down to the landing spot, turning over in the air to land back down and legs first, like a crab
	const float Alpha = FMath::Clamp(float(Now - HopStartServerTime) / FMath::Max(HopTime, 0.05f), 0.0f, 1.0f);
	const FVector From(HopFrom), To(HopTo);
	FVector Travel = (To - From).GetSafeNormal2D();
	if (Travel.IsNearlyZero()) Travel = FVector::ForwardVector;
	const FVector Location = FMath::Lerp(From, To + FVector(0.0f, 0.0f, 6.0f), Alpha) + FVector::UpVector * (HopHeight * 4.0f * Alpha * (1.0f - Alpha));
	const FQuat Start = FRotationMatrix::MakeFromYZ(-Travel.RotateAngleAxis(90.0f, FVector::UpVector), FVector::UpVector).ToQuat();
	const FQuat Landed = FRotationMatrix::MakeFromYZ(FVector::UpVector, Travel).ToQuat();
	MaskMesh->SetWorldLocationAndRotation(Location, FQuat::Slerp(Start, Landed, FMath::SmoothStep(0.0f, 0.6f, Alpha)));
}

void AFaceClingerMonster::UpdateMaskWrithe(float DeltaTime)
{
	if (!MaskMaterial)
	{
		return;
	}
	float Target = 0.0f;
	const bool bOffFace = !ClingVictim && (Holder || IsHopping());
	if (ClingVictim)
	{
		Target = Puller ? MaskWritheWhilePulled : MaskWrithe;
		if (bMaskOnCamera) Target *= MaskWritheOwnViewScale;
	}
	else if (bOffFace)
	{
		// torn off and thrashing: the hardest writhing of all
		Target = MaskWritheWhilePulled * 1.2f;
	}
	// hidden, it can stop at once; shown, it swells into writhing as it settles
	CurrentWrithe = ClingVictim || bOffFace ? FMath::FInterpConstantTo(CurrentWrithe, Target, DeltaTime, MaskWritheChangeRate) : 0.0f;
	MaskMaterial->SetScalarParameterValue(TEXT("Writhe"), CurrentWrithe);
}

void AFaceClingerMonster::UpdateState()
{
	const float Now = GetWorld()->GetTimeSeconds();

	// on a face, or torn off and thrashing in someone's hands: everything happens in TickClingOnServer.
	// (Without this it would pick a target while held and leap straight back onto the face it was just pulled off)
	if (ClingVictim || Holder)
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
	ADimhallowCharacter* Target = StalkTarget.Get();
	auto Usable = [](const ADimhallowCharacter* Player)
	{
		return Player && Player->CanPlay() && !Player->IsDowned() && !Player->IsBeingExecuted() && !Player->GetClingingMask();
	};
	TArray<APawn*> Visible;
	GetVisiblePlayers(Visible);
	// someone who slipped behind a closed door out of sight is let go; it never pounds on doors, it just wanders off
	if (!Usable(Target) || (!Visible.Contains(Target) && (FVector::Dist(GetActorLocation(), Target->GetActorLocation()) > SightRange
		|| FindDoorInto(Target->GetActorLocation()))))
	{
		Target = nullptr;
		float Best = TNumericLimits<float>::Max();
		for (APawn* Pawn : Visible)
		{
			ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(Pawn);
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
		UE_LOG(LogDimhallow, Verbose, TEXT("[FaceClinger][Server] %s leap roll at %.0f cm, clear %d (%s): %s"), *GetName(), Distance, bClear, *GetNameSafe(Hit.GetActor()), bLeap ? TEXT("leap") : TEXT("wait"));
		if (bLeap)
		{
			LatchOnServer(Target);
		}
	}
}

void AFaceClingerMonster::LatchOnServer(ADimhallowCharacter* Victim)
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
	ClingStartServerTime = ServerNow();
	ExecuteStartServerTime = -1.0;
	StartClingClock(Victim, ClingDownTime);
	Puller = nullptr;
	Holder = nullptr;
	HopStartServerTime = -1.0;

	// rides along with the victim from now on, out of everyone's way
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetActorLocation(Victim->GetActorLocation());

	ClingVictim = Victim;
	Victim->SetClingingMaskOnServer(this);
	OnRep_ClingVictim();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[FaceClinger][Server] %s latched onto %s"), *GetName(), *Victim->GetName());
}

void AFaceClingerMonster::ReleaseOnServer(bool bRunOff)
{
	ADimhallowCharacter* Victim = ClingVictim;
	if (!HasAuthority() || !Victim)
	{
		return;
	}

	Victim->SetClingingMaskOnServer(nullptr);
	ClingVictim = nullptr;
	Puller = nullptr;
	ExecuteStartServerTime = -1.0;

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
		RunOffOnServer(Victim->GetActorLocation());
	}
	UE_LOG(LogDimhallow, Log, TEXT("[FaceClinger][Server] %s came off %s%s"), *GetName(), *Victim->GetName(), bRunOff ? TEXT(", running off") : TEXT(""));
}

void AFaceClingerMonster::RunOffOnServer(const FVector& Away)
{
	// invisible again, it scuttles off and leaves everyone alone for a while
	RestUntil = GetWorld()->GetTimeSeconds() + RestTime;
	SetState(EMonsterState::Flee);
	FVector Dir = (GetActorLocation() - Away).GetSafeNormal2D();
	if (Dir.IsNearlyZero()) Dir = -GetActorForwardVector();
	for (const float Yaw : { 0.0f, 40.0f, -40.0f, 90.0f, -90.0f, 180.0f })
	{
		FVector Goal = GetActorLocation() + Dir.RotateAngleAxis(Yaw, FVector::UpVector) * FleeDistance;
		if (ProjectToNav(Goal, FVector(1500.0f, 1500.0f, 1000.0f)) && MoveToward(Goal, FleeSpeed))
		{
			break;
		}
	}
}

void AFaceClingerMonster::PullOffIntoHandsOnServer(ADimhallowCharacter* Helper)
{
	ADimhallowCharacter* Victim = ClingVictim;
	if (!HasAuthority() || !Victim || !Helper)
	{
		return;
	}
	// off the face and into the puller's hands, where it thrashes before it hops off or springs onto them.
	// The one it came off staggers back a little with the jolt
	Victim->SetClingingMaskOnServer(nullptr);
	Victim->StaggerBackOnServer(Helper->GetActorLocation());
	ClingVictim = nullptr;
	Puller = nullptr;
	Holder = Helper;
	HeldStartServerTime = ServerNow();
	HopStartServerTime = -1.0;
	bHoldEndsOnHolder = FMath::FRand() < JumpToPullerChance;
	OnRep_ClingVictim();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[FaceClinger][Server] %s pulled %s off %s, struggling in their hands%s"), *Helper->GetName(), *GetName(), *Victim->GetName(),
		bHoldEndsOnHolder ? TEXT(" (will jump onto them)") : TEXT(""));
}

void AFaceClingerMonster::EndHoldOnServer()
{
	ADimhallowCharacter* Held = Holder;
	if (!HasAuthority() || !Held)
	{
		Holder = nullptr;
		return;
	}
	const FTransform From = GetHeldTransform();
	Holder = nullptr;

	// springs from the hands straight onto the holder's face, and brings them down sooner than the first time
	if (bHoldEndsOnHolder && IsValid(Held) && Held->CanPlay() && !Held->IsDowned() && !Held->GetClingingMask())
	{
		SetActorLocation(From.GetLocation());
		LatchOnServer(Held);
		StartClingClock(Held, ClingDownTimeOnPuller);
		UE_LOG(LogDimhallow, Log, TEXT("[FaceClinger][Server] %s jumped from the hands onto %s (down in %.0f s)"), *GetName(), *Held->GetName(), CurrentClingDownTime);
		return;
	}

	// otherwise it hops down to one side, and once it lands it turns invisible and runs
	const float Side = FMath::RandBool() ? 1.0f : -1.0f;
	FVector Land = Held->GetActorLocation() + Held->GetActorRightVector() * Side * HopDistance + Held->GetActorForwardVector() * 40.0f;
	ProjectToNav(Land);
	Land.Z = Held->GetActorLocation().Z - Held->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	HopFrom = From.GetLocation();
	HopTo = Land;
	HopStartServerTime = ServerNow();
	SetActorLocation(Land + FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.0f));
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	RunOffOnServer(Held->GetActorLocation());
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[FaceClinger][Server] %s hopped off %s's hands and ran"), *GetName(), *Held->GetName());
}

void AFaceClingerMonster::StartClingClock(ADimhallowCharacter* Victim, float FullDownTime)
{
	// 남은 체력이 적을수록 빨리 쓰러집니다. 체력은 이 시간 동안 같은 빠르기로 줄어듭니다
	ClingFullDownTime = FullDownTime;
	const UHealthComponent* Health = Victim ? Victim->FindComponentByClass<UHealthComponent>() : nullptr;
	const float Share = Health && Health->GetMaxHealth() > 0.0f ? FMath::Clamp(Health->GetCurrentHealth() / Health->GetMaxHealth(), 0.0f, 1.0f) : 1.0f;
	CurrentClingDownTime = FMath::Max(FullDownTime * Share, MinClingDownTime);
	ForceNetUpdate();
}

void AFaceClingerMonster::TickClingOnServer()
{
	// pulled off and thrashing in someone's hands: let go if they can't hold it any more, otherwise wait out the struggle
	if (ADimhallowCharacter* Held = Holder)
	{
		if (!IsValid(Held) || !Held->CanPlay() || Held->IsDowned())
		{
			bHoldEndsOnHolder = false;
			EndHoldOnServer();
			return;
		}
		SetActorLocation(Held->GetActorLocation());
		if (ServerNow() - HeldStartServerTime >= HeldStruggleTime)
		{
			EndHoldOnServer();
		}
		return;
	}

	ADimhallowCharacter* Victim = ClingVictim;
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

	// the execution plays out, then they go down; the mask slips off and runs
	if (ExecuteStartServerTime >= 0.0)
	{
		if (ServerNow() - ExecuteStartServerTime >= ExecuteTime)
		{
			UE_LOG(LogDimhallow, Log, TEXT("[FaceClinger][Server] %s finished off %s"), *GetName(), *Victim->GetName());
			ReleaseOnServer(true);
			Victim->DownPlayer();
		}
		return;
	}

	// 붙어 있는 동안 체력을 조금씩 빨아먹습니다. 다 빨아먹는 순간(시계가 다 되는 순간) 처형하고, 그 전에 떼면 깎인 체력은 그대로 남습니다
	if (UHealthComponent* Health = Victim->FindComponentByClass<UHealthComponent>())
		Health->Drain(Health->GetMaxHealth() / FMath::Max(ClingFullDownTime, 0.01f) * GetWorld()->GetDeltaSeconds(), 1.0f);

	// long enough on the face: it kills them. A teammate still pulling just loses their grip
	if (GetWorld()->GetTimeSeconds() - ClingStartTime >= CurrentClingDownTime)
	{
		UE_LOG(LogDimhallow, Log, TEXT("[FaceClinger][Server] %s held on for %.0f s, executing %s"), *GetName(), CurrentClingDownTime, *Victim->GetName());
		Puller = nullptr;
		ExecuteStartServerTime = ServerNow();
		ForceNetUpdate();
		return;
	}

	// a teammate pulling: they have to stay close and up the whole time
	if (ADimhallowCharacter* Helper = Puller)
	{
		if (!IsValid(Helper) || !Helper->CanPlay() || Helper->IsDowned() || FVector::Dist(Helper->GetActorLocation(), Victim->GetActorLocation()) > PullReach)
		{
			Puller = nullptr;
			return;
		}
		if (GetPullProgress() >= 1.0f)
		{
			// pulled off: it thrashes in their hands for a moment, then hops away or (now and then) springs onto them
			PullOffIntoHandsOnServer(Helper);
		}
	}
}

void AFaceClingerMonster::StartPullOnServer(ADimhallowCharacter* Helper)
{
	if (!HasAuthority() || !ClingVictim || !Helper || Helper == ClingVictim || Puller || IsKillingVictim())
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

void AFaceClingerMonster::StopPullOnServer(ADimhallowCharacter* Helper)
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
	if ((!ClingVictim && !Holder) || !MaskMesh->IsVisible())
	{
		return false;
	}
	const FTransform Mask = MaskMesh->GetComponentTransform();
	const FVector Lift(0.0f, GetPullLift(), 0.0f);
	// on the victim's own screen the mask floats just in front of their eyes rather than on the head, so the hands grip it a little further
	// forward (towards the puller): the four fingers then curl over its edges into view, instead of filling the screen or poking out past it
	const FVector Grip = ClingVictim && bMaskOnCamera ? PullGripPointOwnView : PullGripPoint;
	OutA = Mask.TransformPosition(Grip + Lift);
	OutB = Mask.TransformPosition(FVector(-Grip.X, Grip.Y, Grip.Z) + Lift);
	return true;
}

bool AFaceClingerMonster::GetMaskAxes(FVector& OutFront, FVector& OutAcross, FVector& OutUp) const
{
	if ((!ClingVictim && !Holder) || !MaskMesh->IsVisible())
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
		MaskFillLight->SetVisibility(false);
		MaskMesh->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		return;
	}

	LatchLocalTime = GetWorld()->GetTimeSeconds();
	MaskMesh->SetVisibility(true);
	PlaceMaskOnVictim();
	NextGiggleTime = GetWorld()->GetTimeSeconds() + 0.3f;
	NextClingSoundTime = GetWorld()->GetTimeSeconds() + 0.8f;
	PlayMaskSound(LatchSound, 1.0f, 0.03f);
}

void AFaceClingerMonster::PlayMaskSound(USoundBase* Sound, float Volume, float PitchVariation)
{
	if (!Sound || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(GiggleRadius);
	UGameplayStatics::PlaySoundAtLocation(this, Sound, MaskMesh->IsVisible() ? MaskMesh->GetComponentLocation() : GetActorLocation(),
		FRotator::ZeroRotator, Volume * MaskSoundVolume, 1.0f + FMath::FRandRange(-PitchVariation, PitchVariation), 0.0f, Attenuation);
}

void AFaceClingerMonster::UpdateGiggle()
{
	// near a player, or wriggling in someone's hands. On a face the cling sounds take over
	const bool bActive = !ClingVictim && (Holder || GetState() == EMonsterState::Linger);
	const float Now = GetWorld()->GetTimeSeconds();
	if (!bActive || Now < NextGiggleTime || GiggleSounds.Num() == 0)
	{
		return;
	}
	// one at a time: the next waits for this one to finish
	USoundBase* GiggleSound = GiggleSounds[FMath::RandRange(0, GiggleSounds.Num() - 1)];
	PlayMaskSound(GiggleSound, 1.0f, 0.06f);
	NextGiggleTime = Now + (GiggleSound ? GiggleSound->GetDuration() : 0.0f) + FMath::FRandRange(GiggleInterval.X, GiggleInterval.Y);
}

void AFaceClingerMonster::UpdateClingSounds()
{
	const float Now = GetWorld()->GetTimeSeconds();

	// the loop runs underneath for as long as it is on a face
	if (ClingVictim && ClingLoopSound)
	{
		if (!ClingLoopAudio)
		{
			USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(this);
			Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(GiggleRadius);
			ClingLoopAudio = UGameplayStatics::SpawnSoundAttached(ClingLoopSound, MaskMesh, NAME_None, FVector::ZeroVector,
				EAttachLocation::SnapToTarget, true, ClingLoopVolume * MaskSoundVolume, 1.0f, FMath::FRandRange(0.0f, 10.0f), Attenuation, nullptr, false);
		}
		else if (!ClingLoopAudio->IsPlaying())
		{
			ClingLoopAudio->FadeIn(0.3f, ClingLoopVolume * MaskSoundVolume, FMath::FRandRange(0.0f, 10.0f));
		}
	}
	else if (ClingLoopAudio && ClingLoopAudio->IsPlaying())
	{
		ClingLoopAudio->FadeOut(0.4f, 0.0f);
	}

	// on top of it the two cries come and go at random, more and more often on the victim's own screen as time runs out
	if (ClingVictim && ClingSounds.Num() > 0 && Now >= NextClingSoundTime)
	{
		USoundBase* Sound = ClingSounds[FMath::RandRange(0, ClingSounds.Num() - 1)];
		PlayMaskSound(Sound, 1.0f, 0.08f);
		NextClingSoundTime = Now + (Sound ? Sound->GetDuration() * 0.6f : 0.0f) + FMath::FRandRange(ClingSoundInterval.X, ClingSoundInterval.Y) / GetDreadTempo();
	}

	// the kill starts with one of the execution cries
	if (ExecuteStartServerTime >= 0.0 && SoundExecuteStart < 0.0 && ExecuteSounds.Num() > 0)
	{
		PlayMaskSound(ExecuteSounds[FMath::RandRange(0, ExecuteSounds.Num() - 1)], 1.0f, 0.03f);
	}
	SoundExecuteStart = ExecuteStartServerTime;

	// tearing at it while a teammate pulls, stopped as soon as they let go
	if (Puller && ClingVictim && PullSound)
	{
		if (!IsValid(PullAudio) || !PullAudio->IsPlaying())
		{
			USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(this);
			Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(GiggleRadius);
			// destroys itself once it has finished or faded out
			PullAudio = UGameplayStatics::SpawnSoundAttached(PullSound, MaskMesh, NAME_None, FVector::ZeroVector,
				EAttachLocation::SnapToTarget, true, MaskSoundVolume, 1.0f, 0.0f, Attenuation, nullptr, true);
		}
	}
	else if (PullAudio)
	{
		if (IsValid(PullAudio)) PullAudio->FadeOut(0.25f, 0.0f);
		PullAudio = nullptr;
	}

	// jumping down out of someone's hands, it giggles as it goes
	if (bSoundWasHeld && !Holder && !ClingVictim && GiggleSounds.Num() > 0)
	{
		PlayMaskSound(GiggleSounds[FMath::RandRange(0, GiggleSounds.Num() - 1)], 1.0f, 0.06f);
		NextGiggleTime = Now + 2.0f;
	}
	bSoundWasHeld = Holder != nullptr;
}

void AFaceClingerMonster::StopClingSounds()
{
	if (ClingLoopAudio)
	{
		ClingLoopAudio->Stop();
		ClingLoopAudio = nullptr;
	}
	if (IsValid(PullAudio))
	{
		PullAudio->Stop();
		PullAudio = nullptr;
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
	// torn off (in the hands or hopping away): nothing to grip, so the legs thrash open, twice as wild and twice as fast
	const float Flail = !ClingVictim && (Holder || IsHopping()) ? 1.0f : 0.0f;
	const float Grip = 1.0f - Flail;
	const float Wild = 1.0f + Flail;
	const float Open = -HeldLegFlail * Flail;

	// on the victim's own screen, as time runs out: everything speeds up, the legs grip tighter, the eyes all turn to stare at them
	float Dread, Frenzy;
	GetOwnViewDread(Dread, Frenzy);
	const float Tempo = GetDreadTempo();
	const float Squeeze = FMath::Lerp(DreadLegCurl * Dread, FrenzyLegCurl, Frenzy);
	PoseClock += DeltaTime * Tempo;
	const float Clock = PoseClock;

	// legs: curled in round the head, writhing out of step with each other, each jerking now and then
	for (FLegState& Leg : Legs)
	{
		if (Now >= Leg.NextTwitchTime)
		{
			Leg.TwitchStart = Now;
			Leg.NextTwitchTime = Now + FMath::FRandRange(0.4f, 2.5f) / (Wild * Tempo);
		}
		const float SinceTwitch = Now - Leg.TwitchStart;
		const float Twitch = SinceTwitch < 0.05f ? SinceTwitch / 0.05f : FMath::Max(0.0f, 1.0f - (SinceTwitch - 0.05f) / 0.2f);
		const float Rate = LegWritheRate * Wild;
		const float Wave = FMath::Sin(Clock * Rate * 2.0f * PI + Leg.Phase);
		const float Wave2 = FMath::Sin(Clock * Rate * 3.1f * PI + Leg.Phase * 1.7f);
		Turn(Leg.Bones[0], Leg.CurlAxis, LegGripCurl * 0.5f * Grip + Open * 0.6f + LegWrithe * Wild * Wave - LegTwitch * Twitch + Clutch * 0.6f + Squeeze * 0.6f);
		Turn(Leg.Bones[0], Leg.SwayAxis, LegWrithe * 0.5f * Wild * Wave2);
		Turn(Leg.Bones[1], Leg.CurlAxis, LegGripCurl * 0.6f * Grip + Open * 0.4f + LegWrithe * 0.8f * Wild * Wave2 + LegTwitch * 0.6f * Twitch + Clutch * 0.4f + Squeeze * 0.4f);
		Turn(Leg.Bones[2], Leg.CurlAxis, LegGripCurl * 0.4f * Grip + Squeeze * 0.5f + LegWrithe * 0.6f * Wild * FMath::Sin(Clock * Rate * 4.3f * PI + Leg.Phase * 2.3f));
	}

	// eyes, each on its own: snap to a side, a corner or the middle, tremble there, snap again
	static const FVector2D Directions[] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {0.7f, 0.7f}, {-0.7f, 0.7f}, {0.7f, -0.7f}, {-0.7f, -0.7f} };
	for (FEyeState& Eye : Eyes)
	{
		if (Now >= Eye.NextMoveTime)
		{
			// with the dread they look at the victim (the middle) more and more often, and dart less far
			Eye.Target = FMath::FRand() < FMath::Lerp(EyeCentreChance, 1.0f, Dread) ? FVector2D::ZeroVector
				: Directions[FMath::RandRange(0, 7)] * EyeDartAngle * FMath::FRandRange(0.7f, 1.0f) * (1.0f - 0.5f * Dread);
			Eye.NextMoveTime = Now + FMath::FRandRange(EyeHoldTime.X, EyeHoldTime.Y) / Tempo;
		}
		// a dart takes a few hundredths of a second. In the frenzy all four lock onto the victim and only tremble, harder and harder
		Eye.Look = FMath::Vector2DInterpTo(Eye.Look, Eye.Target * (1.0f - Frenzy), DeltaTime, 35.0f);
		const float Tremble = FMath::Lerp(EyeTremble, FrenzyEyeTremble, Frenzy);
		const FVector2D Shake(FMath::FRandRange(-Tremble, Tremble), FMath::FRandRange(-Tremble, Tremble));
		const FVector2D Look = Eye.Look + Shake;
		// the eye looks along -Y: turning about Z swings it sideways, about X up and down
		Turn(Eye.Bone, FVector::ZAxisVector, Look.X);
		Turn(Eye.Bone, FVector::XAxisVector, Look.Y);
	}

	// jaw: bouts of teeth clacking together, then trembling half shut
	if (Now >= JawModeUntil)
	{
		bJawChattering = !bJawChattering || FMath::FRand() < 0.3f;
		JawModeUntil = Now + (bJawChattering ? FMath::FRandRange(0.5f, 1.4f) : FMath::FRandRange(0.4f, 1.0f)) / Tempo;
	}
	const float Jaw = bJawChattering
		? JawChatterAngle * FMath::Abs(FMath::Sin(Clock * JawChatterRate * PI))
		: JawChatterAngle * 0.25f + FMath::FRandRange(-JawTremble, JawTremble);
	// the execution, on the victim's own screen: the mouth gapes wide, trembling
	const float Execute = bMaskOnCamera ? GetExecuteProgress() : -1.0f;
	const float Gape = Execute >= 0.0f ? FMath::SmoothStep(0.0f, 0.3f, Execute) : 0.0f;
	const float JawNow = FMath::Lerp(Jaw, ExecuteMouthGape + FMath::FRandRange(-JawTremble, JawTremble), Gape);
	// negative about X swings the lower jaw out towards the face it covers
	Turn(JawBone, FVector::XAxisVector, -JawNow);

	// ... and the eyes crowd in towards the mouth and surge out at the victim (towards -Y)
	if (Execute >= 0.0f && Pose.IsValidIndex(JawBone))
	{
		const float Rush = FMath::SmoothStep(0.0f, 0.6f, Execute);
		const FVector Mouth = Pose[JawBone].GetLocation();
		for (const FEyeState& Eye : Eyes)
		{
			if (!Pose.IsValidIndex(Eye.Bone)) continue;
			const FVector At = Pose[Eye.Bone].GetLocation();
			const FVector Gather = FVector(Mouth.X - At.X, 0.0f, Mouth.Z - At.Z) * ExecuteEyeGather;
			Pose[Eye.Bone].SetLocation(At + (Gather + FVector(0.0f, -ExecuteEyeRush, 0.0f)) * Rush);
		}
	}

	if (Lift > 0.0f)
	{
		for (FTransform& Bone : Pose) Bone.AddToTranslation(FVector(0.0f, Lift, 0.0f));
	}

	// the leap: flies in from where it jumped, then shudders on
	const float SinceLatch = Now - LatchLocalTime;
	if (SinceLatch < LeapTime && ClingVictim && !ClingVictim->GetFirstPersonViewer())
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
