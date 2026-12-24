#include "Interaction/CorpseLiftActor.h"
#include "Shop/RoomBank.h"
#include "Match/SubMission.h"
#include "Monster/MonsterBase.h"
#include "DimhallowCharacter.h"
#include "Match/RoundState.h"
#include "MapGen/GroundCutSubsystem.h"
#include "Dimhallow.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Top face of the item lift's plate above the actor, and half its thickness. Taken from the lift mesh */
	constexpr float CorpsePlateTop = 5.5f;
	constexpr float CorpsePlateHalf = 2.5f;
}

ACorpseLiftActor::ACorpseLiftActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Frame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Frame"));
	Frame->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FrameMesh(TEXT("/Game/MapGen/Props/Meshes/SM_Prop_SellLift.SM_Prop_SellLift"));
	if (FrameMesh.Succeeded()) Frame->SetStaticMesh(FrameMesh.Object);
	Frame->SetCollisionProfileName(TEXT("BlockAll"));

	Plate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plate"));
	Plate->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlateMesh(TEXT("/Game/MapGen/Props/Meshes/SM_Prop_SellLiftPlate.SM_Prop_SellLiftPlate"));
	if (PlateMesh.Succeeded()) Plate->SetStaticMesh(PlateMesh.Object);
	Plate->SetMobility(EComponentMobility::Movable);
	Plate->SetCollisionProfileName(TEXT("BlockAll"));
	// 맵에 깔린 바닥 판(WorldDynamic)과 구별되는 종류로 둡니다. 내려가는 시체는 땅과 바닥 판은 무시하고 이 판에만 얹힙니다
	Plate->SetCollisionObjectType(ECC_Vehicle);

	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultLift(TEXT("/Game/Audio/Interaction/Door_Open.Door_Open"));
	if (DefaultLift.Succeeded()) LiftSound = DefaultLift.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultSell(TEXT("/Game/Audio/Interaction/Shop_Sell.Shop_Sell"));
	if (DefaultSell.Succeeded()) SellSound = DefaultSell.Object;
}

void ACorpseLiftActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// 판매 리프트를 옆으로만 넓힙니다. 높이는 그대로 둬서 조작대가 너무 높아지지 않게 합니다
	Frame->SetRelativeScale3D(FVector(PlateScale, PlateScale, 1.0f));
	Plate->SetRelativeScale3D(FVector(PlateScale, PlateScale, 1.0f));
	Plate->SetRelativeLocation(FVector(0.0f, 0.0f, CorpsePlateTop - CorpsePlateHalf));
}

void ACorpseLiftActor::BeginPlay()
{
	Super::BeginPlay();
	// 판이 내려갈 구멍만큼 지형을 그리지 않습니다
	if (UGroundCutSubsystem* Ground = UGroundCutSubsystem::Get(this))
		Ground->AddCut(this, GetActorTransform(), FVector2D(GetHalf() + 14.0f * PlateScale));
}

void ACorpseLiftActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGroundCutSubsystem* Ground = UGroundCutSubsystem::Get(this)) Ground->RemoveCuts(this);
	Super::EndPlay(EndPlayReason);
}

void ACorpseLiftActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACorpseLiftActor, RunStartTime);
	DOREPLIFETIME(ACorpseLiftActor, Riders);
}

float ACorpseLiftActor::GetServerTime() const
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

float ACorpseLiftActor::GetDrop(float Now) const
{
	if (RunStartTime < 0.0f) return 0.0f;
	const float T = Now - RunStartTime;
	if (T < TravelTime) return SinkDepth * FMath::SmoothStep(0.0f, 1.0f, T / TravelTime);
	if (T < TravelTime + BottomWait) return SinkDepth;
	return SinkDepth * (1.0f - FMath::SmoothStep(0.0f, 1.0f, (T - TravelTime - BottomWait) / TravelTime));
}

void ACorpseLiftActor::FindCorpsesOnPlate(TArray<AMonsterBase*>& OutCorpses) const
{
	const float Half = GetHalf();
	for (TActorIterator<AMonsterBase> It(GetWorld()); It; ++It)
	{
		AMonsterBase* Corpse = *It;
		if (!Corpse->CanBeSoldAsCorpse()) continue;
		const FVector Local = GetActorTransform().InverseTransformPositionNoScale(Corpse->GetCorpseLocation());
		if (FMath::Abs(Local.X) <= Half && FMath::Abs(Local.Y) <= Half && Local.Z > -60.0f && Local.Z < 250.0f)
			OutCorpses.Add(Corpse);
	}
}

FText ACorpseLiftActor::GetInteractionText_Implementation() const
{
	if (RunStartTime >= 0.0f) return NSLOCTEXT("CorpseLift", "Busy", "움직이는 중");
	// 방장이 로비에서 전리품을 고른 판에는 시체를 끌 수 없으니 그렇게 알려 줍니다
	if (const ARoomBank* Room = ARoomBank::Find(this); Room && Room->AreMonsterDropsOn())
		return NSLOCTEXT("CorpseLift", "DropsMode", "이번 판은 시체 대신 전리품을 팝니다");
	TArray<AMonsterBase*> Corpses;
	FindCorpsesOnPlate(Corpses);
	if (Corpses.Num() == 0) return NSLOCTEXT("CorpseLift", "Empty", "괴물 시체를 판 위로 끌어오세요");
	int32 Value = 0;
	for (const AMonsterBase* Corpse : Corpses) Value += Corpse->GetCorpseValue();
	return FText::Format(NSLOCTEXT("CorpseLift", "Sell", "시체 {0}구 팔기 (${1})"), FText::AsNumber(Corpses.Num()), FText::AsNumber(Value));
}

bool ACorpseLiftActor::HandleInteractionRequest(ADimhallowCharacter* Player)
{
	if (!HasAuthority() || RunStartTime >= 0.0f || !IsValid(Player)) return false;
	if (FVector::Dist2D(Player->GetActorLocation(), GetActorLocation()) > UseDistance + GetHalf()) return false;
	TArray<AMonsterBase*> Corpses;
	FindCorpsesOnPlate(Corpses);
	if (Corpses.Num() == 0) return false;

	Riders.Reset();
	RiderStartZ.Reset();
	for (AMonsterBase* Corpse : Corpses)
	{
		// 끌던 손을 모두 놓게 하고 판에 얹어 같이 내려갑니다
		Corpse->ReleaseDrag();
		Riders.Add(Corpse);
		RiderStartZ.Add(Corpse->GetActorLocation().Z);
	}
	// 판 위에 서 있던 사람도 같이 내려갑니다. 바닥에 닿으면 죽습니다
	PlayerRiders.Reset();
	PlayerRiderStartZ.Reset();
	const float Half = GetHalf();
	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
	{
		ADimhallowCharacter* Rider = *It;
		if (Rider->IsOutOfPlay()) continue;
		const FVector Feet = GetActorTransform().InverseTransformPositionNoScale(Rider->GetActorLocation() - FVector(0.0f, 0.0f, Rider->GetSimpleCollisionHalfHeight()));
		if (FMath::Abs(Feet.X) > Half || FMath::Abs(Feet.Y) > Half || Feet.Z < -40.0f || Feet.Z > 60.0f) continue;
		Rider->HoldForRideOnServer();
		PlayerRiders.Add(Rider);
		PlayerRiderStartZ.Add(Rider->GetActorLocation().Z);
		UE_LOG(LogDimhallow, Log, TEXT("[CorpseLift][Server] %s rides down with the bodies"), *Rider->GetName());
	}
	bSold = false;
	RunStartTime = GetServerTime();
	LetRidersSink();
	SetActorTickEnabled(true);
	MulticastPlaySound(LiftSound);
	UE_LOG(LogDimhallow, Log, TEXT("[CorpseLift][Server] %s sent %d bodies down"), *Player->GetName(), Riders.Num());
	ForceNetUpdate();
	return true;
}

void ACorpseLiftActor::OnRep_Run()
{
	if (RunStartTime >= 0.0f) LetRidersSink();
}

void ACorpseLiftActor::LetRidersSink()
{
	for (AMonsterBase* Corpse : Riders)
	{
		if (!IsValid(Corpse)) continue;
		// 땅에 빠지지 않게 깔아 둔 보이지 않는 바닥을 치워야 판과 함께 내려갑니다
		Corpse->RemoveCorpseFloor();
		// 지형은 그리지만 안 보일 뿐 충돌은 남아 있고, 맵 전체에 바닥 판도 깔려 있습니다. 둘 다 무시하고 리프트 판에만 얹힙니다
		if (USkeletalMeshComponent* Body = Corpse->GetMesh())
		{
			Body->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Ignore);
			Body->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore);
			Body->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Block);
			Body->WakeAllRigidBodies();
		}
		Corpse->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Ignore);
	}
}

void ACorpseLiftActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Now = GetServerTime();
	const float Drop = GetDrop(Now);
	Plate->SetRelativeLocation(FVector(0.0f, 0.0f, CorpsePlateTop - CorpsePlateHalf - Drop));

	if (HasAuthority() && RunStartTime >= 0.0f)
	{
		// 물리 뼈대가 없는 몸은 판과 함께 서버가 직접 내립니다
		for (int32 Index = 0; Index < Riders.Num(); ++Index)
		{
			AMonsterBase* Corpse = Riders[Index];
			// 판 위에 가만히 놓인 몸은 물리가 잠들어 판이 내려가도 공중에 떠 있습니다. 내려가는 내내 깨웁니다
			if (IsValid(Corpse) && Corpse->GetMesh()->IsSimulatingPhysics()) Corpse->GetMesh()->WakeAllRigidBodies();
			if (IsValid(Corpse) && !Corpse->GetMesh()->IsSimulatingPhysics() && RiderStartZ.IsValidIndex(Index))
			{
				FVector Where = Corpse->GetActorLocation();
				Where.Z = RiderStartZ[Index] - Drop;
				Corpse->SetActorLocation(Where);
			}
		}
		for (int32 Index = 0; Index < PlayerRiders.Num(); ++Index)
		{
			ADimhallowCharacter* Rider = PlayerRiders[Index];
			if (!IsValid(Rider) || !PlayerRiderStartZ.IsValidIndex(Index)) continue;
			FVector Where = Rider->GetActorLocation();
			Where.Z = PlayerRiderStartZ[Index] - Drop;
			Rider->SetActorLocation(Where);
		}
		const float T = Now - RunStartTime;
		if (!bSold && T >= TravelTime)
		{
			bSold = true;
			for (ADimhallowCharacter* Rider : PlayerRiders)
			{
				// 아이템 판매 리프트와 같이, 끝까지 타고 내려간 사람은 구조할 틈 없이 죽습니다
				if (!IsValid(Rider) || !Rider->KillPlayer()) continue;
				UE_LOG(LogDimhallow, Log, TEXT("[CorpseLift][Server] %s was carried down and died"), *Rider->GetName());
			}
			PlayerRiders.Reset();
			PlayerRiderStartZ.Reset();
			ARoundState* Round = ARoundState::Find(GetWorld());
			int32 Total = 0;
			int32 Bodies = 0;
			for (AMonsterBase* Corpse : Riders)
			{
				if (!IsValid(Corpse) || !Corpse->CanBeSoldAsCorpse()) continue;
				++Bodies;
				Total += Corpse->GetCorpseValue();
				Corpse->MarkCorpseSold();
			}
			// 아이템 판매처럼 판 값은 전부 바로 방 돈에 들어가고, 할당량에도 같이 쌓입니다
			if (Round && Round->Outcome == ERoundOutcome::Playing && Total > 0)
			{
				Round->AddSoldValue(Total);
				Round->AddQuotaProgress(Total);
				USubMission::Notify(this, SubMissionEvents::CorpseSold, this, Bodies);
			}
			if (Total > 0) MulticastPlaySound(SellSound);
			UE_LOG(LogDimhallow, Log, TEXT("[CorpseLift][Server] Bought bodies for %d"), Total);
			Riders.Reset();
			RiderStartZ.Reset();
			ForceNetUpdate();
		}
		if (T >= TravelTime * 2.0f + BottomWait)
		{
			RunStartTime = -1.0f;
			ForceNetUpdate();
		}
	}
	if (RunStartTime < 0.0f && !HasAuthority()) Plate->SetRelativeLocation(FVector(0.0f, 0.0f, CorpsePlateTop - CorpsePlateHalf));
}

void ACorpseLiftActor::MulticastPlaySound_Implementation(USoundBase* Sound)
{
	if (Sound) UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
}
