#include "Interaction/SellMachineActor.h"
#include "Match/SubMission.h"
#include "Inventory/InventoryComponent.h"
#include "Items/ValuableItem.h"
#include "Items/KeycardItem.h"
#include "Interaction/QuotaMonitor.h"
#include "DimhallowCharacter.h"
#include "Match/RoundState.h"
#include "Shop/RoomBank.h"
#include "Dimhallow.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "TimerManager.h"
#include "MapGen/GroundCutSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	/** Half of the square opening in the floor, inside the kerb. Taken from the lift mesh */
	constexpr float OpeningHalf = 70.0f;

	/** Top face of the plate when it is up, which is what items laid on it stand on */
	constexpr float PlateTop = 5.5f;

	/** Half the plate's thickness. Its mesh origin is in the middle of it */
	constexpr float PlateHalf = 2.5f;

	/** Anything the player aims at above this is the control post with the button, not the plate */
	constexpr float ButtonMinHeight = 60.0f;

	/** How tall the box is that collects whatever stands on the plate */
	constexpr float PlateBoxHeight = 80.0f;

	/** How far the shaft goes past the plate's lowest point, so the kill box reaches its floor */
	constexpr float ShaftSpare = 60.0f;

	/** Width of the kerb round the opening (168 cm frame = 140 opening + 14 either side). Taken from the lift mesh */
	constexpr float FrameWidth = 14.0f;
}

ASellMachineActor::ASellMachineActor()
{
	// 승강판이 움직이는 동안에만 틱을 돌립니다. 평소에는 꺼 둡니다.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	// 승강판 상태를 모든 컴퓨터에 알리고, 클라이언트가 상호작용 RPC에 이 액터를 넘길 수 있도록 복제합니다.
	bReplicates = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultPlace(TEXT("/Game/Audio/Interaction/Item_Pickup.Item_Pickup"));
	if (DefaultPlace.Succeeded()) PlaceSound = DefaultPlace.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultLift(TEXT("/Game/Audio/Interaction/Door_Open.Door_Open"));
	if (DefaultLift.Succeeded()) LiftSound = DefaultLift.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultSell(TEXT("/Game/Audio/Interaction/Shop_Sell.Shop_Sell"));
	if (DefaultSell.Succeeded()) SellSound = DefaultSell.Object;
	// 짧고 메마른 소리여야 합니다. 탈출 해치 소리(Exit_HatchPress)는 10.8초짜리라 안 팔리는 물건이
	// 올라올 때마다 11초 가까이 울렸습니다.
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultReject(TEXT("/Game/Audio/Weapon/DryFire.DryFire"));
	if (DefaultReject.Succeeded()) RejectSound = DefaultReject.Object;
	// 할당량을 채워 판이 혼자 출발할 때 나는 짧은 신호음
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultKeycard(TEXT("/Game/Audio/Interaction/Generator_CheckSuccess.Generator_CheckSuccess"));
	if (DefaultKeycard.Succeeded()) KeycardSound = DefaultKeycard.Object;
	QuotaMonitorClass = AQuotaMonitor::StaticClass();

	// 바닥에 박히는 틀과 그 아래 통로, 네 귀퉁이의 가이드 레일, 옆에 선 조작대입니다. 앞면이 이미 +X라 돌리지 않습니다.
	Frame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Frame"));
	Frame->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FrameMesh(TEXT("/Game/MapGen/Props/Meshes/SM_Prop_SellLift.SM_Prop_SellLift"));
	if (FrameMesh.Succeeded()) Frame->SetStaticMesh(FrameMesh.Object);
	Frame->SetCollisionProfileName(TEXT("BlockAll"));

	// 승강판. 메시의 원점이 판 두께의 한가운데라, 위아래로만 움직이면 됩니다.
	Plate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plate"));
	Plate->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlateMesh(TEXT("/Game/MapGen/Props/Meshes/SM_Prop_SellLiftPlate.SM_Prop_SellLiftPlate"));
	if (PlateMesh.Succeeded()) Plate->SetStaticMesh(PlateMesh.Object);
	Plate->SetRelativeLocation(FVector(0.0f, 0.0f, PlateTop - PlateHalf));
	Plate->SetMobility(EComponentMobility::Movable);
	Plate->SetCollisionProfileName(TEXT("BlockAll"));
}

void ASellMachineActor::BeginPlay()
{
	Super::BeginPlay();

	// 맵 지형이 바닥과 같은 높이로 지나가서 12m 통로를 막고 있습니다. 틀 둘레만큼 지형을 파낸 것처럼 그리지 않게 하고(UGroundCutSubsystem),
	// 구멍 위에 들어온 사람은 지형 충돌을 무시하게 해서 판과 함께 내려가다 깊은 곳에서 죽는 기믹이 그대로 동작하게 합니다.
	if (UGroundCutSubsystem* Ground = UGroundCutSubsystem::Get(this))
	{
		Ground->AddCut(this, GetActorTransform(), FVector2D(OpeningHalf + FrameWidth));
		// 지형 밑 바닥 평면에도 충돌이 있어서 지형만 무시하면 10cm 아래에 서 버립니다. 땅 전부를 무시합니다.
		for (AActor* Actor : Ground->GetGroundActors()) Terrain.Add(Actor);
	}
	// 캐릭터 움직임은 서버와 그 캐릭터를 조종하는 컴퓨터가 같이 계산하므로 양쪽에서 똑같이 검사합니다.
	if (Terrain.Num() > 0)
		GetWorldTimerManager().SetTimer(ShaftTimer, this, &ASellMachineActor::UpdateShaftRiders, ShaftCheckInterval, true);

	// 할당량 모니터는 화면에만 보이는 것이라 컴퓨터마다 따로 세웁니다. 판이 진행되는 맵(라운드 상태가 있는 곳)에서만 둡니다
	if (GetNetMode() != NM_DedicatedServer && QuotaMonitorClass && ARoundState::Find(GetWorld()))
	{
		FActorSpawnParameters Spawn;
		Spawn.Owner = this;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FTransform Where(FRotator(0.0f, QuotaMonitorYaw, 0.0f), QuotaMonitorOffset);
		QuotaMonitor = GetWorld()->SpawnActor<AQuotaMonitor>(QuotaMonitorClass, Where * GetActorTransform(), Spawn);
	}
}

void ASellMachineActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGroundCutSubsystem* Ground = UGroundCutSubsystem::Get(this)) Ground->RemoveCuts(this);
	if (QuotaMonitor) QuotaMonitor->Destroy();
	GetWorldTimerManager().ClearTimer(ShaftTimer);
	for (const TWeakObjectPtr<UPrimitiveComponent>& Body : ShaftRiders) SetIgnoreTerrain(Body.Get(), false);
	ShaftRiders.Reset();
	Super::EndPlay(EndPlayReason);
}

void ASellMachineActor::UpdateShaftRiders()
{
	// 구멍 위 2m부터 통로 바닥까지의 기둥에 몸이 걸친 캐릭터는 땅을 통과하고, 빠져나가면 다시 땅을 밟습니다.
	const float Bottom = -(LiftDepth + ShaftSpare);
	const float Top = 200.0f;
	const FVector Centre = GetActorTransform().TransformPosition(FVector(0.0f, 0.0f, (Top + Bottom) * 0.5f));
	const FCollisionShape Column = FCollisionShape::MakeBox(FVector(OpeningHalf, OpeningHalf, (Top - Bottom) * 0.5f));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SellLiftShaft), false, this);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Centre, GetActorQuat(), FCollisionObjectQueryParams(ECC_Pawn), Column, Params);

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

void ASellMachineActor::SetIgnoreTerrain(UPrimitiveComponent* Body, bool bIgnore) const
{
	// 캐릭터는 캡슐로 움직이므로 캡슐에만 겁니다. 판과 틀은 그대로 밟히고, 지형만 없는 것처럼 지나갑니다.
	if (!Body || Body != (Body->GetOwner() ? Body->GetOwner()->GetRootComponent() : nullptr) || !Cast<APawn>(Body->GetOwner())) return;
	for (const TWeakObjectPtr<AActor>& Ground : Terrain)
		if (Ground.IsValid()) Body->IgnoreActorWhenMoving(Ground.Get(), bIgnore);
}

void ASellMachineActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ASellMachineActor, bDown);
}

void ASellMachineActor::OnRep_Down()
{
	// 승강판을 움직여야 하므로 이 컴퓨터에서도 틱을 켭니다. 다 움직이면 틱에서 스스로 꺼집니다.
	SetActorTickEnabled(true);
}

void ASellMachineActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Moved = MovePlate(DeltaSeconds);

	if (!HasAuthority())
	{
		if (!bDown && PlateDrop <= 0.0f) SetActorTickEnabled(false);
		return;
	}
	// 키카드를 기다리는 동안은 틱을 켜 둡니다. 판이 다 올라오면 혼자 다시 내려갑니다(아래)

	// 올려놓은 물건은 승강판과 같이 움직입니다. 살아 있는 사람은 자기 발로 판 위에 실려 갑니다.
	// 가는 도중 판 위에 떨어진 것(통로에서 죽은 사람의 아이템 등)도 그때부터 같이 실어 갑니다.
	if (PlateDrop > 0.0f) GatherNewRiders();
	CarryRiders(Moved);

	// 통로는 위쪽 SafeDepth까지만 타고 내려갔다 돌아올 수 있습니다. 그 아래로 간 사람은 탔든 빠졌든 죽습니다.
	KillDeepInShaft();

	if (bDown)
	{
		if (PlateDrop < LiftDepth) return;
		if (!bSettled)
		{
			SettleBottom();
			return;
		}
		HoldTime += DeltaSeconds;
		if (HoldTime >= BottomHoldTime)
		{
			bDown = false;
			MulticastPlaySound(LiftSound);
			ForceNetUpdate();
		}
		return;
	}

	if (PlateDrop <= 0.0f)
	{
		Riders.Reset();
		// 키카드가 다 올라왔습니다. 이제 누구든 집어 갈 수 있습니다
		if (IsValid(KeycardRider))
		{
			KeycardRider = nullptr;
			if (ARoundState* Round = ARoundState::Find(GetWorld())) Round->SetKeycardState(EKeycardState::Delivered);
		}
		// 할당량이 찼는데 판이 아직 키카드를 가지러 가지 않았으면 바로 다시 내려갑니다
		if (bKeycardPending && ARoundState::IsPlaying(GetWorld()))
		{
			MulticastPlaySound(KeycardSound ? KeycardSound.Get() : LiftSound.Get());
			StartRun();
			UE_LOG(LogDimhallow, Log, TEXT("[Quota][Server] Sell lift goes down on its own for the keycard"));
			return;
		}
		SetActorTickEnabled(false);
	}
}

void ASellMachineActor::RequestKeycard()
{
	if (!HasAuthority()) return;
	bKeycardPending = true;
	// 판이 위에 있으면 지금 출발하고, 오가는 중이면 Tick이 이어서 처리합니다(내려가는 중이면 바닥에서, 올라오는 중이면 다 올라와서 다시)
	SetActorTickEnabled(true);
	UE_LOG(LogDimhallow, Log, TEXT("[Quota][Server] Keycard requested from the sell lift (running %d)"), IsRunning());
}

float ASellMachineActor::MovePlate(float DeltaSeconds)
{
	const float Target = bDown ? LiftDepth : 0.0f;
	const float Speed = bDown ? LowerSpeed : RaiseSpeed;
	const float Before = PlateDrop;
	PlateDrop = FMath::FInterpConstantTo(PlateDrop, Target, DeltaSeconds, Speed);
	Plate->SetRelativeLocation(FVector(0.0f, 0.0f, PlateTop - PlateHalf - PlateDrop));
	return PlateDrop - Before;
}

FText ASellMachineActor::GetInteractionText_Implementation() const
{
	// 안내 문구는 화면을 보는 로컬 플레이어가 어디를 겨누는지로 정합니다.
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const ADimhallowCharacter* Player = PC ? Cast<ADimhallowCharacter>(PC->GetPawn()) : nullptr;

	FHitResult Hit;
	const bool bAtButton = TraceAimedPart(Player, Hit) &&
		GetActorTransform().InverseTransformPosition(Hit.ImpactPoint).Z > ButtonMinHeight;

	if (bAtButton)
	{
		if (IsRunning()) return NSLOCTEXT("Shop", "SellLiftBusy", "승강판이 내려가 있습니다");
		TArray<AItemBase*> Items;
		FindItemsOnPlate(Items);
		if (Items.Num() == 0) return NSLOCTEXT("Shop", "SellLiftEmpty", "승강판에 올려놓은 물건이 없습니다");
		int32 Value = 0;
		for (const AItemBase* Item : Items)
		{
			const AValuableItem* Valuable = Cast<AValuableItem>(Item);
			if (Valuable && CanBuy(Item)) Value += Valuable->GetPrice();
		}
		// 판 값은 할당량을 먼저 채우고 넘친 만큼만 방 돈이 됩니다
		const ARoundState* Round = ARoundState::Find(GetWorld());
		const int32 ToQuota = Round ? FMath::Clamp(Round->Quota - Round->QuotaProgress, 0, Value) : 0;
		if (ToQuota <= 0)
			return FText::Format(NSLOCTEXT("Shop", "SellButtonPrompt", "빨간 버튼을 눌러 {0}개 판매\n방 돈 +${1}"),
				FText::AsNumber(Items.Num()), FText::AsNumber(Value));
		if (ToQuota >= Value)
			return FText::Format(NSLOCTEXT("Shop", "SellButtonQuotaPrompt", "빨간 버튼을 눌러 {0}개 판매\n할당량 +${1}"),
				FText::AsNumber(Items.Num()), FText::AsNumber(Value));
		return FText::Format(NSLOCTEXT("Shop", "SellButtonSplitPrompt", "빨간 버튼을 눌러 {0}개 판매\n할당량 +${1}, 방 돈 +${2}"),
			FText::AsNumber(Items.Num()), FText::AsNumber(ToQuota), FText::AsNumber(Value - ToQuota));
	}

	if (IsRunning()) return NSLOCTEXT("Shop", "SellLiftWait", "승강판이 올라오기를 기다리세요");
	const AItemBase* Item = GetPlaceableItem(Player);
	if (!Item) return NSLOCTEXT("Shop", "NothingToSell", "판매할 상품(동전·토템)을 손에 드세요");
	return FText::Format(NSLOCTEXT("Shop", "SellPlacePrompt", "{0} 승강판에 올려놓기"), Item->GetDisplayName());
}

bool ASellMachineActor::HandleInteractionRequest(ADimhallowCharacter* Player)
{
	if (!HasAuthority() || !IsValid(Player)) return false;

	// 승강판 위에 물건이 놓이면 액터 중심까지 가는 선이 막히므로, 보는 방향으로 직접 검사해서
	// 어느 부위를 겨누는지까지 같이 알아냅니다.
	FHitResult Hit;
	if (!TraceAimedPart(Player, Hit))
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Shop][Server] Sell lift rejected: not reachable / Player: %s"), *GetNameSafe(Player));
		return false;
	}
	const FVector Local = GetActorTransform().InverseTransformPosition(Hit.ImpactPoint);
	return Local.Z > ButtonMinHeight ? TryPressButton(Player) : TryPlace(Player);
}

bool ASellMachineActor::TryPlace(ADimhallowCharacter* Player)
{
	if (!HasAuthority() || !IsValid(Player)) return false;
	if (IsRunning())
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Place rejected: the plate is away / Player: %s"), *GetNameSafe(Player));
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
	if (Extent.X > OpeningHalf || Extent.Y > OpeningHalf)
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Place rejected: too big for the plate / Item: %s"), *GetNameSafe(Item->GetClass()));
		return false;
	}

	// 버릴 때와 같이 바라보는 방향(수평 회전)대로 돌려 놓습니다.
	const FRotator PlaceRotation(0.0f, Player->GetViewRotation().Yaw, 0.0f);
	FVector Centre;
	if (!FindFreeSpot(Item, Extent, PlaceRotation, Centre))
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Place rejected: no room left on the plate"));
		return false;
	}
	if (!Inventory->RemoveItem(Item)) return false;

	Item->OnDropped(Centre - PlaceRotation.RotateVector(Bounds.Origin), PlaceRotation);
	MulticastPlaySound(PlaceSound);
	UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Laid on the sell lift: %s / Player: %s"),
		*GetNameSafe(Item->GetClass()), *GetNameSafe(Player));
	return true;
}

bool ASellMachineActor::TryPressButton(ADimhallowCharacter* Player)
{
	if (!HasAuthority() || !IsValid(Player)) return false;
	if (IsRunning())
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Button rejected: the plate is already away"));
		return false;
	}
	// 판매 리프트는 판이 진행 중일 때만 움직입니다.
	ARoundState* Round = ARoundState::Find(GetWorld());
	if (!Round || Round->Outcome != ERoundOutcome::Playing)
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Button rejected: no round in play / Player: %s"), *GetNameSafe(Player));
		return false;
	}

	StartRun();
	MulticastPlaySound(LiftSound);
	UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Sell lift button pressed by: %s"), *GetNameSafe(Player));
	return true;
}

void ASellMachineActor::StartRun()
{
	bDown = true;
	bSettled = false;
	HoldTime = 0.0f;
	TakeRiders();
	SetActorTickEnabled(true);
	ForceNetUpdate();
}

void ASellMachineActor::TakeRiders()
{
	TArray<AItemBase*> Items;
	FindItemsOnPlate(Items);

	Riders.Reset();
	for (AItemBase* Item : Items) Riders.Add(Item);
	UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Sell lift took %d item(s) down"), Riders.Num());
}

void ASellMachineActor::CarryRiders(float DeltaDrop)
{
	const FVector Offset = GetActorUpVector() * -DeltaDrop;
	for (int32 Index = Riders.Num() - 1; Index >= 0; --Index)
	{
		AItemBase* Item = Riders[Index];
		// 내려가는 사이에 누가 집어 갔으면 더 건드리지 않습니다.
		if (!IsValid(Item) || Item->GetHolder())
		{
			Riders.RemoveAt(Index);
			continue;
		}
		if (FMath::IsNearlyZero(DeltaDrop)) continue;
		Item->AddActorWorldOffset(Offset);
	}
}

void ASellMachineActor::GatherNewRiders()
{
	TArray<AItemBase*> Items;
	FindItemsOnPlate(Items);
	for (AItemBase* Item : Items)
	{
		if (Riders.Contains(Item)) continue;
		Riders.Add(Item);
		UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Sell lift picked up %s on the way"), *GetNameSafe(Item));
	}
}

void ASellMachineActor::SettleBottom()
{
	bSettled = true;
	HoldTime = 0.0f;

	UWorld* World = GetWorld();
	if (!World) return;

	// 판 위에 1m 남짓 되는 상자를 씌워 바닥까지 같이 내려온 것을 모읍니다.
	const FVector Centre = GetActorTransform().TransformPosition(
		FVector(0.0f, 0.0f, PlateTop - PlateDrop + PlateBoxHeight * 0.5f));
	const FCollisionShape Box = FCollisionShape::MakeBox(FVector(OpeningHalf, OpeningHalf, PlateBoxHeight * 0.5f));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SellMachineBottom), false, this);

	// 여기까지 내려온 사람은 SafeDepth를 지나며 이미 죽었습니다. 혹시 살아 있으면 여기서 죽이고,
	// 떨어뜨린 것은 아래에서 같이 쓸어 담습니다.
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByChannel(Overlaps, Centre, GetActorQuat(), ECC_Pawn, Box, Params);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		ADimhallowCharacter* Rider = Cast<ADimhallowCharacter>(Overlap.GetActor());
		if (!Rider || !Rider->KillPlayer()) continue;
		UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Sell lift took a player down with it: %s"), *GetNameSafe(Rider));
	}

	// 같이 내려온 물건과, 방금 죽은 사람이 떨어뜨린 것까지 한 번에 봅니다.
	TArray<AItemBase*> Items;
	FindItemsOnPlate(Items);
	for (AItemBase* Rider : Riders)
		if (IsValid(Rider) && !Rider->GetHolder()) Items.AddUnique(Rider);

	Riders.Reset();
	bool bKept = false;
	for (AItemBase* Item : Items)
	{
		if (Buy(Item)) continue;
		// 사지 않는 것은 판에 그대로 두고 같이 올려 보냅니다. 구멍 밖으로 뱉어 내지 않습니다.
		Riders.Add(Item);
		bKept = true;
	}
	if (bKept) MulticastPlaySound(RejectSound);

	// 할당량을 채웠으면 바닥에서 키카드를 실어 올려 보냅니다
	if (bKeycardPending)
	{
		const FRotator Rotation(0.0f, GetActorRotation().Yaw + 180.0f, 0.0f);
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AKeycardItem* Card = World->SpawnActor<AKeycardItem>(AKeycardItem::StaticClass(), GetActorLocation(), Rotation, Spawn))
		{
			const UStaticMeshComponent* Mesh = Card->GetItemMesh();
			const FBoxSphereBounds Bounds = Mesh && Mesh->GetStaticMesh() ? Mesh->GetStaticMesh()->GetBounds() : FBoxSphereBounds(FVector::ZeroVector, FVector(6.0f, 4.0f, 0.2f), 7.0f);
			FVector CardCentre;
			if (!FindFreeSpot(Card, Bounds.BoxExtent, Rotation, CardCentre, PlateDrop))
				CardCentre = GetActorTransform().TransformPosition(FVector(0.0f, 0.0f, PlateTop - PlateDrop + Bounds.BoxExtent.Z + 0.5f));
			Card->OnDropped(CardCentre - Rotation.RotateVector(Bounds.Origin), Rotation);
			Riders.Add(Card);
			KeycardRider = Card;
			bKeycardPending = false;
			UE_LOG(LogDimhallow, Log, TEXT("[Quota][Server] The keycard rides the sell lift up"));
		}
	}
	UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Sell lift settled up: %d item(s) come back up"), Riders.Num());
}

void ASellMachineActor::KillDeepInShaft()
{
	UWorld* World = GetWorld();
	// 판이 안전한 깊이 안에 있으면 그 아래에는 아무도 갈 수 없습니다. 판이 통로를 막고 있기 때문입니다.
	if (!World || PlateDrop <= SafeDepth) return;

	const float Bottom = -(LiftDepth + ShaftSpare);
	const float Top = -SafeDepth;
	if (Top <= Bottom) return;

	const float Half = (Top - Bottom) * 0.5f;
	const FVector Centre = GetActorTransform().TransformPosition(FVector(0.0f, 0.0f, Bottom + Half));
	const FCollisionShape Box = FCollisionShape::MakeBox(FVector(OpeningHalf, OpeningHalf, Half));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SellMachineShaft), false, this);

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByChannel(Overlaps, Centre, GetActorQuat(), ECC_Pawn, Box, Params);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		ADimhallowCharacter* Victim = Cast<ADimhallowCharacter>(Overlap.GetActor());
		if (!Victim) continue;
		// 상자에 캡슐이 스치기만 한 사람은 아직 선을 넘지 않았습니다. 발이 어디 있는지로 봅니다.
		const UCapsuleComponent* Capsule = Victim->GetCapsuleComponent();
		const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 0.0f;
		const float FeetZ = GetActorTransform().InverseTransformPosition(Victim->GetActorLocation()).Z - HalfHeight;
		if (FeetZ > -SafeDepth) continue;
		if (!Victim->KillPlayer()) continue;
		UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Sell lift took someone past the safe depth: %s / Depth: %.0f"),
			*GetNameSafe(Victim), -FeetZ);
	}
}

bool ASellMachineActor::Buy(AItemBase* Item)
{
	if (!CanBuy(Item)) return false;

	AValuableItem* Valuable = Cast<AValuableItem>(Item);
	ARoundState* Round = ARoundState::Find(GetWorld());
	// 내려가는 사이에 판이 끝났으면 사지 않고 도로 올려 보냅니다.
	if (!Valuable || !Round || Round->Outcome != ERoundOutcome::Playing) return false;

	const int32 Price = Valuable->GetPrice();
	const FString ItemName = GetNameSafe(Item->GetClass());
	Item->Destroy();
	// 판 값은 먼저 이번 판 할당량을 채우고, 넘친 만큼만 방 돈에 들어갑니다. 판 기록에도 남겨 결산 화면에 보여 줍니다.
	ARoomBank* Bank = ARoomBank::Get(this);
	Round->AddSoldValue(Price);
	Round->AddQuotaProgress(Price);
	USubMission::Notify(this, SubMissionEvents::ItemSold, this);
	MulticastPlaySound(SellSound);
	UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Bought at the bottom: %s / Price: %d / Round takings: %d / Room money: %d"),
		*ItemName, Price, Round->SoldValue, Bank ? Bank->GetMoney() : 0);
	return true;
}

bool ASellMachineActor::CanBuy(const AItemBase* Item) const
{
	if (!IsValid(Item) || Item->GetHolder()) return false;
	// 판매기에 중요 아이템으로 지정해 둔 것은 값이 매겨져 있어도 사지 않습니다.
	for (const TSubclassOf<AItemBase>& Important : ImportantItemClasses)
	{
		if (*Important && Item->IsA(*Important)) return false;
	}
	return Item->IsA<AValuableItem>();
}

bool ASellMachineActor::TraceAimedPart(const ADimhallowCharacter* Player, FHitResult& Hit) const
{
	const UWorld* World = GetWorld();
	if (!World || !IsValid(Player)) return false;

	const FVector Start = Player->GetPawnViewLocation();
	const FVector End = Start + Player->GetViewRotation().Vector() * Player->GetInteractionDistance();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SellMachineAim), false, Player);
	return World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) && Hit.GetActor() == this;
}

void ASellMachineActor::FindItemsOnPlate(TArray<AItemBase*>& OutItems) const
{
	const UWorld* World = GetWorld();
	if (!World) return;

	const FVector Centre = GetActorTransform().TransformPosition(
		FVector(0.0f, 0.0f, PlateTop - PlateDrop + PlateBoxHeight * 0.5f));
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SellMachinePlate), false, this);
	World->OverlapMultiByChannel(Overlaps, Centre, GetActorQuat(), ECC_Visibility,
		FCollisionShape::MakeBox(FVector(OpeningHalf, OpeningHalf, PlateBoxHeight * 0.5f)), Params);

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AItemBase* Item = Cast<AItemBase>(Overlap.GetActor());
		if (Item && !Item->GetHolder()) OutItems.AddUnique(Item);
	}
}

bool ASellMachineActor::FindFreeSpot(const AItemBase* Item, const FVector& Extent, const FRotator& Rotation, FVector& OutCentre, float Drop) const
{
	UWorld* World = GetWorld();
	if (!World) return false;

	// 가운데부터 채우고, 자리가 차면 네 변, 그다음 네 귀퉁이로 밀어 놓습니다.
	static const FVector2D Spots[] = {
		{ 0.0f, 0.0f }, { 22.0f, 0.0f }, { -22.0f, 0.0f }, { 0.0f, 22.0f }, { 0.0f, -22.0f },
		{ 22.0f, 22.0f }, { 22.0f, -22.0f }, { -22.0f, 22.0f }, { -22.0f, -22.0f }
	};
	const FQuat Quat = Rotation.Quaternion();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SellMachineSpot), false, this);
	Params.AddIgnoredActor(Item);

	for (const FVector2D& Spot : Spots)
	{
		const FVector Centre = GetActorTransform().TransformPosition(FVector(Spot.X, Spot.Y, PlateTop - Drop + Extent.Z + 0.5f));
		if (World->OverlapBlockingTestByChannel(Centre, Quat, ECC_Visibility, FCollisionShape::MakeBox(Extent), Params)) continue;
		OutCentre = Centre;
		return true;
	}
	return false;
}

void ASellMachineActor::MulticastPlaySound_Implementation(USoundBase* Sound)
{
	if (Sound && GetNetMode() != NM_DedicatedServer) UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
}

AItemBase* ASellMachineActor::GetPlaceableItem(const ADimhallowCharacter* Character)
{
	const UInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;
	return Inventory ? Inventory->GetEquippedItem() : nullptr;
}

AValuableItem* ASellMachineActor::GetSellableItem(const ADimhallowCharacter* Character)
{
	return Cast<AValuableItem>(GetPlaceableItem(Character));
}
