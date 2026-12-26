// Copyright Epic Games, Inc. All Rights Reserved.

#include "MapGen/StartLiftActor.h"
#include "Dimhallow.h"
#include "DimhallowCharacter.h"
#include "Match/RoundState.h"
#include "Match/SubMission.h"
#include "MapGen/GroundCutSubsystem.h"
#include "Interaction/LiftButtonPost.h"
#include "Interaction/QuotaMonitor.h"
#include "Interaction/ShoppingCartActor.h"
#include "Inventory/InventoryComponent.h"
#include "Items/ItemBase.h"
#include "Items/PhonographItem.h"
#include "Items/KeycardItem.h"
#include "Items/ValuableItem.h"
#include "Shop/RoomBank.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Shop/ShopRules.h"
#include "Engine/OverlapResult.h"
#include "Engine/HitResult.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "Multiplayer/LoadingScreenSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace
{
	/** Top of the deck's tread plates, from the lift's origin */
	constexpr float DeckTop = 2.0f;

	/** Half the deck inside its railings */
	constexpr float DeckHalf = 186.0f;

	/** How tall the box is that collects whatever lies on the deck */
	constexpr float DeckBoxHeight = 80.0f;

	/** Where the button sits on the post inside an SM_Exit_LiftPlatform, from the lift's origin (BUTTON_AT in build_exit.py) */
	const FVector PostButtonAt(-176.0f, 0.0f, 110.0f);
}

AStartLiftActor::AStartLiftActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	LiftButton = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LiftButton"));
	LiftButton->SetupAttachment(RootComponent);
	LiftButton->SetUsingAbsoluteLocation(true);
	LiftButton->SetUsingAbsoluteRotation(true);
	LiftButton->SetUsingAbsoluteScale(true);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ButtonMesh(TEXT("/Game/MapGen/Modules/Exit/Meshes/SM_Exit_LiftButton.SM_Exit_LiftButton"));
	if (ButtonMesh.Succeeded()) LiftButton->SetStaticMesh(ButtonMesh.Object);
	// 버튼 메시는 모양만 있습니다. 누르는 판정은 조금 큰 ButtonHit 상자가 받습니다.
	LiftButton->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LiftButton->SetVisibility(false);
	// 쉘터 리프트의 버튼은 리프트 앞 바닥에 따로 선 기둥에 붙어, 리프트가 오르내려도 제자리에 있습니다
	ButtonPost = LiftButtonPost::Create(this, RootComponent);

	// 버튼과 발판을 겨누면 이 액터가 상호작용 대상이 되도록, 시선(Visibility)만 막는 상자를 둡니다. 몸이나 물건은 막지 않습니다.
	auto MakeAimBox = [this](const TCHAR* Name, const FVector& Extent)
	{
		UBoxComponent* Box = CreateDefaultSubobject<UBoxComponent>(Name);
		Box->SetupAttachment(RootComponent);
		Box->SetUsingAbsoluteLocation(true);
		Box->SetUsingAbsoluteRotation(true);
		Box->SetUsingAbsoluteScale(true);
		Box->SetBoxExtent(Extent);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Box->SetCollisionObjectType(ECC_WorldDynamic);
		Box->SetCollisionResponseToAllChannels(ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Box->SetCanEverAffectNavigation(false);
		return Box;
	};
	ButtonHit = MakeAimBox(TEXT("ButtonHit"), FVector(8.0f, 12.0f, 12.0f));
	DeckHit = MakeAimBox(TEXT("DeckHit"), FVector(DeckHalf, DeckHalf, 1.0f));

	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultLiftMove(TEXT("/Game/Audio/Interaction/Lift_Move.Lift_Move"));
	if (DefaultLiftMove.Succeeded()) LiftMoveSound = DefaultLiftMove.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultLiftArrive(TEXT("/Game/Audio/Interaction/Lift_Arrive.Lift_Arrive"));
	if (DefaultLiftArrive.Succeeded()) LiftArriveSound = DefaultLiftArrive.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultPlace(TEXT("/Game/Audio/Interaction/Lift_Place.Lift_Place"));
	if (DefaultPlace.Succeeded()) PlaceSound = DefaultPlace.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultSell(TEXT("/Game/Audio/Interaction/Shop_Sell.Shop_Sell"));
	if (DefaultSell.Succeeded()) SellSound = DefaultSell.Object;
	// 짧고 메마른 소리여야 합니다. 팔지 않는 물건이 같이 다녀올 때마다 울립니다
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultReject(TEXT("/Game/Audio/Interaction/Lift_Reject.Lift_Reject"));
	if (DefaultReject.Succeeded()) RejectSound = DefaultReject.Object;
	// 할당량을 채워 리프트가 혼자 출발할 때 나는 짧은 신호음
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultDelivery(TEXT("/Game/Audio/Interaction/Lift_Delivery.Lift_Delivery"));
	if (DefaultDelivery.Succeeded()) DeliverySound = DefaultDelivery.Object;
	QuotaMonitorClass = AQuotaMonitor::StaticClass();
	CartClass = AShoppingCartActor::StaticClass();
}

void AStartLiftActor::BeginPlay()
{
	Super::BeginPlay();
	FindLift();
	UpdateLift();
	UpdateFade();

	// 쉘터의 시작 리프트는 맵 지형보다 아래에서 출발합니다. 지형은 그리기만 파내져 있고(안전지대) 충돌은 남아 있으므로,
	// 리프트 위 기둥에 있는 사람은 땅 전부를 무시하고 올라오게 합니다. 캐릭터 움직임은 서버와 조종하는 컴퓨터가 같이 계산하므로 양쪽에서 검사합니다.
	if (const UGroundCutSubsystem* Ground = UGroundCutSubsystem::Get(this))
		for (AActor* Actor : Ground->GetGroundActors()) Terrain.Add(Actor);
	// 땅을 알고 나서 세워야 기둥이 땅 충돌 위가 아니라 쉘터 바닥에 섭니다
	PlaceButtonPost();
	if (LiftActor && Terrain.Num() > 0)
		GetWorldTimerManager().SetTimer(ShaftTimer, this, &AStartLiftActor::UpdateShaftRiders, ShaftCheckInterval, true);

	if (HasAuthority() && LiftActor)
		GetWorldTimerManager().SetTimer(DeckWatchTimer, this, &AStartLiftActor::WatchDeck, DeckWatchInterval, true);

	// 할당량 모니터는 화면에만 보이는 것이라 컴퓨터마다 따로 세웁니다. 판이 진행되는 맵(라운드 상태가 있는 곳)에서만 둡니다
	if (LiftActor && GetNetMode() != NM_DedicatedServer && QuotaMonitorClass && ARoundState::Find(GetWorld()))
	{
		FActorSpawnParameters Spawn;
		Spawn.Owner = this;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FTransform Where(FRotator(0.0f, QuotaMonitorYaw, 0.0f), QuotaMonitorOffset);
		QuotaMonitor = GetWorld()->SpawnActor<AQuotaMonitor>(QuotaMonitorClass, Where * GetActorTransform(), Spawn);
	}

	// 판이 진행되는 맵에서는 리프트 옆에 카트를 한 대 세워 둡니다. 서버가 세우고 복제합니다
	if (HasAuthority() && ARoomBank::Get(this) && CartClass && ARoundState::Find(GetWorld()))
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		const FTransform Where(FRotator(0.0f, CartYaw, 0.0f), CartOffset);
		const AShoppingCartActor* Cart = GetWorld()->SpawnActor<AShoppingCartActor>(CartClass, Where * GetActorTransform(), Spawn);
		UE_LOG(LogDimhallow, Log, TEXT("[Start][Server] Cart left beside the start lift: %s"), *GetNameSafe(Cart));
	}
}

void AStartLiftActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (QuotaMonitor) QuotaMonitor->Destroy();
	GetWorldTimerManager().ClearTimer(ShaftTimer);
	GetWorldTimerManager().ClearTimer(DeckWatchTimer);
	for (const TWeakObjectPtr<UPrimitiveComponent>& Body : ShaftRiders) SetIgnoreTerrain(Body.Get(), false);
	ShaftRiders.Reset();
	Super::EndPlay(EndPlayReason);
}

bool AStartLiftActor::IsOverDeck(const UWorld* World, const FVector& Location)
{
	for (TActorIterator<AStartLiftActor> It(World); It; ++It)
	{
		if (!It->LiftActor) continue;
		const FVector Local = It->LiftActor->GetActorTransform().InverseTransformPosition(Location);
		if (FMath::Abs(Local.X) <= DeckHalf && FMath::Abs(Local.Y) <= DeckHalf && Local.Z > -10.0f && Local.Z < DeckBoxHeight) return true;
	}
	return false;
}

void AStartLiftActor::WatchDeck()
{
	// 오르내리는 동안은 리프트가 물건을 붙잡고 있으므로, 위에 멈춰 있을 때만 봅니다
	if (!IsReadyForCall(ServerNow()))
	{
		WatchedItems.Reset();
		return;
	}
	TArray<AItemBase*> Now;
	FindItemsOnDeck(Now);
	const FTransform Lift = LiftActor->GetActorTransform();
	for (const TWeakObjectPtr<AItemBase>& Watched : WatchedItems)
	{
		AItemBase* Item = Watched.Get();
		if (!Item || Now.Contains(Item) || Item->GetHolder() || Item->GetGrabbedBy()) continue;
		const UStaticMeshComponent* Mesh = Item->GetItemMesh();
		const FVector Local = Lift.InverseTransformPosition(Mesh->Bounds.Origin);
		UE_LOG(LogDimhallow, Log, TEXT("[Start][Server] %s left the deck by itself, now at %s from the lift"), *Item->GetName(), *Local.ToCompactString());
		if (Local.Z > -DeckFallDepth || !Mesh->GetStaticMesh()) continue;
		// 발판 밑으로 빠진 것은 다시 올려놓습니다
		const FRotator Rotation(0.0f, Item->GetActorRotation().Yaw, 0.0f);
		const FBoxSphereBounds Bounds = Mesh->GetStaticMesh()->GetBounds().TransformBy(FTransform(FQuat::Identity, FVector::ZeroVector, Mesh->GetRelativeScale3D()));
		FVector Centre;
		if (!FindFreeSpot(Item, Bounds.BoxExtent.ComponentMax(FVector(1.0f)), Rotation, Centre)) continue;
		Item->OnDropped(Centre - Rotation.RotateVector(Bounds.Origin), Rotation);
		Now.Add(Item);
		UE_LOG(LogDimhallow, Log, TEXT("[Start][Server] %s fell under the deck and was put back"), *Item->GetName());
	}
	WatchedItems.Reset();
	for (AItemBase* Item : Now) WatchedItems.Add(Item);
}

void AStartLiftActor::UpdateShaftRiders()
{
	// 내려간 리프트 아래 1m부터 다 올라간 리프트 위 2m까지의 기둥에 몸이 걸친 캐릭터는 땅을 통과하고, 빠져나가면 다시 땅을 밟습니다.
	const FVector Base = LiftStart.GetLocation();
	const float Bottom = -100.0f;
	const float Top = LiftTravel + 200.0f;
	const FVector Centre = Base + FVector(0.0f, 0.0f, (Top + Bottom) * 0.5f);
	const FCollisionShape Column = FCollisionShape::MakeBox(FVector(ShaftHalfWidth, ShaftHalfWidth, (Top - Bottom) * 0.5f));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(StartLiftShaft), false, this);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Centre, LiftStart.GetRotation(), FCollisionObjectQueryParams(ECC_Pawn), Column, Params);

	TSet<TWeakObjectPtr<UPrimitiveComponent>> Inside;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		UPrimitiveComponent* Body = Overlap.GetComponent();
		if (Body && Cast<APawn>(Body->GetOwner()) && Body == Body->GetOwner()->GetRootComponent()) Inside.Add(Body);
	}
	for (const TWeakObjectPtr<UPrimitiveComponent>& Body : Inside)
		if (!ShaftRiders.Contains(Body)) SetIgnoreTerrain(Body.Get(), true);
	for (const TWeakObjectPtr<UPrimitiveComponent>& Body : ShaftRiders)
		if (!Inside.Contains(Body)) SetIgnoreTerrain(Body.Get(), false);
	ShaftRiders = MoveTemp(Inside);
}

void AStartLiftActor::SetIgnoreTerrain(UPrimitiveComponent* Body, bool bIgnore) const
{
	// 캐릭터는 캡슐로 움직이므로 캡슐에만 겁니다. 리프트와 쉘터는 그대로 밟히고, 땅만 없는 것처럼 지나갑니다.
	if (!Body || Body != (Body->GetOwner() ? Body->GetOwner()->GetRootComponent() : nullptr) || !Cast<APawn>(Body->GetOwner())) return;
	for (const TWeakObjectPtr<AActor>& Ground : Terrain)
		if (Ground.IsValid()) Body->IgnoreActorWhenMoving(Ground.Get(), bIgnore);
}

void AStartLiftActor::FindLift()
{
	// 같은 모듈 안의 리프트를 찾아 움직일 수 있게 합니다. 서버에서도 움직여야 몸이 리프트를 따라 올라갑니다.
	if (const ULevel* Level = GetLevel())
		for (AActor* Actor : Level->Actors)
			if (AStaticMeshActor* Mesh = Cast<AStaticMeshActor>(Actor))
			{
				const UStaticMesh* Asset = Mesh->GetStaticMeshComponent()->GetStaticMesh();
				if (!Asset) continue;
				// 쉘터 리프트는 버튼이 없고, 앞 난간 통로 옆 바닥에 선 기둥의 버튼을 밖에서 누릅니다.
				// 예전 탈출 리프트 모델은 안쪽 기둥에 버튼이 있어 리프트와 같이 움직입니다
				const bool bShelterLift = Asset->GetName() == TEXT("SM_Shelter_StartLift");
				if (bShelterLift || Asset->GetName() == TEXT("SM_Exit_LiftPlatform"))
				{
					LiftActor = Mesh;
					LiftStart = Mesh->GetActorTransform();
					bButtonOnPost = bShelterLift;
					ButtonLocal = PostButtonAt;
					break;
				}
			}
	if (!LiftActor)
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Start] No lift platform in %s"), *GetNameSafe(GetLevel()));
		ButtonHit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		DeckHit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return;
	}
	LiftActor->GetRootComponent()->SetMobility(EComponentMobility::Movable);
	LiftButton->SetVisibility(true);
}

void AStartLiftActor::PlaceButtonPost()
{
	if (!LiftActor || !bButtonOnPost) return;
	// 기둥은 다 올라간 리프트 앞 바닥에 섭니다. 리프트·땅 충돌은 건너뛰어 쉘터 바닥을 찾습니다
	TArray<const AActor*> Ignore = { this, LiftActor.Get() };
	for (const TWeakObjectPtr<AActor>& Ground : Terrain) Ignore.Add(Ground.Get());
	FTransform Top = LiftStart;
	Top.AddToTranslation(FVector(0.0f, 0.0f, LiftTravel));
	const FTransform Stand = LiftButtonPost::FindStand(GetWorld(), Top, ButtonPostOffset, ButtonPostYaw, Ignore);
	ButtonPost->SetWorldTransform(Stand);
	ButtonPost->SetVisibility(true);
	LiftButton->SetWorldLocationAndRotation(Stand.TransformPosition(LiftButtonPost::ButtonAt), Stand.GetRotation());
	ButtonHit->SetWorldLocationAndRotation(Stand.TransformPosition(LiftButtonPost::ButtonAt + FVector(6.0f, 0.0f, 2.0f)), Stand.GetRotation());
}

float AStartLiftActor::RiseCurve(float Rise)
{
	// 덜컹거리며 출발해서 위에서 천천히 멈춥니다.
	Rise = FMath::Clamp(Rise, 0.0f, 1.0f);
	return FMath::Clamp(FMath::SmoothStep(0.0f, 1.0f, Rise) + FMath::Sin(Rise * PI * 6.0f) * 0.02f * (1.0f - Rise), 0.0f, 1.0f);
}

double AStartLiftActor::ServerNow() const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
}

float AStartLiftActor::GetLiftHeight(double Now) const
{
	if (RiseStartTime < 0.0) return 0.0f;
	// 불리면(판매, 보충 요청, 키카드) 갱도 바닥까지 내려갔다가, 잠시 멈춘 뒤 다시 올라옵니다.
	if (CallStartTime >= 0.0 && Now >= CallStartTime)
	{
		const float Elapsed = static_cast<float>(Now - CallStartTime);
		if (Elapsed < CallDownTime) return LiftTravel * (1.0f - FMath::SmoothStep(0.0f, 1.0f, Elapsed / CallDownTime));
		if (Elapsed < CallDownTime + CallWaitTime) return 0.0f;
		return LiftTravel * RiseCurve((Elapsed - CallDownTime - CallWaitTime) / CallRiseTime);
	}
	return LiftTravel * RiseCurve(static_cast<float>(Now - RiseStartTime) / RiseTime);
}

bool AStartLiftActor::IsReadyForCall(double Now) const
{
	if (!LiftActor || RiseStartTime < 0.0 || Now < RiseStartTime + RiseTime) return false;
	return CallStartTime < 0.0 || Now >= CallStartTime + GetCallTime();
}

bool AStartLiftActor::CallOnServer()
{
	if (!HasAuthority()) return false;
	const double Now = ServerNow();
	if (!IsReadyForCall(Now)) return false;
	CallStartTime = Now;
	OnRep_CallStartTime();
	// 시작 연출이 실은 물건은 이번 왕복이 이어서 싣습니다
	bRiseCarrying = false;
	bRiseCarryDone = true;
	ForceNetUpdate();

	// 발판에 놓인 물건을 이번 왕복에 싣습니다. 사람은 자기 발로 발판에 실려 갑니다.
	bCallOpen = true;
	bSettled = false;
	CarryHeight = GetLiftHeight(Now);
	Riders.Reset();
	TArray<AItemBase*> Items;
	FindItemsOnDeck(Items);
	// 리프트가 직접 옮기는 동안은 물리를 멈춥니다. 다 올라와서 놓아주면 다시 물리로 자리 잡습니다
	for (AItemBase* Item : Items)
	{
		Item->SetFloorPhysicsFrozen(true);
		Riders.Add(Item);
	}
	CartRiders.Reset();
	GatherCarts();
	UE_LOG(LogDimhallow, Log, TEXT("[Start][Server] Lift called down for %.1f s with %d item(s) and %d cart(s)"), GetCallTime(), Riders.Num(), CartRiders.Num());
	return true;
}

void AStartLiftActor::OnRep_CallStartTime()
{
	CallDownSound.Reset();
	CallUpSound.Reset();
	SetActorTickEnabled(true);
}

void AStartLiftActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SecondsAlive += DeltaSeconds;
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	if (HasAuthority() && RiseStartTime < 0.0 && GameState)
	{
		// 모두 로딩을 마치면(로딩 화면이 걷히면) 잠시 뒤 올라가기 시작합니다.
		// 로딩 화면 없이 바로 시작한 경우(에디터 Play)에는 모두의 로딩 완료 신호가 오지 않으므로 조금 뒤 그냥 올라갑니다.
		const ULoadingScreenSubsystem* Loading = GetGameInstance() ? GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>() : nullptr;
		if (Loading && Loading->IsShowing()) bSawLoading = true;
		const bool bWaitForPlayers = ARoundState::Find(GetWorld()) != nullptr && bSawLoading;
		if (bWaitForPlayers ? ARoundState::AreAllPlayersLoaded(GetWorld()) : SecondsAlive >= FallbackStartDelay)
		{
			RiseStartTime = GameState->GetServerWorldTimeSeconds() + RiseDelay;
			ForceNetUpdate();
			UE_LOG(LogDimhallow, Log, TEXT("[Start][Server] Lift rises in %.1f s"), RiseDelay);
		}
	}
	UpdateLift();
	UpdateFade();
	const double TickNow = ServerNow();
	if (HasAuthority())
	{
		UpdateRiseOnServer(TickNow);
		UpdateCallOnServer(TickNow);
	}
	// 다 올라가고 화면도 밝아졌으면 더 할 일이 없습니다. 불려 다녀오는 중이거나 실어 올 물건이 있으면 끝날 때까지 움직입니다.
	const bool bCallOver = CallStartTime < 0.0 || TickNow > CallStartTime + GetCallTime() + 0.5;
	if (bFadedIn && GameState && RiseStartTime >= 0.0 && TickNow > RiseStartTime + RiseTime + 0.5 && bCallOver && !bCallOpen && PendingDeliveries.IsEmpty())
	{
		UpdateLift();
		SetActorTickEnabled(false);
	}
}

void AStartLiftActor::UpdateLift()
{
	if (!LiftActor) return;
	const double Now = ServerNow();
	LiftActor->SetActorLocation(LiftStart.GetLocation() + FVector(0, 0, GetLiftHeight(Now)));
	// 발판을 겨누는 상자는 리프트를 따라갑니다. 버튼은 쉘터 리프트면 바닥의 기둥에 그대로 있고, 예전 탈출 리프트 모델이면 안쪽 기둥에 붙어 같이 움직입니다.
	const FTransform Lift = LiftActor->GetActorTransform();
	if (!bButtonOnPost)
	{
		LiftButton->SetWorldLocationAndRotation(Lift.TransformPosition(ButtonLocal), Lift.GetRotation());
		ButtonHit->SetWorldLocationAndRotation(Lift.TransformPosition(ButtonLocal + FVector(6.0f, 0.0f, 2.0f)), Lift.GetRotation());
	}
	DeckHit->SetWorldLocationAndRotation(Lift.TransformPosition(FVector(0.0f, 0.0f, DeckTop - 1.0f)), Lift.GetRotation());
	// 올라가는 동안 모터가 돌고, 다 올라가는 순간 멈추며 잠기는 소리가 납니다. 각 컴퓨터가 같은 시각표로 틉니다
	if (RiseStartTime >= 0.0 && GetNetMode() != NM_DedicatedServer)
	{
		FLiftRideSound::FSettings Settings;
		Settings.Move = LiftMoveSound;
		Settings.Arrive = LiftArriveSound;
		Settings.ArriveLead = LiftArriveLead;
		Settings.Radius = LiftSoundRadius;
		Settings.Volume = LiftSoundVolume;
		RiseSound.Update(this, LiftActor->GetRootComponent(), static_cast<float>(Now - RiseStartTime), RiseTime, Settings);
		// 불려 갈 때는 내려가며 바닥에서 멈추는 소리, 올라오며 위에서 잠기는 소리를 차례로 냅니다
		if (CallStartTime >= 0.0)
		{
			const float Elapsed = static_cast<float>(Now - CallStartTime);
			CallDownSound.Update(this, LiftActor->GetRootComponent(), Elapsed, CallDownTime, Settings);
			CallUpSound.Update(this, LiftActor->GetRootComponent(), Elapsed - CallDownTime - CallWaitTime, CallRiseTime, Settings);
		}
	}
}

void AStartLiftActor::UpdateRiseOnServer(double Now)
{
	// 리프트는 매 프레임 자리를 옮길 뿐 물리로 밀어 올리지 않으므로, 올라가는 발판에 떨어진 물건은 발판에 파묻혀 아래로 빠집니다.
	// 판매하러 다녀올 때처럼 발판 위 물건(카트 포함)을 붙잡아 같이 옮기고, 다 올라가면 놓아줍니다
	if (bRiseCarryDone || bCallOpen || RiseStartTime < 0.0 || Now < RiseStartTime) return;
	const float Height = GetLiftHeight(Now);
	if (!bRiseCarrying)
	{
		bRiseCarrying = true;
		CarryHeight = Height;
		Riders.Reset();
		CartRiders.Reset();
	}
	const bool bRisen = Now >= RiseStartTime + RiseTime;
	if (!bRisen) GatherNewRiders();
	CarryRiders(Height - CarryHeight);
	CarryHeight = Height;
	if (!bRisen) return;
	for (AShoppingCartActor* Cart : CartRiders)
		if (IsValid(Cart)) Cart->SetPhysicsFrozen(false);
	CartRiders.Reset();
	for (AItemBase* Rider : Riders)
		if (IsValid(Rider) && !Rider->GetHolder()) Rider->SetFloorPhysicsFrozen(false);
	Riders.Reset();
	bRiseCarrying = false;
	bRiseCarryDone = true;
	UE_LOG(LogDimhallow, Log, TEXT("[Start][Server] Lift is up; let go of what rode it"));
}

void AStartLiftActor::UpdateCallOnServer(double Now)
{
	if (bCallOpen)
	{
		// 놓인 물건은 리프트와 같이 움직입니다. 가는 도중 발판에 떨어진 것도 그때부터 같이 싣습니다.
		const float Height = GetLiftHeight(Now);
		if (Height < LiftTravel - 1.0f) GatherNewRiders();
		CarryRiders(Height - CarryHeight);
		CarryHeight = Height;
		const float Elapsed = static_cast<float>(Now - CallStartTime);
		if (!bSettled && Elapsed >= CallDownTime) SettleBottom();
		if (Elapsed >= GetCallTime())
		{
			// 다 올라왔습니다. 남은 물건과 실어 온 물건을 놓아줍니다
			CarryRiders(LiftTravel - CarryHeight);
			CarryHeight = LiftTravel;
			// 카트를 먼저 놓아야 안에 든 물건이 카트 바닥에 다시 자리 잡습니다
			for (AShoppingCartActor* Cart : CartRiders)
				if (IsValid(Cart)) Cart->SetPhysicsFrozen(false);
			CartRiders.Reset();
			for (AItemBase* Rider : Riders)
				if (IsValid(Rider) && !Rider->GetHolder()) Rider->SetFloorPhysicsFrozen(false);
			Riders.Reset();
			bCallOpen = false;
		}
	}
	// 실어 올 물건이 있는데 아직 가지러 가지 않았으면, 리프트가 비는 대로 혼자 내려갑니다
	if (!PendingDeliveries.IsEmpty() && ARoundState::IsPlaying(GetWorld()) && IsReadyForCall(Now) && CallOnServer())
	{
		MulticastPlaySound(DeliverySound);
		UE_LOG(LogDimhallow, Log, TEXT("[Start][Server] Start lift goes down on its own for %d delivered item(s)"), PendingDeliveries.Num());
	}
}

bool AStartLiftActor::RequestDelivery(TSubclassOf<AItemBase> Class, int32 Count)
{
	if (!HasAuthority() || !LiftActor || !Class || Count <= 0) return false;
	for (int32 I = 0; I < Count; ++I) PendingDeliveries.Add(Class);
	// 리프트가 비어 있으면 다음 틱에 출발하고, 오가는 중이면 내려가는 길이면 바닥에서, 올라오는 길이면 다 올라와서 다시 갑니다
	SetActorTickEnabled(true);
	UE_LOG(LogDimhallow, Log, TEXT("[Start][Server] %d %s requested from the start lift (call open %d)"), Count, *Class->GetName(), bCallOpen);
	return true;
}

void AStartLiftActor::CarryRiders(float DeltaHeight)
{
	for (int32 Index = Riders.Num() - 1; Index >= 0; --Index)
	{
		AItemBase* Item = Riders[Index];
		// 가는 사이에 누가 집어 갔으면 더 건드리지 않습니다.
		if (!IsValid(Item) || Item->GetHolder())
		{
			Riders.RemoveAt(Index);
			continue;
		}
		if (!FMath::IsNearlyZero(DeltaHeight)) Item->AddActorWorldOffset(FVector(0.0f, 0.0f, DeltaHeight));
	}
	for (int32 Index = CartRiders.Num() - 1; Index >= 0; --Index)
	{
		AShoppingCartActor* Cart = CartRiders[Index];
		if (!IsValid(Cart))
		{
			CartRiders.RemoveAt(Index);
			continue;
		}
		if (!FMath::IsNearlyZero(DeltaHeight)) Cart->AddActorWorldOffset(FVector(0.0f, 0.0f, DeltaHeight));
	}
}

void AStartLiftActor::GatherNewRiders()
{
	TArray<AItemBase*> Items;
	FindItemsOnDeck(Items);
	for (AItemBase* Item : Items)
	{
		if (Riders.Contains(Item)) continue;
		Item->SetFloorPhysicsFrozen(true);
		Riders.Add(Item);
		UE_LOG(LogDimhallow, Log, TEXT("[Start][Server] Lift picked up %s on the way"), *GetNameSafe(Item));
	}
	GatherCarts();
}

void AStartLiftActor::GatherCarts()
{
	TArray<AShoppingCartActor*> Carts;
	FindCartsOnDeck(Carts);
	for (AShoppingCartActor* Cart : Carts)
	{
		if (CartRiders.Contains(Cart)) continue;
		// 미는 사람은 손을 놓습니다. 카트는 리프트가 직접 옮기고, 안의 물건은 발판 위 물건과 같이 팔립니다
		Cart->SetPhysicsFrozen(true);
		CartRiders.Add(Cart);
		UE_LOG(LogDimhallow, Log, TEXT("[Start][Server] Lift carries %s"), *GetNameSafe(Cart));
	}
}

void AStartLiftActor::FindCartsOnDeck(TArray<AShoppingCartActor*>& OutCarts) const
{
	const UWorld* World = GetWorld();
	if (!World || !LiftActor) return;
	const FTransform Lift = LiftActor->GetActorTransform();
	const FVector Centre = Lift.TransformPosition(FVector(0.0f, 0.0f, DeckTop + DeckBoxHeight * 0.5f));
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(StartLiftCarts), false, this);
	World->OverlapMultiByChannel(Overlaps, Centre, Lift.GetRotation(), ECC_Visibility,
		FCollisionShape::MakeBox(FVector(DeckHalf, DeckHalf, DeckBoxHeight * 0.5f)), Params);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AShoppingCartActor* Cart = Cast<AShoppingCartActor>(Overlap.GetActor());
		if (!Cart) continue;
		// 반 넘게 발판 밖으로 나간 카트는 싣지 않습니다(갱도 벽을 뚫고 내려가지 않게)
		const FVector Local = Lift.InverseTransformPosition(Cart->GetActorLocation());
		if (FMath::Abs(Local.X) <= DeckHalf && FMath::Abs(Local.Y) <= DeckHalf) OutCarts.AddUnique(Cart);
	}
}

void AStartLiftActor::SettleBottom()
{
	bSettled = true;
	UWorld* World = GetWorld();
	if (!World || !LiftActor) return;

	// 같이 내려온 물건을 팝니다. 팔지 않는 것은 발판에 그대로 두고 같이 올려 보냅니다. 탄 사람은 그대로 같이 올라갑니다.
	TArray<AItemBase*> Items;
	FindItemsOnDeck(Items);
	for (AItemBase* Rider : Riders)
		if (IsValid(Rider) && !Rider->GetHolder()) Items.AddUnique(Rider);
	Riders.Reset();
	bool bKept = false;
	for (AItemBase* Item : Items)
	{
		if (Sell(Item)) continue;
		Item->SetFloorPhysicsFrozen(true);
		Riders.Add(Item);
		bKept = true;
	}
	if (bKept) MulticastPlaySound(RejectSound);

	// 주문받은 물건(발전기 의뢰의 배터리 등)을 바닥에서 실어 올려 보냅니다
	for (const TSubclassOf<AItemBase>& Class : PendingDeliveries)
	{
		const FRotator Rotation(0.0f, LiftActor->GetActorRotation().Yaw + 180.0f, 0.0f);
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AItemBase* Item = Class ? World->SpawnActor<AItemBase>(Class, LiftActor->GetActorLocation(), Rotation, Spawn) : nullptr;
		if (!Item) continue;
		const UStaticMeshComponent* Mesh = Item->GetItemMesh();
		const FBoxSphereBounds Bounds = Mesh && Mesh->GetStaticMesh() ? Mesh->GetStaticMesh()->GetBounds() : FBoxSphereBounds(FVector::ZeroVector, FVector(10.0f), 10.0f);
		FVector Centre;
		if (!FindFreeSpot(Item, Bounds.BoxExtent, Rotation, Centre))
			Centre = LiftActor->GetActorTransform().TransformPosition(FVector(0.0f, 0.0f, DeckTop + Bounds.BoxExtent.Z + 0.5f));
		Item->OnDropped(Centre - Rotation.RotateVector(Bounds.Origin), Rotation);
		Item->SetFloorPhysicsFrozen(true);
		Riders.Add(Item);
		UE_LOG(LogDimhallow, Log, TEXT("[Start][Server] %s rides the start lift up"), *Item->GetName());
	}
	PendingDeliveries.Reset();
	UE_LOG(LogDimhallow, Log, TEXT("[Start][Server] Lift settled up at the bottom: %d item(s) come back up"), Riders.Num());
}

bool AStartLiftActor::Sell(AItemBase* Item)
{
	if (!CanSell(Item)) return false;

	ARoundState* Round = ARoundState::Find(GetWorld());
	// 내려가는 사이에 판이 끝났으면 팔지 않고 도로 올려 보냅니다.
	if (!Round || Round->Outcome != ERoundOutcome::Playing) return false;

	// 값은 판매 가격표에서 정합니다(Project Settings > Game > Shop > Selling)
	const int32 Price = FShopRules::GetSellPrice(Item);
	const FString ItemName = GetNameSafe(Item->GetClass());
	if (Item->IsA<APhonographItem>()) USubMission::Notify(this, SubMissionEvents::PhonographSent, Item);
	Item->Destroy();
	// 판 값은 전부 바로 방 돈에 들어가고, 이번 판 할당량에도 같이 쌓입니다. 판 기록에도 남겨 결산 화면에 보여 줍니다.
	ARoomBank* Bank = ARoomBank::Get(this);
	Round->AddSoldValue(Price);
	Round->AddQuotaProgress(Price);
	USubMission::Notify(this, SubMissionEvents::ItemSold, this);
	MulticastPlaySound(SellSound);
	UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Sold at the bottom of the start lift: %s / Price: %d / Round takings: %d / Room money: %d"),
		*ItemName, Price, Round->SoldValue, Bank ? Bank->GetMoney() : 0);
	return true;
}

bool AStartLiftActor::CanSell(const AItemBase* Item) const
{
	if (!IsValid(Item) || Item->GetHolder()) return false;
	// 중요 아이템으로 지정해 둔 것은 값이 매겨져 있어도 팔지 않습니다.
	for (const TSubclassOf<AItemBase>& Important : ImportantItemClasses)
		if (*Important && Item->IsA(*Important)) return false;
	// 판매품이 아니어도 가격표에 값이 있으면 팝니다. 값이 0인 것은 팔지 않습니다
	return FShopRules::GetSellPrice(Item) > 0;
}

FText AStartLiftActor::GetInteractionText_Implementation() const
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	bool bActionable = false;
	return GetPromptFor(PC ? Cast<ADimhallowCharacter>(PC->GetPawn()) : nullptr, bActionable);
}

FText AStartLiftActor::GetPromptFor(const ADimhallowCharacter* Player, bool& bActionable) const
{
	bActionable = false;
	FHitResult Hit;
	if (!TraceAimedPart(Player, Hit)) return FText::GetEmpty();
	const double Now = ServerNow();
	const bool bReady = IsReadyForCall(Now);
	const bool bMoving = CallStartTime >= 0.0 && Now >= CallStartTime && Now < CallStartTime + GetCallTime();

	// 발판: 손에 든 것이 있을 때만 안내합니다. 시작할 때 리프트 위에서 바닥을 봐도 아무것도 뜨지 않습니다
	if (Hit.GetComponent() != ButtonHit)
	{
		const AItemBase* Item = GetPlaceableItem(Player);
		if (!Item) return FText::GetEmpty();
		if (!bReady) return bMoving ? NSLOCTEXT("Shop", "StartLiftMoving", "리프트가 움직이는 중입니다") : FText::GetEmpty();
		bActionable = true;
		return FText::Format(NSLOCTEXT("Shop", "StartLiftPlace", "{0} 리프트에 올려놓기"), Item->GetDisplayName());
	}

	// 버튼
	if (bMoving) return NSLOCTEXT("Shop", "StartLiftMoving", "리프트가 움직이는 중입니다");
	if (!bReady) return NSLOCTEXT("Shop", "StartLiftNotReady", "리프트가 아직 준비되지 않았습니다");
	const ARoundState* PlayingRound = ARoundState::Find(GetWorld());
	if (!PlayingRound || PlayingRound->Outcome != ERoundOutcome::Playing) return NSLOCTEXT("Shop", "StartLiftNoRound", "판이 진행 중일 때만 움직입니다");
	TArray<AItemBase*> Items;
	FindItemsOnDeck(Items);
	if (Items.Num() == 0) return NSLOCTEXT("Shop", "StartLiftEmpty", "팔 물건을 리프트에 올려놓으세요");
	int32 Value = 0;
	int32 Selling = 0;
	for (const AItemBase* Item : Items)
	{
		if (!CanSell(Item)) continue;
		Value += FShopRules::GetSellPrice(Item);
		++Selling;
	}
	if (Selling == 0) return NSLOCTEXT("Shop", "StartLiftNothingToSell", "리프트 위에 팔 수 있는 물건이 없습니다");
	bActionable = true;
	// 판 값은 전부 바로 방 돈에 들어가고, 할당량에도 같이 쌓입니다
	return FText::Format(NSLOCTEXT("Shop", "StartLiftSell", "리프트를 내려 {0}개 판매\n방 돈 +${1}"),
		FText::AsNumber(Selling), FText::AsNumber(Value));
}

bool AStartLiftActor::HandleInteractionRequest(ADimhallowCharacter* Player)
{
	if (!HasAuthority() || !IsValid(Player)) return false;
	// 발판 위에 물건이 놓이면 액터 중심까지 가는 선이 막히므로, 보는 방향으로 직접 검사해서 어느 부위를 겨누는지까지 같이 알아냅니다.
	FHitResult Hit;
	if (!TraceAimedPart(Player, Hit))
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Shop][Server] Start lift rejected: not reachable / Player: %s"), *GetNameSafe(Player));
		return false;
	}
	return Hit.GetComponent() == ButtonHit ? TryPressButton(Player) : TryPlace(Player);
}

bool AStartLiftActor::TryPlace(ADimhallowCharacter* Player)
{
	if (!HasAuthority() || !IsValid(Player) || !LiftActor) return false;
	if (!IsReadyForCall(ServerNow()))
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Place rejected: the lift is moving / Player: %s"), *GetNameSafe(Player));
		return false;
	}

	AItemBase* Item = GetPlaceableItem(Player);
	UInventoryComponent* Inventory = Player->GetInventory();
	const UStaticMeshComponent* Mesh = Item ? Item->GetItemMesh() : nullptr;
	if (!Item || !Inventory || !Mesh || !Mesh->GetStaticMesh())
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Place rejected: nothing in hand / Player: %s"), *GetNameSafe(Player));
		return false;
	}

	const FBoxSphereBounds Bounds = Mesh->GetStaticMesh()->GetBounds().TransformBy(
		FTransform(FQuat::Identity, FVector::ZeroVector, Mesh->GetRelativeScale3D()));
	const FVector Extent = Bounds.BoxExtent.ComponentMax(FVector(1.0f));
	// 버릴 때와 같이 바라보는 방향(수평 회전)대로 돌려 놓습니다.
	const FRotator PlaceRotation(0.0f, Player->GetViewRotation().Yaw, 0.0f);
	FVector Centre;
	if (!FindFreeSpot(Item, Extent, PlaceRotation, Centre))
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Place rejected: no room left on the lift"));
		return false;
	}
	if (!Inventory->RemoveItem(Item)) return false;

	Item->OnDropped(Centre - PlaceRotation.RotateVector(Bounds.Origin), PlaceRotation);
	MulticastPlaySound(PlaceSound);
	UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Laid on the start lift: %s / Player: %s"), *GetNameSafe(Item->GetClass()), *GetNameSafe(Player));
	return true;
}

bool AStartLiftActor::TryPressButton(ADimhallowCharacter* Player)
{
	if (!HasAuthority() || !IsValid(Player)) return false;
	// 판 값은 이번 판 정산에 들어가므로 판이 진행 중일 때만 움직입니다. 라운드가 없는 맵에서도 움직이지 않습니다.
	const ARoundState* Round = ARoundState::Find(GetWorld());
	if (!Round || Round->Outcome != ERoundOutcome::Playing)
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Button rejected: no round in play / Player: %s"), *GetNameSafe(Player));
		return false;
	}
	TArray<AItemBase*> Items;
	FindItemsOnDeck(Items);
	if (Items.Num() == 0)
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Button rejected: nothing on the lift / Player: %s"), *GetNameSafe(Player));
		return false;
	}
	if (!CallOnServer())
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Button rejected: the lift is busy / Player: %s"), *GetNameSafe(Player));
		return false;
	}
	UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Start lift sent down to sell by: %s"), *GetNameSafe(Player));
	return true;
}

bool AStartLiftActor::TraceAimedPart(const ADimhallowCharacter* Player, FHitResult& Hit) const
{
	const UWorld* World = GetWorld();
	if (!World || !IsValid(Player) || !LiftActor) return false;
	const FVector Start = Player->GetPawnViewLocation();
	const FVector End = Start + Player->GetViewRotation().Vector() * Player->GetInteractionDistance();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(StartLiftAim), false, Player);
	return World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) && Hit.GetActor() == this;
}

void AStartLiftActor::FindItemsOnDeck(TArray<AItemBase*>& OutItems) const
{
	const UWorld* World = GetWorld();
	if (!World || !LiftActor) return;
	const FTransform Lift = LiftActor->GetActorTransform();
	const FVector Centre = Lift.TransformPosition(FVector(0.0f, 0.0f, DeckTop + DeckBoxHeight * 0.5f));
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(StartLiftDeck), false, this);
	World->OverlapMultiByChannel(Overlaps, Centre, Lift.GetRotation(), ECC_Visibility,
		FCollisionShape::MakeBox(FVector(DeckHalf, DeckHalf, DeckBoxHeight * 0.5f)), Params);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AItemBase* Item = Cast<AItemBase>(Overlap.GetActor());
		if (Item && !Item->GetHolder()) OutItems.AddUnique(Item);
	}
}

bool AStartLiftActor::FindFreeSpot(const AItemBase* Item, const FVector& Extent, const FRotator& Rotation, FVector& OutCentre) const
{
	UWorld* World = GetWorld();
	if (!World || !LiftActor) return false;

	// 발판 가운데부터 바깥으로 채웁니다. 버튼 기둥이 선 -X 쪽 난간 앞은 비워 둡니다.
	static TArray<FVector2D> Spots;
	if (Spots.Num() == 0)
	{
		for (int32 X = -3; X <= 3; ++X)
			for (int32 Y = -3; Y <= 3; ++Y) Spots.Add(FVector2D(X * 45.0f, Y * 45.0f));
		Spots.Sort([](const FVector2D& A, const FVector2D& B) { return A.SizeSquared() < B.SizeSquared(); });
	}
	const FTransform Lift = LiftActor->GetActorTransform();
	const FQuat Quat = Rotation.Quaternion();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(StartLiftSpot), false, this);
	Params.AddIgnoredActor(Item);

	for (const FVector2D& Spot : Spots)
	{
		const FVector Centre = Lift.TransformPosition(FVector(Spot.X, Spot.Y, DeckTop + Extent.Z + 0.5f));
		if (World->OverlapBlockingTestByChannel(Centre, Quat, ECC_Visibility, FCollisionShape::MakeBox(Extent), Params)) continue;
		OutCentre = Centre;
		return true;
	}
	return false;
}

void AStartLiftActor::MulticastPlaySound_Implementation(USoundBase* Sound)
{
	if (!Sound || !LiftActor || GetNetMode() == NM_DedicatedServer) return;
	// 거리를 정하지 않으면 맵 어디서나 똑같이 크게 들립니다
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(LiftSoundRadius);
	UGameplayStatics::PlaySoundAtLocation(this, Sound, LiftActor->GetActorLocation() + FVector(0.0f, 0.0f, 50.0f), 1.0f, 1.0f, 0.0f, Attenuation);
}

AItemBase* AStartLiftActor::GetPlaceableItem(const ADimhallowCharacter* Character)
{
	const UInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;
	return Inventory ? Inventory->GetEquippedItem() : nullptr;
}

void AStartLiftActor::UpdateFade()
{
	if (bFadedIn || GetNetMode() == NM_DedicatedServer) return;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->IsLocalController() || !PC->PlayerCameraManager) return;
	const ULoadingScreenSubsystem* Loading = GetGameInstance() ? GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>() : nullptr;
	if (Loading && Loading->IsShowing())
	{
		// 로딩 화면 뒤에서는 화면을 까맣게 잡아 두어, 로딩이 걷히는 순간 검은 화면에서 시작하게 합니다.
		PC->PlayerCameraManager->SetManualCameraFade(1.0f, FLinearColor::Black, false);
		return;
	}
	PC->PlayerCameraManager->StartCameraFade(1.0f, 0.0f, FadeInTime, FLinearColor::Black, false, false);
	bFadedIn = true;
	// 화면이 밝아지는 순간 리프트 출구(리프트의 열린 쪽, +X)를 보게 합니다. 늦게 들어온 클라이언트는 서버가 보낸 시작 방향이
	// 폰을 받기 전에 도착해 덮어써지기도 해서, 각 컴퓨터가 직접 맞춥니다. 리프트 위에 있을 때만 돌립니다.
	const APawn* Pawn = PC->GetPawn();
	if (LiftActor && Pawn && FVector::Dist2D(Pawn->GetActorLocation(), LiftActor->GetActorLocation()) < 300.0f)
	{
		PC->SetControlRotation(FRotator(0.0f, LiftActor->GetActorRotation().Yaw, 0.0f));
	}
}

void AStartLiftActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AStartLiftActor, RiseStartTime);
	DOREPLIFETIME(AStartLiftActor, CallStartTime);
}
