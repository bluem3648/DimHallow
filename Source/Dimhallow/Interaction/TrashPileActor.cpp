#include "Interaction/TrashPileActor.h"
#include "Items/SedativeItem.h"
#include "Items/BandageItem.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dimhallow.h"
#include "DimhallowCharacter.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Items/ItemBase.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/FaceClingerMonster.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ATrashPileActor::ATrashPileActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetUpdateFrequency(10.0f);

	Pile = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pile"));
	SetRootComponent(Pile);
	Pile->SetMobility(EComponentMobility::Movable);
	Pile->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Pile->SetReceivesDecals(false);

	const TCHAR* Dir = TEXT("/Game/MapGen/Modules/Junkyard/Search/");
	auto Mesh = [Dir](const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s%s.%s"), Dir, Name, Name));
	};
	for (const TCHAR* Name : { TEXT("SM_Trash_Pile_A"), TEXT("SM_Trash_Pile_B"), TEXT("SM_Trash_Pile_C"), TEXT("SM_Trash_Pile_D"), TEXT("SM_Trash_Pile_E") })
		if (UStaticMesh* Found = Mesh(Name)) PileMeshes.Add(Found);
	for (const TCHAR* Name : { TEXT("SM_Trash_Can"), TEXT("SM_Trash_Bag"), TEXT("SM_Trash_Bottle"), TEXT("SM_Trash_Toaster"), TEXT("SM_Trash_Drawer"), TEXT("SM_Trash_OilCan") })
		if (UStaticMesh* Found = Mesh(Name)) LooseMeshes.Add(Found);
	CanMesh = Mesh(TEXT("SM_Trash_Can"));
	for (int32 i = 0; i < 6; ++i)
		if (UStaticMesh* Found = Mesh(*FString::Printf(TEXT("SM_Rat_Run%d"), i))) RatPoses.Add(Found);

	auto Find = [this](const TCHAR* Path, float Weight)
	{
		ConstructorHelpers::FClassFinder<AItemBase> Class(Path);
		if (!Class.Succeeded()) return;
		FMapGenItemEntry& Entry = Items.AddDefaulted_GetRef();
		Entry.ItemClass = Class.Class;
		Entry.Weight = Weight;
	};
	Find(TEXT("/Game/Items/BP_Item_Valuable_Coin"), 4.0f);
	Find(TEXT("/Game/Items/BP_Item_Valuable_Totem"), 1.5f);
	Find(TEXT("/Game/Items/BP_Item_Ammo"), 2.0f);
	Find(TEXT("/Game/Items/BP_Item_Flare"), 2.0f);
	Find(TEXT("/Game/Items/BP_Item_Medkit"), 1.0f);
	// 진정제는 블루프린트 없이 C++ 클래스를 그대로 씁니다
	{
		FMapGenItemEntry& Entry = Items.AddDefaulted_GetRef();
		Entry.ItemClass = ASedativeItem::StaticClass();
		Entry.Weight = 1.2f;
		FMapGenItemEntry& Roll = Items.AddDefaulted_GetRef();
		Roll.ItemClass = ABandageItem::StaticClass();
		Roll.Weight = 1.5f;
	}
	Find(TEXT("/Game/Items/BP_Item_Flashlight"), 0.7f);
	Find(TEXT("/Game/Items/BP_Item_Radio"), 0.7f);

	auto Sound = [](const TCHAR* Path) { return LoadObject<USoundBase>(nullptr, Path); };
	RummageSound = Sound(TEXT("/Game/Audio/Module/Trash_Rummage.Trash_Rummage"));
	CollapseSound = Sound(TEXT("/Game/Audio/Module/Trash_Collapse.Trash_Collapse"));
	for (const TCHAR* Path : { TEXT("/Game/Audio/Module/Trash_Rats_01.Trash_Rats_01"), TEXT("/Game/Audio/Module/Trash_Rats_02.Trash_Rats_02") })
		if (USoundBase* Squeal = Sound(Path)) RatSounds.Add(Squeal);
	for (int32 i = 1; i <= 7; ++i)
		if (USoundBase* Clang = Sound(*FString::Printf(TEXT("/Game/Audio/Module/Trash_Can_%02d.Trash_Can_%02d"), i, i))) CanSounds.Add(Clang);
}

void ATrashPileActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATrashPileActor, Look);
	DOREPLIFETIME(ATrashPileActor, Result);
	DOREPLIFETIME(ATrashPileActor, Searcher);
	DOREPLIFETIME(ATrashPileActor, SearchStart);
}

void ATrashPileActor::BeginPlay()
{
	Super::BeginPlay();
	OnRep_Look();
	// 같은 쓰레기장의 더미가 모두 깔린 다음에 고릅니다
	if (HasAuthority() && GetNetMode() != NM_Client) GetWorldTimerManager().SetTimerForNextTick(this, &ATrashPileActor::PickPiles);
}

void ATrashPileActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (RummageAudio) RummageAudio->Stop();
	Super::EndPlay(EndPlayReason);
}

void ATrashPileActor::PickPiles()
{
	TArray<ATrashPileActor*> Piles;
	for (TActorIterator<ATrashPileActor> It(GetWorld()); It; ++It)
		if (It->GetLevel() == GetLevel()) Piles.Add(*It);
	// 쓰레기장마다 하나만 대표로 고릅니다
	Piles.Sort([](const ATrashPileActor& A, const ATrashPileActor& B) { return A.GetFName().LexicalLess(B.GetFName()); });
	if (Piles.Num() == 0 || Piles[0] != this || IsInUse()) return;

	const int32 Wanted = FMath::Clamp(FMath::RandRange(PilesPerYard.X, FMath::Max(PilesPerYard.X, PilesPerYard.Y)), 0, Piles.Num());
	for (int32 i = Piles.Num() - 1; i > 0; --i) Piles.Swap(i, FMath::RandRange(0, i));
	// 생김새도 섞어서, 다섯 가지를 다 쓰기 전에는 같은 것이 또 나오지 않게 합니다
	const int32 Looks = FMath::Max(PileMeshes.Num(), 1);
	const int32 First = FMath::RandRange(0, Looks - 1);
	for (int32 i = 0; i < Wanted; ++i)
	{
		// 아래쪽은 생김새, 위쪽은 올려 둔 잡동사니의 무작위 씨앗입니다
		Piles[i]->Look = FMath::RandRange(0, 9999) * Looks + (First + i) % Looks;
		Piles[i]->OnRep_Look();
		Piles[i]->ForceNetUpdate();
	}
	UE_LOG(LogDimhallow, Log, TEXT("[Trash][Server] %d of %d piles in use"), Wanted, Piles.Num());
}

void ATrashPileActor::OnRep_Look()
{
	const bool bShown = IsInUse() && PileMeshes.Num() > 0;
	SetActorHiddenInGame(!bShown);
	SetActorEnableCollision(bShown);
	if (!bShown) return;
	Pile->SetStaticMesh(PileMeshes[Look % PileMeshes.Num()]);
	if (Loose.Num() == 0) LayLoosePieces();
	if (Result == ETrashResult::None)
	{
		bSeenWhole = true;
		PrepareRats();
	}
}

double ATrashPileActor::ServerNow() const
{
	const AGameStateBase* State = GetWorld()->GetGameState();
	return State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

float ATrashPileActor::GetSearchProgress() const
{
	return Searcher ? FMath::Clamp(static_cast<float>((ServerNow() - SearchStart) / SearchTime), 0.0f, 1.0f) : 0.0f;
}

FText ATrashPileActor::GetInteractionText_Implementation() const
{
	if (!IsInUse() || Result != ETrashResult::None) return FText::GetEmpty();
	return Searcher
		? FText::Format(NSLOCTEXT("Interaction", "SearchingTrash", "뒤지는 중 {0}%"), FText::AsNumber(FMath::RoundToInt(GetSearchProgress() * 100.0f)))
		: NSLOCTEXT("Interaction", "SearchTrash", "꾹 눌러 뒤지기");
}

bool ATrashPileActor::StartSearchOnServer(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || !IsInUse() || Result != ETrashResult::None || !IsValid(Character) || !Character->CanPlay()) return false;
	if (Searcher && Searcher != Character) return false;
	if (Pile->Bounds.GetBox().ComputeSquaredDistanceToPoint(Character->GetActorLocation()) > FMath::Square(SearchReach)) return false;
	if (Searcher == Character) return true;
	Searcher = Character;
	SearchStart = ServerNow();
	OnRep_Searcher();
	ForceNetUpdate();
	return true;
}

void ATrashPileActor::StopSearchOnServer(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || !Searcher || Searcher != Character) return;
	Searcher = nullptr;
	OnRep_Searcher();
	ForceNetUpdate();
}

ETrashResult ATrashPileActor::RollResult() const
{
	const TPair<ETrashResult, float> Table[] = {
		{ ETrashResult::Item, ItemChance }, { ETrashResult::Nothing, NothingChance }, { ETrashResult::Mask, MaskChance },
		{ ETrashResult::Cans, CansChance }, { ETrashResult::Rats, RatsChance } };
	float Total = 0.0f;
	for (const auto& Row : Table) Total += Row.Value;
	float Roll = FMath::FRand() * Total;
	for (const auto& Row : Table)
	{
		if (Row.Value <= 0.0f) continue;
		Roll -= Row.Value;
		if (Roll < 0.0f) return Row.Key;
	}
	return ETrashResult::Nothing;
}

void ATrashPileActor::FinishSearchOnServer(ADimhallowCharacter* Character, ETrashResult NewResult)
{
	if (!HasAuthority() || Result != ETrashResult::None || NewResult == ETrashResult::None) return;
	Searcher = nullptr;
	OnRep_Searcher();
	Result = NewResult;
	OnRep_Result();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Trash][Server] %s searched %s: %s"), *GetNameSafe(Character), *GetName(), *UEnum::GetValueAsString(Result));

	if (Result == ETrashResult::Item)
	{
		DropItemFor(Character);
	}
	else if (Result == ETrashResult::Cans)
	{
		// 깡통 소리는 뒤진 사람이 낸 소리로 쳐서, 괴물이 그 자리로 몰려옵니다
		if (USoundSourceSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
			Sounds->ReportSound(GetActorLocation(), CansNoiseRadius, Character);
	}
	else if (Result == ETrashResult::Mask && IsValid(Character) && !Character->GetClingingMask())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AFaceClingerMonster* Mask = GetWorld()->SpawnActor<AFaceClingerMonster>(AFaceClingerMonster::StaticClass(),
			GetActorLocation() + FVector(0, 0, Pile->Bounds.BoxExtent.Z + 60.0f), (Character->GetActorLocation() - GetActorLocation()).Rotation(), Params))
			Mask->LatchFromHiding(Character);
	}
}

void ATrashPileActor::DropItemFor(const ADimhallowCharacter* Character)
{
	float Total = 0.0f;
	for (const FMapGenItemEntry& Entry : Items) if (Entry.ItemClass) Total += FMath::Max(Entry.Weight, 0.0f);
	if (Total <= 0.0f) return;
	float Roll = FMath::FRand() * Total;
	TSubclassOf<AItemBase> ItemClass;
	for (const FMapGenItemEntry& Entry : Items)
	{
		if (!Entry.ItemClass || Entry.Weight <= 0.0f) continue;
		ItemClass = Entry.ItemClass;
		Roll -= Entry.Weight;
		if (Roll < 0.0f) break;
	}

	// 뒤진 사람 쪽 더미 가장자리 바로 앞 땅에 놓습니다
	FVector Away = IsValid(Character) ? (Character->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : GetActorForwardVector();
	if (Away.IsNearlyZero()) Away = GetActorForwardVector();
	const float Reach = IsValid(Character) ? FMath::Max(FVector::Dist2D(Character->GetActorLocation(), GetActorLocation()) - 45.0f, 60.0f) : 140.0f;
	FVector Floor = GetActorLocation() + Away * Reach;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(TrashItem), true, this);
	if (IsValid(Character)) Query.AddIgnoredActor(Character);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Floor + FVector(0, 0, 120), Floor - FVector(0, 0, 200), FCollisionObjectQueryParams(ECC_WorldStatic), Query)) Floor = Hit.ImpactPoint;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator Facing(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f);
	AItemBase* Item = GetWorld()->SpawnActor<AItemBase>(ItemClass, FTransform(Facing, Floor), Params);
	if (!Item) return;
	if (const UStaticMeshComponent* Mesh = Item->GetItemMesh(); Mesh && Mesh->GetStaticMesh())
	{
		const FTransform MeshInActor = Mesh->GetComponentTransform().GetRelativeTransform(Item->GetActorTransform());
		const FBox Box = Mesh->GetStaticMesh()->GetBoundingBox().TransformBy(MeshInActor * FTransform(Facing));
		Item->SetActorLocation(Floor + FVector(0.0f, 0.0f, -Box.Min.Z));
	}
	UE_LOG(LogDimhallow, Log, TEXT("[Trash][Server] found %s"), *Item->GetName());
}

void ATrashPileActor::OnRep_Searcher()
{
	if (GetNetMode() == NM_DedicatedServer) return;
	if (!Searcher && RummageAudio)
	{
		RummageAudio->FadeOut(0.15f, 0.0f);
		RummageAudio = nullptr;
	}
}

UAudioComponent* ATrashPileActor::PlayAt(USoundBase* Sound, float Volume, float Pitch) const
{
	if (!Sound || GetNetMode() == NM_DedicatedServer) return nullptr;
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(SoundRadius);
	return UGameplayStatics::SpawnSoundAtLocation(this, Sound, GetActorLocation() + FVector(0, 0, 60), FRotator::ZeroRotator, Volume, Pitch, 0.0f, Attenuation);
}

UStaticMeshComponent* ATrashPileActor::AddPiece(UStaticMesh* Mesh, const FTransform& Transform)
{
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
	Piece->SetMobility(EComponentMobility::Movable);
	Piece->SetStaticMesh(Mesh);
	Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Piece->SetCanEverAffectNavigation(false);
	Piece->SetReceivesDecals(false);
	Piece->SetWorldTransform(Transform);
	Piece->RegisterComponent();
	return Piece;
}

void ATrashPileActor::LayLoosePieces()
{
	if (GetNetMode() == NM_DedicatedServer || LooseMeshes.Num() == 0) return;
	// 씨앗이 같아서 모든 화면에 똑같이 놓입니다
	const FRandomStream Rng(Look);
	const FVector Size = Pile->Bounds.BoxExtent;
	for (int32 i = 0; i < LooseCount; ++i)
	{
		const float Angle = Rng.FRandRange(0.0f, 2.0f * PI);
		const float Out = FMath::Sqrt(Rng.FRand()) * 0.62f;
		const FVector Spot = GetActorLocation() + FVector(FMath::Cos(Angle) * Size.X * Out, FMath::Sin(Angle) * Size.Y * Out, 0.0f);
		UStaticMesh* Mesh = LooseMeshes[Rng.RandRange(0, LooseMeshes.Num() - 1)];
		const FRotator Turn(Rng.FRandRange(-35.0f, 35.0f), Rng.FRandRange(0.0f, 360.0f), Rng.FRandRange(-80.0f, 80.0f));
		FHitResult Hit;
		if (!Mesh || !Pile->LineTraceComponent(Hit, Spot + FVector(0, 0, 300), Spot - FVector(0, 0, 50), FCollisionQueryParams(SCENE_QUERY_STAT(TrashLoose), true))) continue;
		const FTransform Rest(Turn, Hit.ImpactPoint + FVector(0, 0, Mesh->GetBounds().BoxExtent.GetMin() * 0.8f));
		Loose.Add(AddPiece(Mesh, Rest));
		LooseRest.Add(Rest);
	}
}

void ATrashPileActor::LetFall(UStaticMeshComponent* Piece, const FVector& Push)
{
	// 땅과 구조물에만 부딪힙니다. 사람과 괴물은 막지 않고, 줍기 시선도 가리지 않습니다
	Piece->SetCollisionObjectType(ECC_PhysicsBody);
	Piece->SetCollisionResponseToAllChannels(ECR_Ignore);
	Piece->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Piece->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
	Piece->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
	Piece->SetSimulatePhysics(true);
	Piece->SetPhysicsLinearVelocity(Push);
	Piece->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * 400.0f);
}

void ATrashPileActor::OnRep_Result()
{
	if (Result == ETrashResult::None) return;
	// 나중에 들어온 사람에게는 무너진 모습만 보입니다
	if (!bSeenWhole || GetNetMode() == NM_DedicatedServer)
	{
		Sunk = 1.0f;
		Pile->SetWorldScale3D(FVector(1.12f, 1.12f, SearchedHeight));
		for (UStaticMeshComponent* Piece : Loose) if (Piece) Piece->DestroyComponent();
		Loose.Reset();
		return;
	}

	PlayAt(CollapseSound, 1.0f, 1.0f);
	for (UStaticMeshComponent* Piece : Loose)
	{
		const FVector Out = (Piece->GetComponentLocation() - GetActorLocation()).GetSafeNormal2D();
		LetFall(Piece, Out * FMath::FRandRange(60.0f, 180.0f) + FVector(0, 0, FMath::FRandRange(50.0f, 170.0f)));
	}
	SettleLeft = 6.0f;

	if (Result == ETrashResult::Cans && CanMesh)
	{
		for (int32 i = 0; i < CanCount; ++i)
		{
			const FVector Out = FRotator(0, FMath::FRandRange(0.0f, 360.0f), 0).Vector();
			UStaticMeshComponent* Can = AddPiece(CanMesh, FTransform(FMath::VRand().Rotation(), Pile->Bounds.Origin + Out * FMath::FRandRange(5.0f, 45.0f) + FVector(0, 0, Pile->Bounds.BoxExtent.Z + FMath::FRandRange(5.0f, 60.0f))));
			LetFall(Can, Out * FMath::FRandRange(80.0f, 260.0f) + FVector(0, 0, FMath::FRandRange(60.0f, 240.0f)));
			Loose.Add(Can);
		}
		ClangsLeft = 14;
	}
	else if (Result == ETrashResult::Rats)
	{
		ReleaseRats();
	}
}

void ATrashPileActor::ReleaseRats()
{
	if (RatMeshes.Num() == 0) return;
	if (RatSounds.Num() > 0) PlayAt(RatSounds[FMath::RandRange(0, RatSounds.Num() - 1)], 1.0f, FMath::FRandRange(0.95f, 1.05f));
	RatClock = 0.0f;
	// 내 화면의 사람 쪽으로 더 많이 쏟아져 나와 발밑을 스쳐 지나갑니다
	const APawn* Viewer = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
	const float Toward = Viewer ? (Viewer->GetActorLocation() - GetActorLocation()).Rotation().Yaw : 0.0f;
	for (int32 i = 0; i < RatCount; ++i)
	{
		FRat Rat;
		Rat.Direction = FRotator(0, Toward + FMath::FRandRange(-1.0f, 1.0f) * (i % 4 ? 45.0f : 180.0f), 0).Vector();
		Rat.Speed = RatSpeed * FMath::FRandRange(0.75f, 1.25f);
		Rat.Phase = FMath::FRand() * RatPoses.Num();
		Rat.Delay = FMath::FRandRange(0.0f, 2.0f);
		const float Size = FMath::FRandRange(0.9f, 1.35f);
		Rat.Place = FTransform(Rat.Direction.Rotation(), Pile->Bounds.Origin + Rat.Direction * FMath::FRandRange(0.0f, 50.0f) + FVector(0, 0, Pile->Bounds.BoxExtent.Z * 0.3f), FVector(Size));
		Rats.Add(Rat);
	}
}

void ATrashPileActor::PrepareRats()
{
	if (GetNetMode() == NM_DedicatedServer || RatMeshes.Num() > 0) return;
	// 자세마다 묶음 하나로 그립니다. 컴포넌트의 메시를 매 프레임 바꾸면 엔진이 그릴 준비를 계속 다시 하느라 보이지 않습니다
	for (UStaticMesh* Pose : RatPoses)
	{
		UInstancedStaticMeshComponent* Mesh = NewObject<UInstancedStaticMeshComponent>(this);
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetStaticMesh(Pose);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetReceivesDecals(false);
		Mesh->SetWorldLocation(GetActorLocation());
		Mesh->RegisterComponent();
		TArray<FTransform> Empty;
		Empty.Init(FTransform(FQuat::Identity, GetActorLocation(), FVector::ZeroVector), RatCount);
		Mesh->AddInstances(Empty, false, true);
		RatMeshes.Add(Mesh);
	}
}

void ATrashPileActor::DrawRats()
{
	for (int32 Pose = 0; Pose < RatMeshes.Num(); ++Pose)
	{
		TArray<FTransform> Places;
		Places.Reserve(Rats.Num());
		for (const FRat& Rat : Rats)
		{
			const float Since = RatClock - Rat.Delay;
			const bool bShown = Since >= 0.0f && static_cast<int32>(Since * 22.0f + Rat.Phase) % RatMeshes.Num() == Pose;
			Places.Add(bShown ? Rat.Place : FTransform(FQuat::Identity, Rat.Place.GetLocation(), FVector::ZeroVector));
		}
		RatMeshes[Pose]->BatchUpdateInstancesTransforms(0, Places, true, true, true);
	}
}

void ATrashPileActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsInUse()) return;

	if (HasAuthority() && Searcher)
	{
		if (!IsValid(Searcher) || !Searcher->CanPlay() || Searcher->GetClingingMask()
			|| Pile->Bounds.GetBox().ComputeSquaredDistanceToPoint(Searcher->GetActorLocation()) > FMath::Square(SearchReach))
			StopSearchOnServer(Searcher);
		else if (ServerNow() - SearchStart >= SearchTime)
			FinishSearchOnServer(Searcher, RollResult());
	}
	if (GetNetMode() == NM_DedicatedServer) return;

	if (Searcher && Result == ETrashResult::None)
	{
		// 멀어서 바로 멈춘 소리를 매 순간 다시 틀지 않게, 소리 길이만큼 지난 뒤에만 이어 틉니다
		const float Now = GetWorld()->GetTimeSeconds();
		if (RummageSound && (!RummageAudio || Now >= NextRummage))
		{
			RummageAudio = PlayAt(RummageSound, 1.0f, 1.0f);
			NextRummage = Now + FMath::Max(RummageSound->GetDuration(), 0.5f);
		}
		// 뒤지는 동안 위에 얹힌 것들이 덜그럭거립니다
		for (int32 i = 0; i < Loose.Num() && i < LooseRest.Num(); ++i)
		{
			const float Time = GetWorld()->GetTimeSeconds() * 17.0f + i * 2.3f;
			const float Strength = FMath::Square(FMath::Max(FMath::Sin(Time * 0.23f), 0.0f));
			FTransform Shaken = LooseRest[i];
			Shaken.AddToTranslation(FVector(FMath::Sin(Time), FMath::Cos(Time * 1.3f), FMath::Abs(FMath::Sin(Time * 0.9f))) * 1.6f * Strength);
			Shaken.SetRotation(FRotator(FMath::Sin(Time * 1.1f) * 5.0f * Strength, 0, FMath::Cos(Time) * 5.0f * Strength).Quaternion() * Shaken.GetRotation());
			Loose[i]->SetWorldTransform(Shaken);
		}
	}

	if (Result != ETrashResult::None && Sunk < 1.0f)
	{
		Sunk = FMath::Min(Sunk + DeltaSeconds / 0.45f, 1.0f);
		const float Alpha = FMath::InterpEaseIn(0.0f, 1.0f, Sunk, 2.0f);
		Pile->SetWorldScale3D(FMath::Lerp(FVector::OneVector, FVector(1.12f, 1.12f, SearchedHeight), Alpha));
		if (Sunk >= 1.0f)
		{
			// 충돌 모양도 가라앉은 크기로 다시 만들고, 예전 높이에 얹혀 있던 것들을 깨워 마저 떨어뜨립니다
			Pile->RecreatePhysicsState();
			for (UStaticMeshComponent* Piece : Loose) if (Piece && Piece->IsSimulatingPhysics()) Piece->WakeAllRigidBodies();
		}
	}

	if (ClangsLeft > 0 && (NextClang -= DeltaSeconds) <= 0.0f)
	{
		--ClangsLeft;
		NextClang = FMath::FRandRange(0.04f, 0.17f);
		if (CanSounds.Num() > 0) PlayAt(CanSounds[FMath::RandRange(0, CanSounds.Num() - 1)], FMath::FRandRange(0.5f, 0.9f), FMath::FRandRange(0.9f, 1.4f));
	}

	if (SettleLeft > 0.0f && (SettleLeft -= DeltaSeconds) <= 0.0f)
	{
		for (UStaticMeshComponent* Piece : Loose)
		{
			if (!Piece) continue;
			Piece->SetSimulatePhysics(false);
			Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}

	if (Rats.Num() > 0)
	{
		RatClock += DeltaSeconds;
		// 벽 검사에서는 더미를 빼고, 발밑 검사에는 넣어서 더미 위를 타고 내려옵니다
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(TrashRat), false, this);
		const FCollisionQueryParams FloorQuery(SCENE_QUERY_STAT(TrashRatFloor), true);
		for (FRat& Rat : Rats)
		{
			const float Since = RatClock - Rat.Delay;
			if (Since < 0.0f) continue;
			// 조금씩 방향을 틀며 달리고, 벽에 닿으면 돌아섭니다
			Rat.Direction = FRotator(0, FMath::Sin(Since * 5.0f + Rat.Phase * 3.0f) * 90.0f * DeltaSeconds, 0).RotateVector(Rat.Direction);
			const FVector From = Rat.Place.GetLocation();
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByObjectType(Hit, From + FVector(0, 0, 12), From + FVector(0, 0, 12) + Rat.Direction * 45.0f, FCollisionObjectQueryParams(ECC_WorldStatic), Query))
				Rat.Direction = FRotator(0, 200.0f * DeltaSeconds * (Rat.Phase > 3.0f ? 4.0f : -4.0f), 0).RotateVector(Rat.Direction);
			FVector To = From + Rat.Direction * Rat.Speed * DeltaSeconds;
			FVector Up = FVector::UpVector;
			if (GetWorld()->LineTraceSingleByObjectType(Hit, To + FVector(0, 0, 90), To - FVector(0, 0, 150), FCollisionObjectQueryParams(ECC_WorldStatic), FloorQuery))
			{
				To.Z = FMath::FInterpTo(From.Z, Hit.ImpactPoint.Z, DeltaSeconds, 18.0f);
				Up = Hit.ImpactNormal;
			}
			Rat.Place.SetLocation(To);
			Rat.Place.SetRotation(FRotationMatrix::MakeFromZX(Up, Rat.Direction).ToQuat());
		}
		DrawRats();
		if (RatClock >= RatTime)
		{
			for (UInstancedStaticMeshComponent* Mesh : RatMeshes) if (Mesh) Mesh->DestroyComponent();
			RatMeshes.Reset();
			Rats.Reset();
		}
	}
}
