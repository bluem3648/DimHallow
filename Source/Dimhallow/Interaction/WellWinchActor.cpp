// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/WellWinchActor.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DimhallowCharacter.h"
#include "Net/UnrealNetwork.h"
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
	Crank->SetRelativeLocation(FVector(9.6f, 110.4f, 110.0f));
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
}

void AWellWinchActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWellWinchActor, RopeLength);
	DOREPLIFETIME(AWellWinchActor, Cranker);
}

FText AWellWinchActor::GetInteractionText_Implementation() const
{
	return NSLOCTEXT("Interaction", "WellCrank", "꾹 눌러 손잡이 돌리기");
}

bool AWellWinchActor::StartCrankOnServer(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || !IsValid(Character) || Character->IsOutOfPlay()) return false;
	if (Cranker && Cranker != Character) return false;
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

	if (HasAuthority())
	{
		// 쓰러지거나 손잡이에서 멀어지면 놓은 것으로 봅니다.
		if (Cranker && (!IsValid(Cranker) || Cranker->IsOutOfPlay()
			|| FVector::Dist(Cranker->GetActorLocation(), CrankZone->GetComponentLocation()) > CrankReach))
		{
			Cranker = nullptr;
			ForceNetUpdate();
		}
		const float Speed = Cranker ? -WindSpeed : UnwindSpeed;
		RopeLength = FMath::Clamp(RopeLength + Speed * DeltaSeconds, MinRopeLength, MaxRopeLength);
	}

	// 다른 컴퓨터는 복제된 길이를 감는 속도 그대로 따라가서 손잡이가 끊기지 않고 돕니다.
	const float Drawn = DrawnLength < 0.0f ? RopeLength
		: FMath::FInterpConstantTo(DrawnLength, RopeLength, DeltaSeconds, FMath::Max(WindSpeed, UnwindSpeed) * 1.5f + 1.0f);
	if (Drawn != DrawnLength) ApplyLength(Drawn);
}

void AWellWinchActor::ApplyLength(float Length)
{
	DrawnLength = Length;
	const float Wound = MaxRopeLength - Length;

	// 감은 길이만큼 도르래와 드럼이 돕니다(반지름으로 나눈 라디안).
	Pulley->SetRelativeRotation(FRotator(-FMath::RadiansToDegrees(Wound / PulleyRadius), 0.0f, 0.0f));
	Crank->SetRelativeRotation(FRotator(0.0f, 0.0f, FMath::RadiansToDegrees(Wound / DrumRadius)));

	const UStaticMesh* Mesh = Rope->GetStaticMesh();
	if (!Mesh) return;
	TArray<FTransform> Pieces;

	// 우물 속으로 늘어진 줄: 토막을 위에서부터 이어 붙이고 마지막 토막만 남은 길이로 줄입니다.
	for (float Done = 0.0f; Done < Length - 0.5f; Done += RopeSegmentLength)
	{
		const float Piece = FMath::Min(RopeSegmentLength, Length - Done);
		Pieces.Add(FTransform(FQuat::Identity, HangingRopeTop - FVector(0.0f, 0.0f, Done), FVector(1.0f, 1.0f, Piece / RopeSegmentLength)));
	}

	// 드럼에서 도르래로 올라가는 줄: 한 토막을 그 길이로 늘립니다.
	const FVector From = Crank->GetRelativeLocation() + DrumRopeTop;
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
