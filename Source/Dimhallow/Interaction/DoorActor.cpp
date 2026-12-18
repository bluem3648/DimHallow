#include "Interaction/DoorActor.h"
#include "DimhallowCharacter.h"
#include "Dimhallow.h"
#include "Monster/MonsterBase.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "UObject/ConstructorHelpers.h"

ADoorActor::ADoorActor()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	SecondLeaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SecondLeaf"));
	for (UStaticMeshComponent* Mesh : { Leaf.Get(), SecondLeaf.Get() })
	{
		Mesh->SetupAttachment(GetRootComponent());
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		// 닫힌 문이 길을 끊으면 괴물이 문 앞까지 오지 못합니다. 길은 이어 두고 몸만 막습니다
		Mesh->SetCanEverAffectNavigation(false);
	}

	SightBlock = CreateDefaultSubobject<UBoxComponent>(TEXT("SightBlock"));
	SightBlock->SetupAttachment(GetRootComponent());
	SightBlock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SightBlock->SetCollisionResponseToAllChannels(ECR_Ignore);
	SightBlock->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	SightBlock->SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<USoundBase> OpenFinder(TEXT("/Game/Audio/Module/Door_Creak.Door_Creak"));
	static ConstructorHelpers::FObjectFinder<USoundBase> CloseFinder(TEXT("/Game/Audio/Module/Door_Shut.Door_Shut"));
	static ConstructorHelpers::FObjectFinder<USoundBase> KnockFinder(TEXT("/Game/Audio/Module/Door_Knock.Door_Knock"));
	static ConstructorHelpers::FObjectFinder<USoundBase> BreakFinder(TEXT("/Game/Audio/Module/Door_Break.Door_Break"));
	static ConstructorHelpers::FObjectFinder<USoundBase> BigBreakFinder(TEXT("/Game/Audio/Module/Door_BreakBig.Door_BreakBig"));
	OpenSound = OpenFinder.Object;
	CloseSound = CloseFinder.Object;
	KnockSound = KnockFinder.Object;
	BreakSound = BreakFinder.Object;
	BigBreakSound = BigBreakFinder.Object;
}

void ADoorActor::BeginPlay()
{
	Super::BeginPlay();
	LeafClosed = Leaf->GetRelativeTransform();
	SecondClosed = SecondLeaf->GetRelativeTransform();
	FBox Doorway(ForceInit);
	if (Leaf->GetStaticMesh()) Doorway += Leaf->GetStaticMesh()->GetBoundingBox().TransformBy(LeafClosed);
	if (SecondLeaf->GetStaticMesh()) Doorway += SecondLeaf->GetStaticMesh()->GetBoundingBox().TransformBy(SecondClosed);
	else SecondLeaf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Doorway.IsValid)
	{
		LocalCentre = Doorway.GetCenter();
		SightBlock->SetRelativeLocation(LocalCentre);
		SightBlock->SetBoxExtent(Doorway.GetExtent());
	}
	LocalNormal = LeafClosed.GetUnitAxis(EAxis::X).GetSafeNormal2D();

	if (HasAuthority()) State = bStartOpen ? EDoorState::Open : EDoorState::Closed;
	// 처음 모습은 소리 없이 바로 맞춥니다. 늦게 들어온 클라이언트도 같습니다
	OpenAlpha = State == EDoorState::Open ? 1.0f : 0.0f;
	FallAlpha = State == EDoorState::Broken ? 1.0f : 0.0f;
	ApplyPose();
	UpdateBodyCollision();
	UpdateSightBlock();
}

void ADoorActor::UpdateSightBlock()
{
	SightBlock->SetCollisionEnabled(IsClosed() && OpenAlpha <= KINDA_SMALL_NUMBER ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

void ADoorActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADoorActor, State);
	DOREPLIFETIME(ADoorActor, FallSide);
}

FText ADoorActor::GetInteractionText_Implementation() const
{
	switch (State)
	{
	case EDoorState::Open: return NSLOCTEXT("Door", "Close", "문 닫기");
	case EDoorState::Closed: return NSLOCTEXT("Door", "Open", "문 열기");
	default: return FText::GetEmpty();
	}
}

bool ADoorActor::HandleInteractionRequest(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || !Character || State == EDoorState::Broken) return false;
	// 문은 경첩이 원점이라 중심까지 선을 긋는 일반 검사가 맞지 않습니다. 서버가 아는 시선으로 문짝을 겨누는지 봅니다
	const FVector Eyes = Character->GetPawnViewLocation();
	const FVector End = Eyes + Character->GetBaseAimRotation().Vector() * (Character->GetInteractionDistance() + 30.0f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DoorInteract), false, Character);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Eyes, End, ECC_Visibility, Params) || Hit.GetActor() != this) return false;
	SetOpenOnServer(State == EDoorState::Closed);
	return true;
}

void ADoorActor::SetOpenOnServer(bool bOpen)
{
	TArray<AMonsterBase*> Seen;
	const EDoorState Wanted = bOpen ? EDoorState::Open : EDoorState::Closed;
	if (!HasAuthority() || State == EDoorState::Broken || State == Wanted) return;
	if (!bOpen)
	{
		// 쫓던 괴물 중 문이 닫히는 걸 본 것만 기억합니다. 문이 아직 열려 있을 때의 시야로 판단합니다
		Witnesses.Reset();
		const FVector Centre = GetDoorCentre();
		for (TActorIterator<AMonsterBase> It(GetWorld()); It; ++It)
		{
			if (!It->CanWitnessDoor(Centre, this)) continue;
			Witnesses.Add(*It, GetWorld()->GetTimeSeconds());
			Seen.Add(*It);
		}
	}
	State = Wanted;
	OnRep_State();
	ForceNetUpdate();
	for (AMonsterBase* Monster : Seen) Monster->OnDoorShut(this);
	UE_LOG(LogDimhallow, Log, TEXT("[Door][Server] %s: %s, seen by %d monsters"), *GetName(), bOpen ? TEXT("open") : TEXT("closed"), bOpen ? 0 : Witnesses.Num());
}

void ADoorActor::BreakOnServer(const FVector& From)
{
	if (!HasAuthority() || State == EDoorState::Broken) return;
	FallSide = FVector::DotProduct(GetDoorCentre() - From, GetDoorNormal()) >= 0.0f ? 1.0f : -1.0f;
	State = EDoorState::Broken;
	OnRep_State();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Door][Server] %s: broken"), *GetName());
}

void ADoorActor::MulticastKnock_Implementation()
{
	KnockTime = GetWorld()->GetTimeSeconds();
	PlayDoorSound(KnockSound, KnockSoundRadius);
	SetActorTickEnabled(true);
}

bool ADoorActor::BlocksSegment(const FVector& Start, const FVector& End) const
{
	if (!IsClosed()) return false;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DoorBlocks), false);
	FHitResult Hit;
	if (SightBlock->IsQueryCollisionEnabled() && SightBlock->LineTraceComponent(Hit, Start, End, Params)) return true;
	for (UStaticMeshComponent* Mesh : { Leaf.Get(), SecondLeaf.Get() })
		if (Mesh->GetStaticMesh() && Mesh->LineTraceComponent(Hit, Start, End, Params)) return true;
	return false;
}

FVector2D ADoorActor::GetDoorwayHalfSize() const
{
	// 문간 상자는 문틀 크기 그대로이고, 문마다 폭이 X나 Y 어느 쪽으로든 놓일 수 있습니다
	const FVector Extent = SightBlock->GetScaledBoxExtent();
	return FVector2D(FMath::Max(Extent.X, Extent.Y), Extent.Z);
}

float ADoorActor::GetInsideClearance() const
{
	if (InsideClearance >= 0.0f) return InsideClearance;
	UWorld* World = GetWorld();
	if (!World) return 0.0f;

	// 문 양쪽 바닥 여러 곳에서 위아래로 재서, 천장이 잡히는 쪽을 실내로 봅니다. 건물 메시의 단순 충돌은 실내를 통째로 덮기도 해서 실제 면으로 잽니다
	const FVector Centre = GetDoorCentre();
	const FVector Normal = GetDoorNormal();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Normal);
	const float Floor = Centre.Z - GetDoorwayHalfSize().Y;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DoorClearance), true, this);
	const FCollisionObjectQueryParams Static(ECC_WorldStatic);
	TArray<float> Inside;
	for (const float Side : { 1.0f, -1.0f })
	{
		TArray<float> Heights;
		for (const float Depth : { 100.0f, 200.0f, 300.0f, 400.0f, 600.0f, 800.0f })
		{
			for (const float Across : { -200.0f, -100.0f, 0.0f, 100.0f, 200.0f })
			{
				FVector Low = Centre + Normal * Side * Depth + Right * Across;
				Low.Z = Floor + 80.0f;
				FHitResult Down, Up;
				if (World->LineTraceSingleByObjectType(Down, Low, Low - FVector(0.0f, 0.0f, 200.0f), Static, Params)
					&& World->LineTraceSingleByObjectType(Up, Low, Low + FVector(0.0f, 0.0f, 1500.0f), Static, Params))
					Heights.Add(Up.ImpactPoint.Z - Down.ImpactPoint.Z);
			}
		}
		if (Heights.Num() > Inside.Num()) Inside = MoveTemp(Heights);
	}
	// 책상·선반 밑을 잰 값에 끌려가지 않게 가운데값을 실내 높이로 봅니다
	Inside.Sort();
	InsideClearance = Inside.Num() > 0 ? Inside[Inside.Num() / 2] : 0.0f;
	UE_LOG(LogDimhallow, Log, TEXT("[Door] %s: inside clearance %.0f cm from %d spots"), *GetName(), InsideClearance, Inside.Num());
	return InsideClearance;
}

bool ADoorActor::CrossesDoorway(const FVector& Start, const FVector& End) const
{
	const FTransform& Box = SightBlock->GetComponentTransform();
	const FVector A = Box.InverseTransformPosition(Start);
	const FVector B = Box.InverseTransformPosition(End);
	const FVector Extent = SightBlock->GetUnscaledBoxExtent();
	return !(A - B).IsNearlyZero() && FMath::LineBoxIntersection(FBox(-Extent, Extent), A, B, B - A);
}

FVector ADoorActor::GetDoorCentre() const
{
	return GetActorTransform().TransformPosition(LocalCentre);
}

FVector ADoorActor::GetDoorNormal() const
{
	return GetActorTransform().TransformVectorNoScale(LocalNormal).GetSafeNormal2D();
}

void ADoorActor::OnRep_State()
{
	if (!HasActorBegunPlay()) return;
	switch (State)
	{
	case EDoorState::Open: PlayDoorSound(OpenSound, MoveSoundRadius); break;
	case EDoorState::Closed: PlayDoorSound(CloseSound, MoveSoundRadius); break;
	case EDoorState::Broken:
		// 교회나 헛간처럼 넓은 문은 더 크게 무너집니다
		PlayDoorSound(BigBreakSound && GetDoorwayHalfSize().X * 2.0f >= BigDoorWidth ? BigBreakSound : BreakSound, KnockSoundRadius);
		break;
	}
	SetActorTickEnabled(true);
}

void ADoorActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float OpenTarget = State == EDoorState::Open ? 1.0f : State == EDoorState::Closed ? 0.0f : OpenAlpha;
	OpenAlpha = FMath::FInterpConstantTo(OpenAlpha, OpenTarget, DeltaSeconds, 1.0f / MoveTime);
	if (State == EDoorState::Broken) FallAlpha = FMath::Min(FallAlpha + DeltaSeconds / FallTime, 1.0f);
	ApplyPose();
	UpdateBodyCollision();
	UpdateSightBlock();

	const bool bMoving = !FMath::IsNearlyEqual(OpenAlpha, OpenTarget) || (State == EDoorState::Broken && FallAlpha < 1.0f);
	const bool bShaking = GetWorld()->GetTimeSeconds() - KnockTime < KnockShakeTime;
	// 문틀에 누가 끼어 있으면 나갈 때까지 계속 봅니다
	if (!bMoving && !bShaking && (bBlocksBodies || State == EDoorState::Broken)) SetActorTickEnabled(false);
}

void ADoorActor::ApplyPose()
{
	PoseLeaf(Leaf, LeafClosed, 1.0f);
	if (SecondLeaf->GetStaticMesh()) PoseLeaf(SecondLeaf, SecondClosed, -1.0f);
}

void ADoorActor::PoseLeaf(UStaticMeshComponent* Mesh, const FTransform& Closed, float Side) const
{
	const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, OpenAlpha, 2.0f);
	float Yaw = OpenAngle * Eased * Side;
	const float Since = GetWorld()->GetTimeSeconds() - KnockTime;
	if (Since < KnockShakeTime) Yaw += KnockShakeAngle * (1.0f - Since / KnockShakeTime) * FMath::Sin(Since * 70.0f);

	FTransform Pose = Closed;
	Pose.SetRotation(FQuat(FVector::UpVector, FMath::DegreesToRadians(Yaw)) * Closed.GetRotation());
	// 두 번째 문짝은 폭 방향으로 뒤집어(Y 크기 -1) 달아 두므로, 미는 방향도 반대입니다
	Pose.AddToTranslation(Closed.GetUnitAxis(EAxis::Y) * FMath::Sign(Closed.GetScale3D().Y) * OpenSlide * Eased);
	if (FallAlpha > 0.0f)
	{
		// 아래쪽 모서리를 축으로 안쪽으로 넘어갑니다. 떨어지는 것처럼 갈수록 빨라집니다
		const FVector Axis = FVector::CrossProduct(FVector::UpVector, LocalNormal * FallSide).GetSafeNormal();
		const FQuat Fall(Axis, FMath::DegreesToRadians(88.0f * FMath::Square(FallAlpha)));
		Pose.SetRotation(Fall * Pose.GetRotation());
		Pose.AddToTranslation(FVector(0.0f, 0.0f, 4.0f * FallAlpha));
	}
	Mesh->SetRelativeTransform(Pose);
}

void ADoorActor::UpdateBodyCollision()
{
	bool bBlock = State != EDoorState::Broken;
	if (bBlock)
	{
		const float Target = State == EDoorState::Open ? 1.0f : 0.0f;
		bBlock = FMath::IsNearlyEqual(OpenAlpha, Target);
	}
	if (bBlock && !bBlocksBodies)
	{
		// 닫히는 문에 낀 사람이나 괴물을 튕겨 내지 않게, 비켜난 뒤에 막습니다
		FCollisionObjectQueryParams Pawns(ECC_Pawn);
		for (UStaticMeshComponent* Mesh : { Leaf.Get(), SecondLeaf.Get() })
		{
			if (!Mesh->GetStaticMesh()) continue;
			const FBox Box = Mesh->GetStaticMesh()->GetBoundingBox();
			const FTransform& World = Mesh->GetComponentTransform();
			if (GetWorld()->OverlapAnyTestByObjectType(World.TransformPosition(Box.GetCenter()), World.GetRotation(), Pawns,
				FCollisionShape::MakeBox(Box.GetExtent() * World.GetScale3D().GetAbs()))) bBlock = false;
		}
	}
	bBlocksBodies = bBlock;
	for (UStaticMeshComponent* Mesh : { Leaf.Get(), SecondLeaf.Get() })
	{
		if (!Mesh->GetStaticMesh()) continue;
		Mesh->SetCollisionResponseToChannel(ECC_Pawn, bBlock ? ECR_Block : ECR_Ignore);
		if (State == EDoorState::Broken) Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void ADoorActor::PlayDoorSound(USoundBase* Sound, float Radius) const
{
	if (!Sound || GetNetMode() == NM_DedicatedServer) return;
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(Radius);
	UGameplayStatics::PlaySoundAtLocation(this, Sound, GetDoorCentre(), FRotator::ZeroRotator, 1.0f, FMath::FRandRange(0.94f, 1.06f), 0.0f, Attenuation);
}
