#include "Interaction/ShopBoothActor.h"
#include "Items/ItemBase.h"
#include "Shop/PlayerWallet.h"
#include "gogamesoCharacter.h"
#include "Inventory/InventoryComponent.h"
#include "gogameso.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AShopBoothActor::AShopBoothActor()
{
	PrimaryActorTick.bCanEverTick = false;

	// 클라이언트가 구매 요청 RPC에 이 액터를 넘길 수 있도록 복제합니다. 바뀌는 상태는 없습니다.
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

void AShopBoothActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Slots.SetNum(SlotCount);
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

	// 진열품을 덮은 상자를 맞히면 바로 그 자리입니다.
	for (int32 Index = 0; Index < Reaches.Num(); ++Index)
		if (Reaches[Index].Get() == Hit.GetComponent()) return Index;

	// 상자를 살짝 빗나가 판매대 상판을 맞혔을 때만 가장 가까운 자리로 봅니다.
	// 벽이나 창, 계수대를 보고 있을 때는 아무것도 팔지 않습니다.
	const FVector Local = GetActorTransform().InverseTransformPosition(Hit.ImpactPoint);
	if (Local.X < CounterSpot.X - ReachSize.X || Local.Z < CounterSpot.Z - ReachSize.Z) return INDEX_NONE;

	int32 Nearest = INDEX_NONE;
	float NearestGap = SlotSpacing * 0.5f;
	for (int32 Index = 0; Index < SlotCount; ++Index)
	{
		const float Gap = FMath::Abs(Local.Y - GetSlotLocation(Index).Y);
		if (Gap < NearestGap)
		{
			NearestGap = Gap;
			Nearest = Index;
		}
	}
	return Nearest;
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

	UE_LOG(Loggogameso, Log, TEXT("[Shop][Server] Booth sold %s (slot %d) to %s"),
		*GetNameSafe(GetSlotItemClass(SlotIndex)), SlotIndex + 1, *GetNameSafe(Buyer->GetPlayerState()));
	MulticastPurchaseSound(Buyer);
	return true;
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
	return Slots.IsValidIndex(SlotIndex) && Slots[SlotIndex].ItemClass != nullptr;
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
	const TSubclassOf<AItemBase> ItemClass = GetSlotItemClass(SlotIndex);
	return ItemClass ? GetDefault<AItemBase>(ItemClass) : nullptr;
}

void AShopBoothActor::RefreshDisplays()
{
	// 지난번에 만든 부품 복사본을 지웁니다.
	for (UStaticMeshComponent* Part : DisplayParts)
		if (Part) Part->DestroyComponent();
	DisplayParts.Reset();

	for (int32 Index = 0; Index < SlotCount; ++Index) RefreshOneDisplay(Index);
}

void AShopBoothActor::RefreshOneDisplay(int32 SlotIndex)
{
	if (!Displays.IsValidIndex(SlotIndex) || !Reaches.IsValidIndex(SlotIndex)) return;
	UStaticMeshComponent* Display = Displays[SlotIndex];
	UBoxComponent* Reach = Reaches[SlotIndex];
	if (!Display || !Reach) return;

	const FVector Spot = GetSlotLocation(SlotIndex);
	Reach->SetBoxExtent(ReachSize * 0.5f);
	Reach->SetRelativeLocation(Spot + FVector(0.0f, 0.0f, ReachSize.Z * 0.5f));

	const AItemBase* Item = GetSlotDefaults(SlotIndex);
	const UStaticMeshComponent* Source = Item ? Item->GetItemMesh() : nullptr;
	UStaticMesh* Mesh = Source ? Source->GetStaticMesh() : nullptr;
	Display->SetStaticMesh(Mesh);
	Display->EmptyOverrideMaterials();
	// 파는 것이 없는 자리는 겨냥도 받지 않습니다.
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
	Display->SetRelativeLocation(Spot - FVector(Rest.X, Rest.Y, Bounds.Min.Z * Scale.Z));
}
