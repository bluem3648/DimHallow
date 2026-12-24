#include "Interaction/VendingMachineActor.h"
#include "Interaction/VendingSignWidget.h"
#include "Items/ItemBase.h"
#include "Shop/RoomBank.h"
#include "DimhallowCharacter.h"
#include "Inventory/InventoryComponent.h"
#include "Items/AmmoItem.h"
#include "Items/ShotgunItem.h"
#include "Shop/ShopSettings.h"
#include "EngineUtils.h"
#include "DimhallowPlayerState.h"
#include "Dimhallow.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Sound/SoundBase.h"

AVendingMachineActor::AVendingMachineActor()
{
	PrimaryActorTick.bCanEverTick = true;

	// 클라이언트가 구매 요청 RPC에 이 액터를 넘길 수 있도록 복제합니다. 바뀌는 상태는 없습니다.
	bReplicates = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultPurchase(TEXT("/Game/Audio/Interaction/Shop_Buy.Shop_Buy"));
	if (DefaultPurchase.Succeeded()) PurchaseSound = DefaultPurchase.Object;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	// 기본 도형 하나의 크기는 100cm입니다. 위치와 크기는 cm 단위로 적고 배율로 바꿉니다.
	// 엔진 큐브의 기본 머티리얼(WorldGrid)에는 색 값이 없어서 Color 값이 있는 기본 도형 머티리얼로 바꿉니다.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	ShapeMaterial = BasicShapeMaterial.Object;

	UStaticMesh* CubeMesh = Cube.Object;
	UMaterialInterface* PartMaterial = ShapeMaterial;
	auto MakeBox = [this, CubeMesh, PartMaterial](const TCHAR* Name, const FVector& Center, const FVector& Size)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Root);
		if (CubeMesh) Part->SetStaticMesh(CubeMesh);
		if (PartMaterial) Part->SetMaterial(0, PartMaterial);
		Part->SetRelativeLocation(Center);
		Part->SetRelativeScale3D(Size / 100.0f);
		Part->SetCollisionProfileName(TEXT("BlockAll"));
		return Part;
	};

	// 폭 100, 깊이 80, 높이 200cm 캐비닛. 앞면(+X) 가운데에 진열 창이 뚫려 있습니다.
	CabinetParts.Add(MakeBox(TEXT("CabinetBottom"), FVector(0, 0, 40), FVector(80, 100, 80)));
	CabinetParts.Add(MakeBox(TEXT("CabinetTop"), FVector(0, 0, 180), FVector(80, 100, 40)));
	CabinetParts.Add(MakeBox(TEXT("CabinetLeft"), FVector(0, -45, 120), FVector(80, 10, 80)));
	CabinetParts.Add(MakeBox(TEXT("CabinetRight"), FVector(0, 45, 120), FVector(80, 10, 80)));
	WindowBack = MakeBox(TEXT("WindowBack"), FVector(-35, 0, 120), FVector(10, 80, 80));

	Pedestal = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pedestal"));
	Pedestal->SetupAttachment(Root);
	if (Cylinder.Succeeded()) Pedestal->SetStaticMesh(Cylinder.Object);
	if (PartMaterial) Pedestal->SetMaterial(0, PartMaterial);
	Pedestal->SetRelativeLocation(FVector(5, 0, 82));
	Pedestal->SetRelativeScale3D(FVector(0.5f, 0.5f, 0.04f));
	Pedestal->SetCollisionProfileName(TEXT("BlockAll"));

	DisplayPivot = CreateDefaultSubobject<USceneComponent>(TEXT("DisplayPivot"));
	DisplayPivot->SetupAttachment(Root);
	DisplayPivot->SetRelativeLocation(FVector(5, 0, 115));

	DisplayMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DisplayMesh"));
	DisplayMesh->SetupAttachment(DisplayPivot);
	DisplayMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DisplayMesh->SetCastShadow(false);

	DisplayLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("DisplayLight"));
	DisplayLight->SetupAttachment(Root);
	DisplayLight->SetRelativeLocation(FVector(10, 0, 95));
	DisplayLight->SetIntensityUnits(ELightUnits::Candelas);
	DisplayLight->SetIntensity(4.0f);
	DisplayLight->SetAttenuationRadius(90.0f);
	DisplayLight->SetLightColor(FLinearColor(0.35f, 0.75f, 1.0f));
	DisplayLight->SetCastShadows(false);
	PurchaseFlash = CreateDefaultSubobject<UPointLightComponent>(TEXT("PurchaseFlash"));
	PurchaseFlash->SetupAttachment(Root);
	PurchaseFlash->SetRelativeLocation(FVector(45, 0, 110));
	PurchaseFlash->SetIntensityUnits(ELightUnits::Candelas);
	PurchaseFlash->SetIntensity(0.0f);
	PurchaseFlash->SetAttenuationRadius(PurchaseFlashRadius);
	PurchaseFlash->SetCastShadows(false);
	PurchaseFlash->SetVisibility(false);

	Sign = CreateDefaultSubobject<UWidgetComponent>(TEXT("Sign"));
	Sign->SetupAttachment(Root);
	Sign->SetWidgetSpace(EWidgetSpace::World);
	Sign->SetWidgetClass(UVendingSignWidget::StaticClass());
	Sign->SetDrawSize(FVector2D(180, 76));
	Sign->SetRelativeLocation(FVector(40.5f, 0, 180));
	Sign->SetRelativeScale3D(FVector(0.5f));
	Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// 실제 자판기 모델. 진열창 자리가 뚫려 있어서 안의 받침대와 상품이 보입니다.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Model(TEXT("/Game/MapGen/Props/VendingMachine/SM_Prop_VendingMachine.SM_Prop_VendingMachine"));
	if (Model.Succeeded()) CabinetModel = Model.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlassFinder(TEXT("/Game/MapGen/Props/VendingMachine/M_Prop_VendingGlass.M_Prop_VendingGlass"));
	if (GlassFinder.Succeeded()) GlassMaterial = GlassFinder.Object;

	CabinetMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CabinetMesh"));
	CabinetMesh->SetupAttachment(Root);
	CabinetMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	CabinetCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("CabinetCollision"));
	CabinetCollision->SetupAttachment(Root);
	CabinetCollision->SetCollisionProfileName(TEXT("BlockAll"));

	Glass = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Glass"));
	Glass->SetupAttachment(Root);
	if (CubeMesh) Glass->SetStaticMesh(CubeMesh);
	Glass->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Glass->SetCastShadow(false);

	// 위젯 크기는 생성자에서 정해 두어야 에디터에서도 바로 맞게 보입니다.
	if (CabinetModel) RefreshCabinet();
}

void AVendingMachineActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshColors();
	RefreshCabinet();
	RefreshDisplay();
	RefreshSign();
}

void AVendingMachineActor::BeginPlay()
{
	Super::BeginPlay();
	RefreshSign();

	// 화면이 없는 전용 서버에서는 진열품을 돌릴 필요가 없습니다.
	if (GetNetMode() == NM_DedicatedServer) SetActorTickEnabled(false);
}

void AVendingMachineActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// a purchase lights the machine up in a quick flash that dies away, and sets the item on show spinning
	const float SinceBuy = GetWorld()->GetTimeSeconds() - PurchaseFlashStart;
	const float Flash = SinceBuy >= 0.0f && SinceBuy < PurchaseFlashTime ? FMath::Sin(PI * FMath::Min(SinceBuy / (PurchaseFlashTime * 0.15f), 1.0f) * 0.5f) * FMath::Square(1.0f - SinceBuy / PurchaseFlashTime) : 0.0f;
	PurchaseFlash->SetVisibility(Flash > 0.0f);
	if (Flash > 0.0f)
	{
		PurchaseFlash->SetAttenuationRadius(PurchaseFlashRadius);
		PurchaseFlash->SetLightColor(PurchaseFlashColor);
		PurchaseFlash->SetIntensity(PurchaseFlashIntensity * Flash);
	}
	if (DisplayMesh->GetStaticMesh()) DisplayPivot->AddLocalRotation(FRotator(0, DisplaySpinSpeed * (1.0f + (PurchaseSpinBoost - 1.0f) * Flash) * DeltaSeconds, 0));
}

FText AVendingMachineActor::GetInteractionText_Implementation() const
{
	if (bBuysFromPlayers)
	{
		// 이 화면의 내 캐릭터가 들고 있는 아이템을 봅니다
		const auto* Me = Cast<ADimhallowCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
		const AItemBase* Held = Me && Me->GetInventory() ? Me->GetInventory()->GetEquippedItem() : nullptr;
		if (!Held) return NSLOCTEXT("Shop", "SellNothing", "팔 아이템을 손에 드세요");
		const int32 SellPrice = GetSellPrice(Held);
		if (SellPrice < 0) return FText::Format(NSLOCTEXT("Shop", "SellRefused", "{0}은(는) 팔 수 없습니다"), Held->GetDisplayName());
		return FText::Format(NSLOCTEXT("Shop", "SellPrompt", "{0} 하나 판매 (+${1})"), Held->GetDisplayName(), FText::AsNumber(SellPrice));
	}
	const AItemBase* Item = GetItemDefaults();
	if (!Item) return FText::GetEmpty();

	// 안내 문구는 모두가 함께 쓰는 방 돈으로 판단합니다.
	const ARoomBank* Bank = ARoomBank::Find(this);
	if (Bank && !Bank->CanAfford(Price))
		return FText::Format(NSLOCTEXT("Shop", "CannotAffordPrompt", "{0} 구매 (${1}) - 돈이 부족합니다"),
			Item->GetDisplayName(), FText::AsNumber(Price));
	return FText::Format(NSLOCTEXT("Shop", "BuyPrompt", "{0} 구매 (${1})"), Item->GetDisplayName(), FText::AsNumber(Price));
}

bool AVendingMachineActor::CanBuyLocally() const
{
	if (bBuysFromPlayers)
	{
		const auto* Me = Cast<ADimhallowCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
		const AItemBase* Held = Me && Me->GetInventory() ? Me->GetInventory()->GetEquippedItem() : nullptr;
		return Held && GetSellPrice(Held) >= 0;
	}
	const ARoomBank* Bank = ARoomBank::Find(this);
	if (!ItemClass || !Bank || !Bank->CanAfford(Price))
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Shop] Not bought: not enough room money / Price: %d / Money: %d"), Price, Bank ? Bank->GetMoney() : 0);
		return false;
	}
	return true;
}

int32 AVendingMachineActor::GetSellPrice(const AItemBase* Item) const
{
	// 같은 레벨에서 그 물건을 파는 자판기 가격 그대로 쳐 줍니다. 강화는 쳐 주지 않습니다. 파는 자판기가 없으면 못 팝니다
	if (!Item || !GetWorld()) return -1;
	auto Listed = [this](const UClass* Kind)
	{
		for (TActorIterator<AVendingMachineActor> It(GetWorld()); It; ++It)
			if (!It->bBuysFromPlayers && It->ItemClass == Kind) return It->Price;
		return -1;
	};
	const int32 Base = Listed(Item->GetClass());
	const AShotgunItem* Shotgun = Cast<AShotgunItem>(Item);
	const APawn* Holder = Item->GetHolder();
	const UInventoryComponent* Inventory = Holder ? Holder->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (Base < 0 || !Shotgun || !Inventory) return Base;

	// 샷건 값에는 기본 탄(총에 든 것 + 기본 예비탄)이 들어 있습니다. 남은 탄이 그보다 많으면 한 발에 탄 값만큼 더 주고, 적으면 깎습니다
	const UClass* AmmoClass = UShopSettings::Get()->AmmoItemClass.LoadSynchronous();
	const int32 BoxPrice = AmmoClass ? Listed(AmmoClass) : -1;
	if (BoxPrice < 0) return Base;
	const int32 PerBox = FMath::Max(1, GetDefault<AAmmoItem>(AmmoClass)->GetShellCount());
	const int32 Included = GetDefault<AShotgunItem>(Shotgun->GetClass())->GetLoadedShells() + Inventory->GetStartingReserveShells();
	const int32 Has = Shotgun->GetLoadedShells() + Inventory->GetReserveShells();
	return FMath::Max(0, Base + (Has - Included) * BoxPrice / PerBox);
}

bool AVendingMachineActor::TrySell(ADimhallowCharacter* Seller)
{
	UInventoryComponent* Inventory = IsValid(Seller) ? Seller->GetInventory() : nullptr;
	AItemBase* Item = Inventory ? Inventory->GetEquippedItem() : nullptr;
	const int32 SellPrice = GetSellPrice(Item);
	ARoomBank* Bank = ARoomBank::Get(this);
	if (!HasAuthority() || !Item || SellPrice < 0 || !Bank) return false;

	// 한 번에 하나만 팝니다. 샷건탄은 한 상자(자판기에서 한 번 사는 만큼), 붕대·진정제는 한 개입니다
	bool bKeepsRest = false;
	if (AAmmoItem* Ammo = Cast<AAmmoItem>(Item))
	{
		const int32 PerBox = FMath::Max(1, GetDefault<AAmmoItem>(Ammo->GetClass())->GetShellCount());
		if (Ammo->GetShellCount() > PerBox) { Ammo->SetShellCount(Ammo->GetShellCount() - PerBox); bKeepsRest = true; }
	}
	else bKeepsRest = Item->ConsumeOneFromStack();
	const bool bShotgun = Item->IsA<AShotgunItem>();
	if (!bKeepsRest)
	{
		Inventory->RemoveItem(Item);
		Item->Destroy();
	}
	// 샷건을 팔면 탄도 값을 쳐 받았으니 예비탄을 기본만큼으로 되돌립니다
	if (bShotgun)
	{
		const int32 Extra = Inventory->GetReserveShells() - Inventory->GetStartingReserveShells();
		if (Extra > 0) Inventory->TakeReserveShells(Extra);
		else if (Extra < 0) Inventory->AddReserveShells(-Extra);
	}
	Bank->AddMoney(SellPrice);
	UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] %s sold one %s for %d / Room money: %d"),
		*GetNameSafe(Seller->GetPlayerState()), *GetNameSafe(Item->GetClass()), SellPrice, Bank->GetMoney());
	MulticastPurchaseEffect(Seller);
	return true;
}

bool AVendingMachineActor::TryPurchase(ADimhallowCharacter* Buyer)
{
	if (bBuysFromPlayers) return TrySell(Buyer);
	if (!HasAuthority() || !IsValid(Buyer) || !ItemClass) return false;

	// 돈은 서버가 방 돈에서 뺍니다. 두 사람이 동시에 사도 먼저 도착한 요청만 남은 돈으로 계산됩니다.
	ARoomBank* Bank = ARoomBank::Get(this);
	if (!Bank || !Bank->TrySpend(Price))
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Not bought: room money %d is short of %d"), Bank ? Bank->GetMoney() : 0, Price);
		return false;
	}

	// 쉘터 자판기는 판이 진행 중일 때 쓰므로 다음 판으로 미루지 않고 그 자리에서 바닥에 내려놓습니다.
	// 로비 자판기는 산 사람 인벤토리에 바로 넣습니다. 들고 있던 아이템은 판에도 그대로 들고 갑니다
	if (bDeliverNow || IsInLobby())
	{
		if (!DeliverItem(Buyer))
		{
			Bank->AddMoney(Price);
			return false;
		}
		UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Handed over now: %s to %s / Room money: %d"),
			*GetNameSafe(ItemClass), *GetNameSafe(Buyer->GetPlayerState()), Bank->GetMoney());
		MulticastPurchaseEffect(Buyer);
		return true;
	}

	// 구매 아이템은 팀 공용 목록에 들어가고, 다음 판 시작 때 구매 테이블에 놓입니다.
	Bank->AddPurchase(ItemClass);
	UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Bought: %s by %s / Team owns now: %d / Room money: %d"),
		*GetNameSafe(ItemClass), *GetNameSafe(Buyer->GetPlayerState()), Bank->GetPurchaseCount(ItemClass), Bank->GetMoney());
	MulticastPurchaseEffect(Buyer);
	return true;
}

AItemBase* AVendingMachineActor::DeliverItem(ADimhallowCharacter* Buyer)
{
	UWorld* World = GetWorld();
	UInventoryComponent* Inventory = IsValid(Buyer) ? Buyer->GetInventory() : nullptr;
	if (!World || !Inventory) return nullptr;

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AItemBase* Item = World->SpawnActor<AItemBase>(ItemClass, Buyer->GetActorTransform(), Spawn);
	if (!Item) return nullptr;
	if (IsInLobby() && Inventory->TryAddItem(Item) != INDEX_NONE) return Item;

	// 자판기 쪽 바닥에 먼저 놓아 보고, 그 자리가 막혀 있으면 발밑에 놓습니다. 둘 다 안 되면 구매를 되돌립니다.
	const FVector Toward = (GetActorLocation() - Buyer->GetActorLocation()).GetSafeNormal2D() * DeliverDistance;
	if (!Inventory->GiveItemOnFloor(Item, FVector2D(Toward.X, Toward.Y)) && !Inventory->GiveItemOnFloor(Item))
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Not handed over: no room for %s"), *GetNameSafe(ItemClass));
		Item->Destroy();
		return nullptr;
	}
	return Item;
}

void AVendingMachineActor::MulticastPurchaseEffect_Implementation(APawn* Buyer)
{
	// 서버가 돈을 뺀 뒤에 모두에게 빛과 소리를 냅니다. 산 사람도 이때 듣습니다.
	if (GetNetMode() == NM_DedicatedServer) return;
	PurchaseFlashStart = GetWorld()->GetTimeSeconds();
	if (PurchaseSound) UGameplayStatics::PlaySoundAtLocation(this, PurchaseSound, GetActorLocation(), PurchaseSoundVolume);
}

bool AVendingMachineActor::IsInLobby() const
{
	return UGameplayStatics::GetCurrentLevelName(this, true) == UMultiplayerSessionSubsystem::GetLobbyMapName();
}

const AItemBase* AVendingMachineActor::GetItemDefaults() const
{
	// 판매(매입) 자판기는 진열창을 비워 둡니다
	return ItemClass && !bBuysFromPlayers ? GetDefault<AItemBase>(ItemClass) : nullptr;
}

void AVendingMachineActor::RefreshDisplay()
{
	// 지난번에 만든 부품 복사본을 지웁니다.
	for (UStaticMeshComponent* Part : DisplayParts)
		if (Part) Part->DestroyComponent();
	DisplayParts.Reset();

	const AItemBase* Item = GetItemDefaults();
	const UStaticMeshComponent* Source = Item ? Item->GetItemMesh() : nullptr;
	UStaticMesh* Mesh = Source ? Source->GetStaticMesh() : nullptr;
	DisplayMesh->SetStaticMesh(Mesh);
	DisplayMesh->EmptyOverrideMaterials();
	if (!Mesh) return;
	for (int32 Index = 0; Index < Source->GetNumMaterials(); ++Index)
		DisplayMesh->SetMaterial(Index, Source->GetMaterial(Index));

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
		for (int32 Index = 0; Index < ItemPart->GetNumMaterials(); ++Index)
			Copy->SetMaterial(Index, ItemPart->GetMaterial(Index));
		Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Copy->SetCastShadow(false);
		Copy->SetupAttachment(DisplayMesh);
		Copy->SetRelativeTransform(ToSource);
		Copy->RegisterComponent();
		DisplayParts.Add(Copy);
		Bounds += ItemPart->GetStaticMesh()->GetBoundingBox().TransformBy(ToSource);
	}

	// 아이템의 비율은 그대로 두고 가장 긴 변을 DisplaySize에 맞춥니다.
	// 메시 중심을 회전축에 두어 제자리에서 돌게 합니다.
	const FVector ItemScale = Source->GetRelativeScale3D();
	const float Longest = (Bounds.GetSize() * ItemScale.GetAbs()).GetMax();
	const FVector Scale = ItemScale * (Longest > KINDA_SMALL_NUMBER ? DisplaySize / Longest : 1.0f);
	DisplayMesh->SetRelativeScale3D(Scale);
	DisplayMesh->SetRelativeLocation(-Bounds.GetCenter() * Scale);
}

void AVendingMachineActor::RefreshSign()
{
	if (IsRunningDedicatedServer()) return;
	Sign->InitWidget();
	if (auto* Widget = Cast<UVendingSignWidget>(Sign->GetUserWidgetObject()))
	{
		Widget->SetPainted(CabinetModel != nullptr);
		const AItemBase* Item = GetItemDefaults();
		if (bBuysFromPlayers) Widget->SetLines(NSLOCTEXT("Shop", "SellSignName", "아이템 판매"), NSLOCTEXT("Shop", "SellSignPrice", "산 값 그대로"));
		else Widget->SetLines(Item ? Item->GetDisplayName() : FText::GetEmpty(),
			FText::Format(NSLOCTEXT("Shop", "SignPrice", "${0}"), FText::AsNumber(Price)));
	}
}

void AVendingMachineActor::RefreshColors()
{
	// 기본 도형 머티리얼의 Color 값을 바꿔 임시 캐비닛에 색을 입힙니다.
	// 슬롯에 남은 이전 머티리얼이 아니라 ShapeMaterial에서 매번 새로 만들고, 레벨에는 저장하지 않습니다.
	if (!ShapeMaterial) return;
	auto Paint = [this](UStaticMeshComponent* Part, const FLinearColor& Color)
	{
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(ShapeMaterial, this);
		Material->SetFlags(RF_Transient);
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		Part->SetMaterial(0, Material);
	};
	for (UStaticMeshComponent* Part : CabinetParts) Paint(Part, CabinetColor);
	Paint(WindowBack, WindowColor);
	// 모델 안에서는 녹슨 쇠처럼 어둡게, 임시 상자에서는 빛나는 하늘색으로 칠합니다.
	Paint(Pedestal, CabinetModel ? FLinearColor(0.06f, 0.065f, 0.06f) : FLinearColor(0.35f, 0.75f, 1.0f));
}

void AVendingMachineActor::RefreshCabinet()
{
	const bool bModel = CabinetModel != nullptr;
	for (UStaticMeshComponent* Part : CabinetParts)
	{
		Part->SetVisibility(!bModel);
		Part->SetCollisionEnabled(bModel ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	}
	WindowBack->SetVisibility(!bModel);
	WindowBack->SetCollisionEnabled(bModel ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	CabinetMesh->SetStaticMesh(CabinetModel);
	CabinetMesh->SetVisibility(bModel);
	Glass->SetVisibility(bModel && GlassMaterial);
	CabinetCollision->SetCollisionEnabled(bModel ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);

	if (!bModel)
	{
		// 임시 상자 캐비닛의 자리입니다.
		Pedestal->SetRelativeLocation(FVector(5, 0, 82));
		DisplayPivot->SetRelativeLocation(FVector(5, 0, 115));
		DisplayLight->SetRelativeLocation(FVector(10, 0, 95));
		Sign->SetRelativeLocation(FVector(40.5f, 0, 180));
		Sign->SetRelativeScale3D(FVector(0.5f));
		Sign->SetDrawSize(FVector2D(180, 76));
		return;
	}

	// 모델은 앞이 +Y라서 액터 앞(+X)으로 돌리고, 바닥이 액터 바닥에 닿게 올립니다.
	const FBox Bounds = CabinetModel->GetBoundingBox();
	CabinetMesh->SetRelativeRotation(FRotator(0, -90, 0));
	CabinetMesh->SetRelativeScale3D(FVector(CabinetModelScale));
	CabinetMesh->SetRelativeLocation(FVector(0, 0, -Bounds.Min.Z * CabinetModelScale));
	// 모델 크기 상자: 모델 X(폭)는 액터 Y, 모델 Y(깊이)는 액터 X가 됩니다.
	const FVector Size = Bounds.GetSize() * CabinetModelScale;
	const FVector Center = Bounds.GetCenter() * CabinetModelScale;
	CabinetCollision->SetBoxExtent(FVector(Size.Y, Size.X, Size.Z) * 0.5f);
	CabinetCollision->SetRelativeLocation(FVector(Center.Y, -Center.X, Size.Z * 0.5f));

	// 받침대는 진열창 안 바닥 가운데, 상품은 그 위에서 돕니다.
	const FVector Inside(WindowCenter.X - WindowSize.X * 0.5f, WindowCenter.Y, WindowCenter.Z - WindowSize.Z * 0.5f);
	Pedestal->SetRelativeLocation(Inside + FVector(0, 0, 2));
	DisplayPivot->SetRelativeLocation(Inside + FVector(0, 0, 4 + DisplaySize * 0.75f));
	DisplayLight->SetRelativeLocation(Inside + FVector(WindowSize.X * 0.25f, 0, 15));

	// 유리는 진열창 앞면을 살짝 안쪽에서 덮습니다.
	Glass->SetRelativeLocation(FVector(WindowCenter.X - 1.0f, WindowCenter.Y, WindowCenter.Z));
	Glass->SetRelativeScale3D(FVector(0.5f, WindowSize.Y, WindowSize.Z) / 100.0f);
	if (GlassMaterial) Glass->SetMaterial(0, GlassMaterial);

	// 이름과 가격은 위쪽 흰 판에 바로 쓰여 있는 것처럼 보이게 합니다.
	constexpr float SignScale = 0.25f;
	Sign->SetRelativeLocation(SignCenter);
	Sign->SetRelativeScale3D(FVector(SignScale));
	Sign->SetDrawSize(SignSize / SignScale);
}
