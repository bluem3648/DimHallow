#include "Monster/SoundSeekerNestActor.h"
#include "Items/PhonographItem.h"
#include "MapGen/MapGenDirector.h"
#include "Match/RoundState.h"
#include "Monster/SoundSeekerMonster.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Dimhallow.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "TimerManager.h"

ASoundSeekerNestActor::ASoundSeekerNestActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	PhonographPoint = CreateDefaultSubobject<USceneComponent>(TEXT("PhonographPoint"));
	PhonographPoint->SetupAttachment(Root);
	SeekerClass = ASoundSeekerMonster::StaticClass();
	PhonographClass = APhonographItem::StaticClass();
}

void ASoundSeekerNestActor::BeginPlay()
{
	Super::BeginPlay();
	HangDecorations();
	if (GetNetMode() == NM_Client) return;
	AMapGenDirector* Director = AMapGenDirector::Find(GetWorld());
	if (!Director)
	{
		// 생성기가 없는 의뢰 테스트 레벨에서는 판이 시작되면 채웁니다. 모듈을 늘어놓기만 한 전시 맵(내비 범위가 없음)은 비워 둡니다
		if (TActorIterator<ANavMeshBoundsVolume>(GetWorld()))
			GetWorldTimerManager().SetTimer(TestLevelTimer, this, &ASoundSeekerNestActor::FillInTestLevel, 0.5f, true);
		return;
	}
	Director->OnMapReady.AddUniqueDynamic(this, &ASoundSeekerNestActor::HandleMapReady);
}

void ASoundSeekerNestActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(WakeTimer);
	GetWorldTimerManager().ClearTimer(TestLevelTimer);
	if (AMapGenDirector* Director = AMapGenDirector::Find(GetWorld())) Director->OnMapReady.RemoveDynamic(this, &ASoundSeekerNestActor::HandleMapReady);
	// 맵을 다시 만들며 모듈이 내려가면 여기 살던 것도 같이 치웁니다. 누가 들고 있는 축음기는 둡니다
	if (EndPlayReason == EEndPlayReason::RemovedFromWorld)
	{
		for (const TWeakObjectPtr<ASoundSeekerMonster>& Seeker : Seekers) if (Seeker.IsValid()) Seeker->Destroy();
		if (Phonograph.IsValid() && !Phonograph->GetHolder()) Phonograph->Destroy();
	}
	Super::EndPlay(EndPlayReason);
}

void ASoundSeekerNestActor::FillInTestLevel()
{
	if (!ARoundState::AreAllPlayersLoaded(GetWorld())) return;
	GetWorldTimerManager().ClearTimer(TestLevelTimer);
	FillNest(true);
}

void ASoundSeekerNestActor::HandleMapReady(int32 Seed)
{
	const AMapGenDirector* Director = AMapGenDirector::Find(GetWorld());
	FillNest(Director && !Director->IsWithoutMonsters());
}

void ASoundSeekerNestActor::FillNest(bool bWithMonsters)
{
	UWorld* World = GetWorld();
	if (!World || GetNetMode() == NM_Client || bFilled) return;
	bFilled = true;

	// 음악이 먼저 흐르고 있어야 거미가 깨어 있는 순간이 없습니다
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (APhonographItem* Item = PhonographClass ? World->SpawnActor<APhonographItem>(PhonographClass, PhonographPoint->GetComponentLocation(), PhonographPoint->GetComponentRotation(), Params) : nullptr)
	{
		Phonograph = Item;
		Item->PlayUntilTaken();
		Item->OnTaken.AddUObject(this, &ASoundSeekerNestActor::HandleTaken);
	}

	int32 OnWalls = 0, OnFloor = 0;
	if (bWithMonsters && SeekerClass)
	{
		// 판마다 다른 자리에 붙도록 자리를 섞고, 바위를 못 찾은 자리는 다음 자리로 넘어갑니다
		TArray<FTransform> Walls = WallSpots;
		for (int32 Index = Walls.Num() - 1; Index > 0; --Index) Walls.Swap(Index, FMath::RandRange(0, Index));
		for (const FTransform& Spot : Walls)
		{
			if (OnWalls >= WallSeekers) break;
			if (ASoundSeekerMonster* Seeker = SpawnOnWall(Spot * GetActorTransform())) { Seekers.Add(Seeker); ++OnWalls; }
		}
		TArray<FVector> Floors = FloorSpots;
		for (int32 Index = Floors.Num() - 1; Index > 0; --Index) Floors.Swap(Index, FMath::RandRange(0, Index));
		for (const FVector& Spot : Floors)
		{
			if (OnFloor >= FloorSeekers) break;
			if (ASoundSeekerMonster* Seeker = SpawnOnFloor(GetActorTransform().TransformPosition(Spot))) { Seekers.Add(Seeker); ++OnFloor; }
		}
	}
	UE_LOG(LogDimhallow, Log, TEXT("[Nest][Server] Nest filled: %d living spiders on the walls, %d on the floor, %d for show, phonograph %s"), OnWalls, OnFloor, Decorations.Num(), *GetNameSafe(Phonograph.Get()));
}

void ASoundSeekerNestActor::HangDecorations()
{
	UWorld* World = GetWorld();
	if (!World || GetNetMode() == NM_DedicatedServer || !SeekerClass || Decorations.Num() > 0) return;
	// 복제하지 않고 컴퓨터마다 따로 그립니다. 자리가 정해져 있어 모두에게 같은 모습입니다
	const ASoundSeekerMonster* Look = SeekerClass->GetDefaultObject<ASoundSeekerMonster>();
	for (const FTransform& Spot : DecorationSpots)
	{
		const FTransform Place = Spot * GetActorTransform();
		FHitResult Rock;
		// 바위를 못 찾은 자리는 허공에 뜨지 않게 건너뜁니다
		if (!FindRock(Place, Rock)) continue;
		USkeletalMeshComponent* Body = NewObject<USkeletalMeshComponent>(this);
		Body->SetupAttachment(Root);
		Body->RegisterComponent();
		Look->DressAsDecoration(Body, Rock.ImpactPoint, Rock.ImpactNormal, Place.GetUnitAxis(EAxis::Z));
		Decorations.Add(Body);
	}
}

bool ASoundSeekerNestActor::FindRock(const FTransform& Place, FHitResult& OutHit) const
{
	const FVector Out = Place.GetUnitAxis(EAxis::X);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SoundNestWall), true, this);
	return GetWorld()->LineTraceSingleByObjectType(OutHit, Place.GetLocation() + Out * WallReach, Place.GetLocation() - Out * WallReach, FCollisionObjectQueryParams(ECC_WorldStatic), Params)
		&& !OutHit.bStartPenetrating;
}

ASoundSeekerMonster* ASoundSeekerNestActor::SpawnOnWall(const FTransform& Place)
{
	FHitResult Wall, Floor;
	if (!FindRock(Place, Wall)) return nullptr;

	// 떨어져 내릴 바닥: 벽에서 몸통 너비만큼 나온 자리의 바로 아래
	const FVector Flat = FVector(Wall.ImpactNormal.X, Wall.ImpactNormal.Y, 0.0f).GetSafeNormal();
	if (Flat.IsNearlyZero()) return nullptr;
	const float HalfHeight = SeekerClass->GetDefaultObject<ASoundSeekerMonster>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SoundNestWall), true, this);
	for (const float Away : { 90.0f, 140.0f, 190.0f })
	{
		const FVector From = Wall.ImpactPoint + Flat * Away;
		if (!GetWorld()->LineTraceSingleByObjectType(Floor, From, From - FVector(0.0f, 0.0f, 600.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Params) || Floor.ImpactNormal.Z < 0.7f) continue;
		ASoundSeekerMonster* Seeker = SpawnOnFloor(Floor.ImpactPoint + FVector(0.0f, 0.0f, HalfHeight));
		if (Seeker) Seeker->HangInNest(Wall.ImpactPoint, Wall.ImpactNormal);
		return Seeker;
	}
	return nullptr;
}

ASoundSeekerMonster* ASoundSeekerNestActor::SpawnOnFloor(const FVector& Point)
{
	FHitResult Floor;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(SoundNestFloor), true, this);
	if (!GetWorld()->LineTraceSingleByObjectType(Floor, Point + FVector(0.0f, 0.0f, 60.0f), Point - FVector(0.0f, 0.0f, 300.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Query)) return nullptr;
	const float HalfHeight = SeekerClass->GetDefaultObject<ASoundSeekerMonster>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ASoundSeekerMonster* Seeker = GetWorld()->SpawnActor<ASoundSeekerMonster>(SeekerClass, Floor.ImpactPoint + FVector(0.0f, 0.0f, HalfHeight + 5.0f), FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f), Params);
	if (Seeker) Seeker->SettleInNest(GetActorLocation(), WanderRadius);
	return Seeker;
}

void ASoundSeekerNestActor::HandleTaken(APhonographItem* Item)
{
	if (WakeRadius <= 0.0f) return;
	if (WakeDelay <= 0.0f) { WakeNest(); return; }
	// 음악이 끊겨도 깨어날 때까지는 얼떨떨하게 멈춰 있습니다. 바로 옆에 거미가 있어도 빠져나갈 틈이 보장됩니다
	for (const TWeakObjectPtr<ASoundSeekerMonster>& Seeker : Seekers)
		if (Seeker.IsValid()) Seeker->DazeFor(WakeDelay);
	GetWorldTimerManager().SetTimer(WakeTimer, this, &ASoundSeekerNestActor::WakeNest, WakeDelay, false);
}

void ASoundSeekerNestActor::WakeNest()
{
	for (const TWeakObjectPtr<ASoundSeekerMonster>& Seeker : Seekers)
		if (Seeker.IsValid()) Seeker->DazeFor(0.0f);
	// 음악이 끊긴 자리로 온 둥지가 몰려듭니다. 그사이 조용히 걸어 나간 사람은 못 찾습니다. 다시 틀어 둔 음악 안의 거미는 듣지 못합니다
	if (USoundSourceSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
		Sounds->ReportSound(PhonographPoint->GetComponentLocation(), WakeRadius, this);
	UE_LOG(LogDimhallow, Log, TEXT("[Nest][Server] The nest wakes"));
}
