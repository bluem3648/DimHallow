#include "Interaction/ShopBoothActor.h"
#include "Items/ItemBase.h"
#include "Shop/PlayerWallet.h"
#include "Shop/ShopSettings.h"
#include "MapGen/MapGenDirector.h"
#include "gogamesoCharacter.h"
#include "Inventory/InventoryComponent.h"
#include "gogameso.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AShopBoothActor::AShopBoothActor()
{
	PrimaryActorTick.bCanEverTick = false;

	// 클라이언트가 구매 요청 RPC에 이 액터를 넘길 수 있도록, 또 팔린 자리를 모두가 비우도록 복제합니다.
	bReplicates = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Booth = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Booth"));
	Booth->SetupAttachment(Root);
	Booth->SetCollisionProfileName(TEXT("BlockAll"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BoothMesh(TEXT("/Game/MapGen/Props/Meshes/SM_Prop_ShopBooth.SM_Prop_ShopBooth"));
	if (BoothMesh.Succeeded()) Booth->SetStaticMesh(BoothMesh.Object);

	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultPurchase(TEXT("/Game/Audio/Interaction/Shop_Buy.Shop_Buy"));
	if (DefaultPurchase.Succeeded()) PurchaseSound = DefaultPurchase.Object;

	Slots.SetNum(SlotCount);
	for (int32 Index = 0; Index < SlotCount; ++Index)
	{
		// 진열품은 보여 주기만 하는 메시 복사본입니다. 충돌이 없으니 주울 수도, 밀 수도 없습니다.
		UStaticMeshComponent* Display = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Display_%d"), Index));
		Display->SetupAttachment(Root);
		Display->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Displays.Add(Display);

		// 겨냥을 받는 상자입니다. 사람은 통과하고 시선 검사만 막아서, 진열품 자체에 충돌을 주지 않아도 됩니다.
		UBoxComponent* Reach = CreateDefaultSubobject<UBoxComponent>(*FString::Printf(TEXT("Reach_%d"), Index));
		Reach->SetupAttachment(Root);
		Reach->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Reach->SetCollisionObjectType(ECC_WorldStatic);
		Reach->SetCollisionResponseToAllChannels(ECR_Ignore);
		Reach->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Reach->SetGenerateOverlapEvents(false);
		Reach->SetHiddenInGame(true);
		Reaches.Add(Reach);
	}
}

void AShopBoothActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AShopBoothActor, SoldSlots);
	DOREPLIFETIME(AShopBoothActor, Slots);
}

void AShopBoothActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Slots.SetNum(SlotCount);
	RefreshDisplays();
}

void AShopBoothActor::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority()) FillSlotsFromStock();
}

void AShopBoothActor::OnRep_Slots()
{
	RefreshDisplays();
}

void AShopBoothActor::FillSlotsFromStock()
{
	const UShopSettings* Settings = UShopSettings::Get();
	if (!Settings || Settings->ShelterStock.Num() == 0) return;
	const TArray<FShopStockEntry>& Stock = Settings->ShelterStock;

	// 같은 맵 시드에서는 같은 물건이 깔리도록, 창구가 선 자리를 시드에 섞습니다. 쉘터 셋은 자리가 다르므로
	// 서로 다른 물건을 팔고, 시드가 같은 판을 다시 열면 지난번과 같은 물건이 깔립니다.
	const AMapGenDirector* Director = AMapGenDirector::Find(GetWorld());
	const FVector Place = GetActorLocation();
	const uint32 Seed = HashCombine(GetTypeHash(Director ? Director->GetActiveSeed() : 0),
		GetTypeHash(FIntPoint(FMath::RoundToInt(Place.X), FMath::RoundToInt(Place.Y))));
	const FRandomStream Rng(static_cast<int32>(Seed));

	// 행마다 쓴 자리 수와, 가격이 달라도 같은 물건으로 치는 종류별 자리 수를 따로 셉니다.
	TArray<int32> RowTaken;
	RowTaken.SetNumZeroed(Stock.Num());
	TMap<FSoftObjectPath, int32> KindTaken;

	auto CanTake = [&](int32 Row)
	{
		const FShopStockEntry& Entry = Stock[Row];
		if (Entry.ItemClass.IsNull() || Entry.Weight <= 0.0f) return false;
		if (RowTaken[Row] >= Entry.MaxCount) return false;
		return KindTaken.FindRef(Entry.ItemClass.ToSoftObjectPath()) < Settings->MaxSameItemPerBooth;
	};

	Slots.Reset();
	Slots.SetNum(SlotCount);
	int32 Filled = 0;
	for (int32 SlotIndex = 0; SlotIndex < SlotCount; ++SlotIndex)
	{
		float Total = 0.0f;
		for (int32 Row = 0; Row < Stock.Num(); ++Row)
			if (CanTake(Row)) Total += Stock[Row].Weight;
		// 쓸 수 있는 행이 떨어지면 남은 자리는 비워 둡니다. 빈 자리는 아무것도 팔지 않습니다.
		if (Total <= 0.0f) break;

		float Roll = Rng.FRandRange(0.0f, Total);
		int32 Picked = INDEX_NONE;
		for (int32 Row = 0; Row < Stock.Num(); ++Row)
		{
			if (!CanTake(Row)) continue;
			Picked = Row;
			Roll -= Stock[Row].Weight;
			if (Roll <= 0.0f) break;
		}
		if (Picked == INDEX_NONE) break;

		const FShopStockEntry& Entry = Stock[Picked];
		Slots[SlotIndex].ItemClass = Entry.ItemClass.LoadSynchronous();
		Slots[SlotIndex].Price = Entry.Price;
		++RowTaken[Picked];
		++KindTaken.FindOrAdd(Entry.ItemClass.ToSoftObjectPath());
		++Filled;
	}

	UE_LOG(Loggogameso, Log, TEXT("[Shop] Booth at %s laid out %d of %d spots from %d stock rows (seed %u)"),
		*Place.ToCompactString(), Filled, SlotCount, Stock.Num(), Seed);
	RefreshDisplays();
}

FText AShopBoothActor::GetInteractionText_Implementation() const
{
	// 안내 문구는 화면을 보는 로컬 플레이어가 어디를 겨누는지와, 그 PC에 가진 돈으로 정합니다.
	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const int32 SlotIndex = FindAimedSlot(PC ? Cast<AgogamesoCharacter>(PC->GetPawn()) : nullptr);
	const AItemBase* Item = GetSlotDefaults(SlotIndex);
	if (!Item) return FText::GetEmpty();

	const int32 Price = GetSlotPrice(SlotIndex);
	const UPlayerWallet* Wallet = UWalletSubsystem::FindWallet(this);
	if (Wallet && !Wallet->CanAfford(Price))
		return FText::Format(NSLOCTEXT("Shop", "BoothCannotAfford", "{0} 구매 (${1}) - 돈이 부족합니다"),
			Item->GetDisplayName(), FText::AsNumber(Price));
	return FText::Format(NSLOCTEXT("Shop", "BoothBuyPrompt", "{0} 구매 (${1})"),
		Item->GetDisplayName(), FText::AsNumber(Price));
}

int32 AShopBoothActor::FindAimedSlot(const AgogamesoCharacter* Player) const
{
	const UWorld* World = GetWorld();
	if (!World || !IsValid(Player)) return INDEX_NONE;

	const FVector Start = Player->GetPawnViewLocation();
	const FVector End = Start + Player->GetViewRotation().Vector() * Player->GetInteractionDistance();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ShopBoothAim), false, Player);
	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) || Hit.GetActor() != this)
		return INDEX_NONE;

	// 물건을 감싼 상자를 맞혔을 때만 그 자리입니다. 상자가 물건에 딱 붙어 있으므로,
	// 판매대 상판이나 벽·창·계수대를 보고 있으면 아무것도 팔지 않습니다. 허공을 보고 사지는 일이 없습니다.
	for (int32 Index = 0; Index < Reaches.Num(); ++Index)
		if (Reaches[Index].Get() == Hit.GetComponent()) return Index;
	return INDEX_NONE;
}

bool AShopBoothActor::TryPayLocally() const
{
	LastPaidSlot = INDEX_NONE;

	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const int32 SlotIndex = FindAimedSlot(PC ? Cast<AgogamesoCharacter>(PC->GetPawn()) : nullptr);
	if (!IsSellingSlot(SlotIndex)) return false;

	const int32 Price = GetSlotPrice(SlotIndex);
	UPlayerWallet* Wallet = UWalletSubsystem::FindWallet(this);
	if (!Wallet || !Wallet->TrySpend(Price))
	{
		UE_LOG(Loggogameso, Log, TEXT("[Shop] Not bought: not enough money / Price: %d / Money: %d"),
			Price, Wallet ? Wallet->GetMoney() : 0);
		return false;
	}

	LastPaidSlot = SlotIndex;
	UE_LOG(Loggogameso, Log, TEXT("[Shop] Paid %d for %s at the booth / Money left: %d"),
		Price, *GetNameSafe(GetSlotItemClass(SlotIndex)), Wallet->GetMoney());
	if (PurchaseSound && GetNetMode() != NM_DedicatedServer)
		UGameplayStatics::PlaySoundAtLocation(this, PurchaseSound, GetActorLocation(), PurchaseSoundVolume);
	return true;
}

void AShopBoothActor::RefundLocally() const
{
	if (!IsSellingSlot(LastPaidSlot)) return;
	if (UPlayerWallet* Wallet = UWalletSubsystem::FindWallet(this))
	{
		Wallet->Add(GetSlotPrice(LastPaidSlot));
		UE_LOG(Loggogameso, Log, TEXT("[Shop] Purchase turned down by the server. Refunded %d / Money: %d"),
			GetSlotPrice(LastPaidSlot), Wallet->GetMoney());
	}
	LastPaidSlot = INDEX_NONE;
}

bool AShopBoothActor::HandleInteractionRequest(AgogamesoCharacter* Buyer)
{
	if (!HasAuthority() || !IsValid(Buyer)) return false;

	// 창구는 벽 속에 묻혀 있어 액터 중심까지 가는 선이 판매대에 막힙니다.
	// 그래서 일반 검사 대신 서버가 구매자의 시선을 직접 따라가 어느 자리를 겨누는지 알아냅니다.
	const int32 SlotIndex = FindAimedSlot(Buyer);
	if (!IsSellingSlot(SlotIndex))
	{
		UE_LOG(Loggogameso, Warning, TEXT("[Shop][Server] Booth rejected: no item aimed at / Player: %s"), *GetNameSafe(Buyer));
		return false;
	}

	if (!DeliverItem(Buyer, SlotIndex))
	{
		UE_LOG(Loggogameso, Log, TEXT("[Shop][Server] Booth rejected: nowhere to put %s"),
			*GetNameSafe(GetSlotItemClass(SlotIndex)));
		return false;
	}

	// 자리마다 물건은 하나뿐입니다. 팔린 자리는 비워서 아무도 다시 사지 못하게 합니다.
	SoldSlots |= 1 << SlotIndex;
	// 서버에서는 OnRep가 돌지 않으므로 여기서 직접 치웁니다.
	RefreshDisplays();

	UE_LOG(Loggogameso, Log, TEXT("[Shop][Server] Booth sold %s (slot %d) to %s"),
		*GetNameSafe(GetSlotItemClass(SlotIndex)), SlotIndex + 1, *GetNameSafe(Buyer->GetPlayerState()));
	MulticastPurchaseSound(Buyer);
	return true;
}

void AShopBoothActor::OnRep_Sold()
{
	RefreshDisplays();
}

AItemBase* AShopBoothActor::DeliverItem(AgogamesoCharacter* Buyer, int32 SlotIndex)
{
	UWorld* World = GetWorld();
	UInventoryComponent* Inventory = IsValid(Buyer) ? Buyer->GetInventory() : nullptr;
	const TSubclassOf<AItemBase> ItemClass = GetSlotItemClass(SlotIndex);
	if (!World || !Inventory || !ItemClass) return nullptr;

	// 진열품은 메시 복사본일 뿐이라 그대로 두고, 여기서 진짜 아이템 액터를 하나 만듭니다.
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AItemBase* Item = World->SpawnActor<AItemBase>(ItemClass, GetActorTransform(), Spawn);
	if (!Item) return nullptr;

	if (Inventory->TryAddItem(Item) != INDEX_NONE) return Item;

	// 인벤토리가 가득 찼으면 산 자리에 그대로 올려 둡니다. 거기도 막혔으면 구매자 발밑에 내려놓습니다.
	if (PlaceOnCounter(Item, SlotIndex) || Inventory->GiveItemOnFloor(Item))
	{
		UE_LOG(Loggogameso, Log, TEXT("[Shop][Server] Inventory full: %s left at the booth"), *GetNameSafe(ItemClass));
		return Item;
	}

	Item->Destroy();
	return nullptr;
}

bool AShopBoothActor::PlaceOnCounter(AItemBase* Item, int32 SlotIndex) const
{
	UWorld* World = GetWorld();
	const UStaticMeshComponent* ItemMesh = IsValid(Item) ? Item->GetItemMesh() : nullptr;
	if (!World || !ItemMesh || !ItemMesh->GetStaticMesh()) return false;

	const FVector ItemScale = ItemMesh->GetRelativeScale3D();
	const FBoxSphereBounds Bounds = ItemMesh->GetStaticMesh()->GetBounds()
		.TransformBy(FTransform(FQuat::Identity, FVector::ZeroVector, ItemScale));
	const FVector Extent = Bounds.BoxExtent.ComponentMax(FVector(1.0f));

	// 창구를 등지고 놓여 진열품과 같은 쪽을 봅니다.
	const FRotator Rotation = GetActorRotation();
	const FQuat Quat = Rotation.Quaternion();
	const FCollisionShape Shape = FCollisionShape::MakeBox(Extent);
	// 판매대 자체는 검사에서 빼고, 먼저 놓인 다른 물건만 겹침으로 셉니다.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ShopBoothCounter), false, this);
	Params.AddIgnoredActor(Item);

	const FVector Local = GetSlotLocation(SlotIndex);
	const float Sides[] = { 0.0f, -HandOverSideStep, HandOverSideStep, -2.0f * HandOverSideStep, 2.0f * HandOverSideStep };
	for (const float Side : Sides)
	{
		const FVector Spot = GetActorTransform().TransformPosition(Local + FVector(HandOverForward, Side, 0.0f));
		const FVector Center = Spot + FVector(0.0f, 0.0f, Extent.Z + 1.0f);
		if (World->OverlapBlockingTestByChannel(Center, Quat, ECC_Visibility, Shape, Params)) continue;
		Item->OnDropped(Center - Quat.RotateVector(Bounds.Origin), Rotation);
		return true;
	}
	return false;
}

void AShopBoothActor::MulticastPurchaseSound_Implementation(APawn* Buyer)
{
	// 산 사람은 돈을 낼 때 이미 들었으니 두 번 나지 않게 건너뜁니다.
	if (GetNetMode() == NM_DedicatedServer || (Buyer && Buyer->IsLocallyControlled())) return;
	if (PurchaseSound) UGameplayStatics::PlaySoundAtLocation(this, PurchaseSound, GetActorLocation(), PurchaseSoundVolume);
}

bool AShopBoothActor::IsSellingSlot(int32 SlotIndex) const
{
	return Slots.IsValidIndex(SlotIndex) && Slots[SlotIndex].ItemClass != nullptr && !IsSlotSold(SlotIndex);
}

bool AShopBoothActor::IsSlotSold(int32 SlotIndex) const
{
	return Slots.IsValidIndex(SlotIndex) && (SoldSlots & (1 << SlotIndex)) != 0;
}

void AShopBoothActor::ShowAimedOutline(const AgogamesoCharacter* Player, int32 StencilValue) const
{
	const int32 Aimed = IsValid(Player) ? FindAimedSlot(Player) : INDEX_NONE;
	if (Aimed == OutlinedSlot) return;

	SetSlotOutline(OutlinedSlot, false, StencilValue);
	SetSlotOutline(Aimed, true, StencilValue);
	OutlinedSlot = Aimed;
}

void AShopBoothActor::SetSlotOutline(int32 SlotIndex, bool bOutlined, int32 StencilValue) const
{
	if (!Displays.IsValidIndex(SlotIndex)) return;
	UStaticMeshComponent* Display = Displays[SlotIndex].Get();
	if (!Display) return;

	// 진열품에 매달린 복사본(샷건 총열 등)까지 함께 칠해야 윤곽선이 물건 하나로 보입니다.
	TArray<USceneComponent*> Painted;
	Display->GetChildrenComponents(true, Painted);
	Painted.Add(Display);
	for (USceneComponent* Part : Painted)
	{
		if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Part))
		{
			Primitive->SetCustomDepthStencilValue(StencilValue);
			Primitive->SetRenderCustomDepth(bOutlined);
		}
	}
}

TSubclassOf<AItemBase> AShopBoothActor::GetSlotItemClass(int32 SlotIndex) const
{
	return Slots.IsValidIndex(SlotIndex) ? Slots[SlotIndex].ItemClass : nullptr;
}

int32 AShopBoothActor::GetSlotPrice(int32 SlotIndex) const
{
	return Slots.IsValidIndex(SlotIndex) ? Slots[SlotIndex].Price : 0;
}

FVector AShopBoothActor::GetSlotLocation(int32 SlotIndex) const
{
	const float Offset = (SlotIndex - (SlotCount - 1) * 0.5f) * SlotSpacing;
	return CounterSpot + FVector(0.0f, Offset, 0.0f);
}

const AItemBase* AShopBoothActor::GetSlotDefaults(int32 SlotIndex) const
{
	// 팔려 나간 자리는 파는 것이 없습니다. 진열도, 안내 문구도 여기서 같이 사라집니다.
	const TSubclassOf<AItemBase> ItemClass = IsSellingSlot(SlotIndex) ? GetSlotItemClass(SlotIndex) : nullptr;
	return ItemClass ? GetDefault<AItemBase>(ItemClass) : nullptr;
}

void AShopBoothActor::RefreshDisplays()
{
	// 지난번에 만든 부품 복사본을 지웁니다.
	for (UStaticMeshComponent* Part : DisplayParts)
		if (Part) Part->DestroyComponent();
	DisplayParts.Reset();
	// 칠해 두었던 것이 사라질 수 있으므로 윤곽선은 다음 프레임에 다시 정합니다.
	OutlinedSlot = INDEX_NONE;

	for (int32 Index = 0; Index < SlotCount; ++Index) RefreshOneDisplay(Index);
}

void AShopBoothActor::RefreshOneDisplay(int32 SlotIndex)
{
	if (!Displays.IsValidIndex(SlotIndex) || !Reaches.IsValidIndex(SlotIndex)) return;
	UStaticMeshComponent* Display = Displays[SlotIndex];
	UBoxComponent* Reach = Reaches[SlotIndex];
	if (!Display || !Reach) return;

	const FVector Spot = GetSlotLocation(SlotIndex);
	const AItemBase* Item = GetSlotDefaults(SlotIndex);
	const UStaticMeshComponent* Source = Item ? Item->GetItemMesh() : nullptr;
	UStaticMesh* Mesh = Source ? Source->GetStaticMesh() : nullptr;
	Display->SetStaticMesh(Mesh);
	Display->EmptyOverrideMaterials();
	// 파는 것이 없거나 이미 팔린 자리는 겨냥도 받지 않습니다.
	Reach->SetCollisionEnabled(Mesh ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	if (!Mesh) return;

	for (int32 Slot = 0; Slot < Source->GetNumMaterials(); ++Slot)
		Display->SetMaterial(Slot, Source->GetMaterial(Slot));

	// 아이템 메시에 붙은 다른 메시(샷건 총열 등)도 같은 자리에 복사합니다. 크기 맞춤에도 포함합니다.
	FBox Bounds = Mesh->GetBoundingBox();
	TInlineComponentArray<UStaticMeshComponent*> ItemParts(Item);
	for (const UStaticMeshComponent* ItemPart : ItemParts)
	{
		if (ItemPart == Source || !ItemPart->GetStaticMesh()) continue;
		// 아이템 메시 기준 위치를 부모를 따라 올라가며 구합니다. 아이템 메시 밑에 없는 메시는 건너뜁니다.
		FTransform ToSource = ItemPart->GetRelativeTransform();
		const USceneComponent* Parent = ItemPart->GetAttachParent();
		while (Parent && Parent != Source)
		{
			ToSource = ToSource * Parent->GetRelativeTransform();
			Parent = Parent->GetAttachParent();
		}
		if (Parent != Source) continue;

		UStaticMeshComponent* Copy = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		// 에디터에서 구성을 다시 돌릴 때 엔진이 함께 지우도록 구성 단계에서 만든 컴포넌트로 표시합니다.
		Copy->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Copy->SetStaticMesh(ItemPart->GetStaticMesh());
		for (int32 Slot = 0; Slot < ItemPart->GetNumMaterials(); ++Slot)
			Copy->SetMaterial(Slot, ItemPart->GetMaterial(Slot));
		Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Copy->SetupAttachment(Display);
		Copy->SetRelativeTransform(ToSource);
		Copy->RegisterComponent();
		DisplayParts.Add(Copy);
		Bounds += ItemPart->GetStaticMesh()->GetBoundingBox().TransformBy(ToSource);
	}

	// 비율은 그대로 두고, 판매대를 넘칠 만큼 큰 것만 줄입니다. 작은 물건은 실제 크기 그대로 놓입니다.
	const FVector ItemScale = Source->GetRelativeScale3D();
	const float Longest = (Bounds.GetSize() * ItemScale.GetAbs()).GetMax();
	const float Fit = (Longest > DisplayMaxSize && Longest > KINDA_SMALL_NUMBER) ? DisplayMaxSize / Longest : 1.0f;
	const FVector Scale = ItemScale * Fit;
	Display->SetRelativeScale3D(Scale);

	// 한 줄로 찍어 낸 것처럼 보이지 않게 자리마다 조금씩 다르게 돌려 둡니다.
	const float Yaw = DisplayYawSpread * (((SlotIndex * 37) % 21) / 10.0f - 1.0f);
	Display->SetRelativeRotation(FRotator(0.0f, Yaw, 0.0f));

	// 가운데를 자리에 맞추고 밑면이 판매대 상판에 닿게 내려놓습니다.
	const FVector Center = Bounds.GetCenter() * Scale;
	const FVector Rest = FRotator(0.0f, Yaw, 0.0f).RotateVector(FVector(Center.X, Center.Y, 0.0f));
	const FVector Rested = Spot - FVector(Rest.X, Rest.Y, Bounds.Min.Z * Scale.Z);
	Display->SetRelativeLocation(Rested);

	// 겨냥 상자는 놓인 진열품을 그대로 감쌉니다. 상자가 물건보다 크면 그 차이만큼 허공을 보고도 사집니다.
	const FBox Reached = Bounds.TransformBy(FTransform(FRotator(0.0f, Yaw, 0.0f), Rested, Scale)).ExpandBy(ReachMargin);
	Reach->SetBoxExtent(Reached.GetExtent().ComponentMax(FVector(ReachMinSize * 0.5f)));
	Reach->SetRelativeLocation(Reached.GetCenter());
}
