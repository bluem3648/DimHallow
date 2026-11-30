// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/WellWinchActor.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dimhallow.h"
#include "DimhallowCharacter.h"
#include "Items/ItemBase.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Monster/WellGhost.h"
#include "Net/UnrealNetwork.h"
#include "Shop/ShopRules.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AWellWinchActor::AWellWinchActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetUpdateFrequency(20.0f);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PulleyMesh(TEXT("/Game/MapGen/Modules/Well/Meshes/SM_Well_Pulley.SM_Well_Pulley"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CrankMesh(TEXT("/Game/MapGen/Modules/Well/Meshes/SM_Well_Crank.SM_Well_Crank"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RopeMesh(TEXT("/Game/MapGen/Modules/Well/Meshes/SM_Well_RopeSegment.SM_Well_RopeSegment"));

	Pulley = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pulley"));
	Pulley->SetupAttachment(Root);
	Pulley->SetRelativeLocation(FVector(0.0f, 0.0f, 320.0f));
	Pulley->SetStaticMesh(PulleyMesh.Object);
	Pulley->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pulley->SetCanEverAffectNavigation(false);

	// 드럼은 오른쪽 기둥(y +110) 앞면에서 바깥(+X)으로 튀어나와 손 높이에 있습니다.
	Crank = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crank"));
	Crank->SetupAttachment(Root);
	// 기둥 바깥쪽 모서리에서 비스듬히 뻗어 나와 기둥 버팀목과 겹치지 않습니다
	Crank->SetRelativeLocation(FVector(8.0f, 116.0f, 110.0f));
	Crank->SetRelativeRotation(FRotator(0.0f, CrankYaw, 0.0f));
	Crank->SetStaticMesh(CrankMesh.Object);
	Crank->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Crank->SetCanEverAffectNavigation(false);

	Rope = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Rope"));
	Rope->SetupAttachment(Root);
	Rope->SetStaticMesh(RopeMesh.Object);
	Rope->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rope->SetCanEverAffectNavigation(false);
	Rope->SetCastShadow(false);

	// 시선 검사(Visibility)만 막는 상자라 사람과 괴물은 그대로 지나갑니다.
	CrankZone = CreateDefaultSubobject<UBoxComponent>(TEXT("CrankZone"));
	CrankZone->SetupAttachment(Crank);
	CrankZone->SetRelativeLocation(FVector(30.0f, 0.0f, -4.0f));
	CrankZone->SetBoxExtent(FVector(28.0f, 16.0f, 26.0f));
	CrankZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CrankZone->SetCollisionObjectType(ECC_WorldDynamic);
	CrankZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	CrankZone->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	CrankZone->SetCanEverAffectNavigation(false);
	CrankZone->SetHiddenInGame(true);

	// 임시 자루: 기본 구를 눌러 밧줄 재질을 입힙니다
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SackMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SackMaterial(TEXT("/Game/MapGen/Materials/Instances/MI_Lib_Rope.MI_Lib_Rope"));
	Sack = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sack"));
	Sack->SetupAttachment(Root);
	Sack->SetStaticMesh(SackMesh.Object);
	Sack->SetMaterial(0, SackMaterial.Object);
	Sack->SetRelativeScale3D(FVector(0.32f, 0.32f, 0.42f));
	Sack->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sack->SetCanEverAffectNavigation(false);

	// 괴물 빛 감지(LightSourceComponent)에 등록하지 않는 그냥 조명이라 괴물은 못 봅니다
	SackGlow = CreateDefaultSubobject<UPointLightComponent>(TEXT("SackGlow"));
	SackGlow->SetupAttachment(Sack);
	SackGlow->SetIntensityUnits(ELightUnits::Candelas);
	SackGlow->SetIntensity(SackGlowIntensity);
	SackGlow->SetAttenuationRadius(SackGlowRadius);
	SackGlow->SetLightColor(FLinearColor(1.0f, 0.72f, 0.4f));
	SackGlow->SetCastShadows(false);
	SackGlow->SetAbsolute(false, false, true);

	static ConstructorHelpers::FObjectFinder<USoundBase> Creak(TEXT("/Game/Audio/Interaction/Door_Open.Door_Open"));
	CreakSound = Creak.Object;

	static ConstructorHelpers::FClassFinder<AItemBase> Skull(TEXT("/Game/Items/BP_Item_Valuable_Skull"));
	static ConstructorHelpers::FClassFinder<AItemBase> Totem(TEXT("/Game/Items/BP_Item_Valuable_Totem"));
	if (Skull.Class) SackLoot.Add(Skull.Class);
	if (Totem.Class) SackLoot.Add(Totem.Class);
}

void AWellWinchActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyLength(MaxRopeLength);
}

void AWellWinchActor::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority()) RopeLength = MaxRopeLength;
	DrawnLength = -1.0f;
	SackGlow->SetIntensity(SackGlowIntensity);
	SackGlow->SetAttenuationRadius(SackGlowRadius);
	NextSway = FMath::FRandRange(SwayInterval.X, SwayInterval.Y);
	OnRep_HasSack();
}

void AWellWinchActor::OnRep_HasSack()
{
	Sack->SetVisibility(bHasSack, true);
}

void AWellWinchActor::ReleaseForGhostOnServer()
{
	if (!HasAuthority() || bLocked) return;
	bLocked = true;
	Cranker = nullptr;
	LoseSackOnServer();
	ForceNetUpdate();
}

void AWellWinchActor::BeginHangOnServer(float Length)
{
	if (!HasAuthority()) return;
	bLocked = false;
	RopeLength = FMath::Clamp(Length, MinRopeLength, MaxRopeLength);
	ForceNetUpdate();
}

void AWellWinchActor::SetLeashGhostOnServer(AWellGhost* Ghost)
{
	if (!HasAuthority()) return;
	LeashGhost = Ghost;
	ForceNetUpdate();
}

void AWellWinchActor::LoseSackOnServer()
{
	if (!HasAuthority() || !bHasSack) return;
	bHasSack = false;
	OnRep_HasSack();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Well] %s lost its sack down the well"), *GetName());
}

void AWellWinchActor::UnpackSack()
{
	bHasSack = false;
	OnRep_HasSack();
	ForceNetUpdate();
	// 손잡이 옆 땅에 우물 바깥쪽(+Y)으로 줄지어 놓습니다
	const FTransform& Well = GetActorTransform();
	const FTransform Start(FRotationMatrix::MakeFromX(Well.TransformVectorNoScale(FVector::RightVector)).ToQuat(), Well.TransformPosition(LootSpot));
	const TArray<AItemBase*> Items = FShopRules::SpawnItemsInFront(GetWorld(), Start, SackLoot);
	UE_LOG(LogDimhallow, Log, TEXT("[Well] %s sack is up: %d items laid out"), *GetName(), Items.Num());
}

void AWellWinchActor::TickCreak(float DeltaSeconds)
{
	if (!Cranker || RopeLength <= MinRopeLength) return;
	NextCreak -= DeltaSeconds;
	if (NextCreak > 0.0f) return;
	NextCreak = FMath::FRandRange(CreakInterval.X, CreakInterval.Y);
	MulticastCreak(FMath::FRandRange(CreakPitch.X, CreakPitch.Y));
	if (USoundSourceSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
		Sounds->ReportSound(CrankZone->GetComponentLocation(), CreakRadius, Cranker, EMonsterSoundKind::Creak);
}

void AWellWinchActor::MulticastCreak_Implementation(float Pitch)
{
	if (!CreakSound || GetNetMode() == NM_DedicatedServer) return;
	UGameplayStatics::PlaySoundAtLocation(this, CreakSound, CrankZone->GetComponentLocation(), 1.0f, Pitch, 0.0f,
		nullptr, nullptr, nullptr);
}

void AWellWinchActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWellWinchActor, RopeLength);
	DOREPLIFETIME(AWellWinchActor, Cranker);
	DOREPLIFETIME(AWellWinchActor, bHasSack);
	DOREPLIFETIME(AWellWinchActor, bLocked);
	DOREPLIFETIME(AWellWinchActor, LeashGhost);
}

FText AWellWinchActor::GetInteractionText_Implementation() const
{
	return NSLOCTEXT("Interaction", "WellCrank", "꾹 눌러 손잡이 돌리기");
}

bool AWellWinchActor::StartCrankOnServer(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || bLocked || !IsValid(Character) || Character->IsOutOfPlay()) return false;
	if (Cranker && Cranker != Character) return false;
	if (!Cranker) NextCreak = FMath::FRandRange(CreakInterval.X, CreakInterval.Y) * 0.5f;
	if (FVector::Dist(Character->GetActorLocation(), CrankZone->GetComponentLocation()) > CrankReach) return false;
	Cranker = Character;
	ForceNetUpdate();
	return true;
}

void AWellWinchActor::StopCrankOnServer(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || Cranker != Character) return;
	Cranker = nullptr;
	ForceNetUpdate();
}

void AWellWinchActor::SetRopeLengthOnServer(float Length)
{
	if (!HasAuthority()) return;
	RopeLength = FMath::Clamp(Length, MinRopeLength, MaxRopeLength);
}

FVector AWellWinchActor::GetRopeEnd() const
{
	const float Length = DrawnLength >= 0.0f ? DrawnLength : RopeLength;
	return GetActorTransform().TransformPosition(HangingRopeTop - FVector(0.0f, 0.0f, Length));
}

void AWellWinchActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 귀신이 손잡이를 낚아챈 동안은 손잡이를 볼 수도 잡을 수도 없습니다(모든 컴퓨터에서). 감던 사람도 이걸로 손을 놓습니다
	const ECollisionResponse ZoneResponse = bLocked ? ECR_Ignore : ECR_Block;
	if (CrankZone->GetCollisionResponseToChannel(ECC_Visibility) != ZoneResponse)
		CrankZone->SetCollisionResponseToChannel(ECC_Visibility, ZoneResponse);

	if (HasAuthority())
	{
		// 쓰러지거나 손잡이에서 멀어지면 놓은 것으로 봅니다.
		if (Cranker && (!IsValid(Cranker) || Cranker->IsOutOfPlay()
			|| FVector::Dist(Cranker->GetActorLocation(), CrankZone->GetComponentLocation()) > CrankReach))
		{
			Cranker = nullptr;
			ForceNetUpdate();
		}
		const float Speed = bLocked ? ReelSpeed : Cranker ? -WindSpeed : UnwindSpeed;
		RopeLength = FMath::Clamp(RopeLength + Speed * DeltaSeconds, MinRopeLength, MaxRopeLength);
		TickCreak(DeltaSeconds);
		if (bHasSack && RopeLength <= MinRopeLength) UnpackSack();
	}

	// 자루가 매달린 동안 줄이 가끔 흔들립니다(컴퓨터마다 따로, 보이기만 함)
	bool bSwaying = false;
	if (bHasSack)
	{
		if (SwayTime >= 0.0f)
		{
			SwayTime += DeltaSeconds;
			if (SwayTime > SwayDuration) { SwayTime = -1.0f; NextSway = FMath::FRandRange(SwayInterval.X, SwayInterval.Y); }
			bSwaying = true;
		}
		else if ((NextSway -= DeltaSeconds) <= 0.0f)
		{
			SwayTime = 0.0f;
			SwayYaw = FMath::FRandRange(0.0f, 360.0f);
			bSwaying = true;
		}
	}
	else if (SwayTime >= 0.0f)
	{
		SwayTime = -1.0f;
		bSwaying = true;
	}

	// 다른 컴퓨터는 복제된 길이를 감는 속도 그대로 따라가서 손잡이가 끊기지 않고 돕니다.
	const float Drawn = DrawnLength < 0.0f ? RopeLength
		: FMath::FInterpConstantTo(DrawnLength, RopeLength, DeltaSeconds, FMath::Max3(WindSpeed, UnwindSpeed, ReelSpeed) * 1.5f + 1.0f);
	if (Drawn != DrawnLength || bSwaying || IsValid(LeashGhost) || bNooseShown) ApplyLength(Drawn);
}

bool AWellWinchActor::PlaceNoose(FVector& OutKnot, TArray<FTransform>& Pieces) const
{
	// 올가미는 매달린 사람 목에, 아무도 안 매달렸으면 나와 있는 귀신 목에 감깁니다
	const USkeletalMeshComponent* Body = IsValid(LeashGhost) ? LeashGhost->GetHangedBody() : nullptr;
	FName NeckBone = NooseNeckBone, HeadBone = NooseHeadBone;
	float Along = NooseAlongNeck, Radius = NooseRadius;
	if (!Body && IsValid(LeashGhost) && !LeashGhost->IsHidden())
	{
		Body = LeashGhost->GetBodyMesh();
		NeckBone = GhostNooseNeckBone;
		HeadBone = GhostNooseHeadBone;
		Along = GhostNooseAlongNeck;
		Radius = GhostNooseRadius;
	}
	if (!Body || Body->GetBoneIndex(NeckBone) == INDEX_NONE || Body->GetBoneIndex(HeadBone) == INDEX_NONE) return false;

	// 목 뼈에서 머리 뼈로 가는 방향을 축으로 같은 줄 토막을 둥글게 이어 고리를 만들고, 매듭은 목 뒤쪽에 둡니다
	const FTransform& Actor = GetActorTransform();
	const FVector NeckBottom = Actor.InverseTransformPosition(Body->GetBoneLocation(NeckBone));
	const FVector NeckTop = Actor.InverseTransformPosition(Body->GetBoneLocation(HeadBone));
	const FVector Axis = (NeckTop - NeckBottom).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	const FVector Center = FMath::Lerp(NeckBottom, NeckTop, Along);
	const FVector Forward = Actor.InverseTransformVectorNoScale(Body->GetOwner()->GetActorForwardVector());
	const FVector Back = FVector::VectorPlaneProject(-Forward, Axis).GetSafeNormal(UE_SMALL_NUMBER, -FVector::ForwardVector);
	const FVector Side = FVector::CrossProduct(Axis, Back);

	// 줄 토막은 원점에서 -Z로 뻗으므로, 각 토막을 시작점에 두고 다음 점을 향해 늘립니다
	auto AddPiece = [this, &Pieces](const FVector& From, const FVector& To)
	{
		const FVector Run = To - From;
		if (Run.SizeSquared() < 0.01f) return;
		Pieces.Add(FTransform(FRotationMatrix::MakeFromZ(-Run).ToQuat(), From, FVector(1.0f, 1.0f, Run.Size() / RopeSegmentLength)));
	};
	const int32 Count = FMath::Max(NooseSegments, 3);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float From = 2.0f * PI * Index / Count;
		const float To = 2.0f * PI * (Index + 1) / Count;
		AddPiece(Center + (Back * FMath::Cos(From) + Side * FMath::Sin(From)) * Radius,
			Center + (Back * FMath::Cos(To) + Side * FMath::Sin(To)) * Radius);
	}
	OutKnot = Center + Back * FMath::Max(NooseKnotBack, Radius);
	AddPiece(Center + Back * Radius, OutKnot);
	return true;
}

void AWellWinchActor::ApplyLength(float Length)
{
	DrawnLength = Length;
	const float Wound = MaxRopeLength - Length;

	// 감은 길이만큼 도르래와 드럼이 돕니다(반지름으로 나눈 라디안).
	Pulley->SetRelativeRotation(FRotator(-FMath::RadiansToDegrees(Wound / PulleyRadius), 0.0f, 0.0f));
	Crank->SetRelativeRotation(FRotator(0.0f, CrankYaw, FMath::RadiansToDegrees(Wound / DrumRadius)));

	const UStaticMesh* Mesh = Rope->GetStaticMesh();
	if (!Mesh) return;
	TArray<FTransform> Pieces;

	// 흔들림: 도르래에서 아래로 늘어진 줄 전체가 한쪽으로 살짝 기울었다 잦아듭니다
	FQuat Tilt = FQuat::Identity;
	if (SwayTime >= 0.0f && SwayDuration > 0.0f)
	{
		const float Fade = 1.0f - SwayTime / SwayDuration;
		const float Angle = SwayAngle * Fade * Fade * FMath::Sin(SwayTime * 2.0f * PI / 1.6f);
		const FVector Axis = FRotator(0.0f, SwayYaw, 0.0f).RotateVector(FVector::ForwardVector);
		Tilt = FQuat(Axis, FMath::DegreesToRadians(Angle));
	}

	// 귀신이 나와 있으면 늘어진 줄은 도르래에서 귀신 목 올가미의 매듭까지, 사람이 매달려 있으면 그 사람 목의 매듭까지 곧게 이어집니다.
	// 매달린 몸이 버둥거려 목이 움직이면 줄 끝도 매 프레임 따라갑니다
	FVector Knot;
	const bool bHanged = PlaceNoose(Knot, Pieces);
	bNooseShown = bHanged;
	if (bHanged || (IsValid(LeashGhost) && !LeashGhost->IsHidden()))
	{
		const FVector Neck = bHanged ? Knot : GetActorTransform().InverseTransformPosition(LeashGhost->GetNeckLocation());
		const FVector Span = Neck - HangingRopeTop;
		const FQuat Along = FRotationMatrix::MakeFromZ(-Span).ToQuat();
		const float SpanLength = Span.Size();
		for (float Done = 0.0f; Done < SpanLength - 0.5f; Done += RopeSegmentLength)
		{
			const float Piece = FMath::Min(RopeSegmentLength, SpanLength - Done);
			Pieces.Add(FTransform(Along, HangingRopeTop + Span.GetSafeNormal() * Done, FVector(1.0f, 1.0f, Piece / RopeSegmentLength)));
		}
	}
	// 우물 속으로 늘어진 줄: 토막을 위에서부터 이어 붙이고 마지막 토막만 남은 길이로 줄입니다.
	else for (float Done = 0.0f; Done < Length - 0.5f; Done += RopeSegmentLength)
	{
		const float Piece = FMath::Min(RopeSegmentLength, Length - Done);
		Pieces.Add(FTransform(Tilt, HangingRopeTop + Tilt.RotateVector(FVector(0.0f, 0.0f, -Done)), FVector(1.0f, 1.0f, Piece / RopeSegmentLength)));
	}

	// 자루는 줄 끝에 매달립니다(구 지름 100 * 0.42 = 42, 중심은 줄 끝 21 아래)
	Sack->SetRelativeLocationAndRotation(HangingRopeTop + Tilt.RotateVector(FVector(0.0f, 0.0f, -Length - 19.0f)), Tilt);

	// 드럼에서 도르래로 올라가는 줄: 한 토막을 그 길이로 늘립니다.
	const FVector From = Crank->GetRelativeLocation() + FRotator(0.0f, CrankYaw, 0.0f).RotateVector(DrumRopeTop);
	const FVector Run = PulleyRopeTop - From;
	Pieces.Add(FTransform(FRotationMatrix::MakeFromZ(-Run).ToQuat(), From, FVector(1.0f, 1.0f, Run.Size() / RopeSegmentLength)));

	if (Rope->GetInstanceCount() != Pieces.Num())
	{
		Rope->ClearInstances();
		Rope->AddInstances(Pieces, false);
	}
	else
	{
		Rope->BatchUpdateInstancesTransforms(0, Pieces, false, true);
	}
}
