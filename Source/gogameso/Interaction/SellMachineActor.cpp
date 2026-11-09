#include "Interaction/SellMachineActor.h"
#include "Interaction/VendingSignWidget.h"
#include "Inventory/InventoryComponent.h"
#include "Items/ValuableItem.h"
#include "gogamesoCharacter.h"
#include "gogamesoPlayerState.h"
#include "gogameso.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ASellMachineActor::ASellMachineActor()
{
	PrimaryActorTick.bCanEverTick = false;

	// 클라이언트가 판매 요청 RPC에 이 액터를 넘길 수 있도록 복제합니다. 바뀌는 상태는 없습니다.
	bReplicates = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	ShapeMaterial = BasicShapeMaterial.Object;

	// 기본 도형 하나의 크기는 100cm입니다. 폭 100, 깊이 80, 높이 200cm 캐비닛 앞면(+X)에 투입구가 있습니다.
	UStaticMesh* CubeMesh = Cube.Object;
	auto MakeBox = [this, CubeMesh](const TCHAR* Name, const FVector& Center, const FVector& Size)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Root);
		if (CubeMesh) Part->SetStaticMesh(CubeMesh);
		if (ShapeMaterial) Part->SetMaterial(0, ShapeMaterial);
		Part->SetRelativeLocation(Center);
		Part->SetRelativeScale3D(Size / 100.0f);
		Part->SetCollisionProfileName(TEXT("BlockAll"));
		return Part;
	};
	Cabinet = MakeBox(TEXT("Cabinet"), FVector(0, 0, 100), FVector(80, 100, 200));
	SlotPanel = MakeBox(TEXT("SlotPanel"), FVector(41, 0, 110), FVector(2, 60, 40));

	Sign = CreateDefaultSubobject<UWidgetComponent>(TEXT("Sign"));
	Sign->SetupAttachment(Root);
	Sign->SetWidgetSpace(EWidgetSpace::World);
	Sign->SetWidgetClass(UVendingSignWidget::StaticClass());
	Sign->SetDrawSize(FVector2D(180, 76));
	Sign->SetRelativeLocation(FVector(40.5f, 0, 170));
	Sign->SetRelativeScale3D(FVector(0.5f));
	Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ASellMachineActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshColors();
	RefreshSign();
}

void ASellMachineActor::BeginPlay()
{
	Super::BeginPlay();
	RefreshSign();
}

FText ASellMachineActor::GetInteractionText_Implementation() const
{
	// 안내 문구는 화면을 보는 로컬 플레이어가 손에 든 아이템으로 정합니다.
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const AValuableItem* Item = GetSellableItem(PC ? Cast<AgogamesoCharacter>(PC->GetPawn()) : nullptr);
	if (!Item) return NSLOCTEXT("Shop", "NothingToSell", "판매할 상품을 손에 드세요");
	return FText::Format(NSLOCTEXT("Shop", "SellPrompt", "{0} 판매\n+${1}"), Item->GetDisplayName(), FText::AsNumber(Item->GetPrice()));
}

bool ASellMachineActor::TrySell(AgogamesoCharacter* Seller)
{
	if (!HasAuthority() || !IsValid(Seller)) return false;
	AgogamesoPlayerState* State = Seller->GetPlayerState<AgogamesoPlayerState>();
	AValuableItem* Item = GetSellableItem(Seller);
	if (!State || !Item)
	{
		UE_LOG(Loggogameso, Log, TEXT("[Shop][Server] Sell rejected: nothing sellable in hand / Seller: %s"), *GetNameSafe(Seller));
		return false;
	}

	// 인벤토리에서 먼저 빼고 나서 돈을 줍니다. 빼지 못하면 아무것도 바뀌지 않습니다.
	if (!Seller->GetInventory()->RemoveItem(Item)) return false;
	const int32 Price = Item->GetPrice();
	const FString ItemName = GetNameSafe(Item->GetClass());
	Item->Destroy();
	// 돈은 판매한 플레이어의 PC에 저장되므로 금액만 그 PC로 보냅니다.
	State->GiveMoneyOnServer(Price);
	UE_LOG(Loggogameso, Log, TEXT("[Shop][Server] Bought from player: %s / Price: %d"), *ItemName, Price);
	return true;
}

AValuableItem* ASellMachineActor::GetSellableItem(const AgogamesoCharacter* Character)
{
	const UInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;
	return Inventory ? Cast<AValuableItem>(Inventory->GetEquippedItem()) : nullptr;
}

void ASellMachineActor::RefreshSign()
{
	if (IsRunningDedicatedServer()) return;
	Sign->InitWidget();
	if (auto* Widget = Cast<UVendingSignWidget>(Sign->GetUserWidgetObject()))
		Widget->SetLines(NSLOCTEXT("Shop", "SellSignTitle", "상품 매입"), NSLOCTEXT("Shop", "SellSignSubtitle", "손에 든 상품 판매"));
}

void ASellMachineActor::RefreshColors()
{
	// 기본 도형 머티리얼의 Color 값을 바꿔 임시 캐비닛에 색을 입힙니다. 레벨에는 저장하지 않습니다.
	if (!ShapeMaterial) return;
	auto Paint = [this](UStaticMeshComponent* Part, const FLinearColor& Color)
	{
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(ShapeMaterial, this);
		Material->SetFlags(RF_Transient);
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		Part->SetMaterial(0, Material);
	};
	Paint(Cabinet, CabinetColor);
	Paint(SlotPanel, SlotColor);
}
