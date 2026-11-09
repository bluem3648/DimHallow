#include "Interaction/VendingMachineActor.h"
#include "Interaction/VendingSignWidget.h"
#include "Items/ItemBase.h"
#include "Shop/PlayerWallet.h"
#include "gogamesoCharacter.h"
#include "gogamesoPlayerState.h"
#include "gogameso.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AVendingMachineActor::AVendingMachineActor()
{
	PrimaryActorTick.bCanEverTick = true;

	// 클라이언트가 구매 요청 RPC에 이 액터를 넘길 수 있도록 복제합니다. 바뀌는 상태는 없습니다.
	bReplicates = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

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

	Sign = CreateDefaultSubobject<UWidgetComponent>(TEXT("Sign"));
	Sign->SetupAttachment(Root);
	Sign->SetWidgetSpace(EWidgetSpace::World);
	Sign->SetWidgetClass(UVendingSignWidget::StaticClass());
	Sign->SetDrawSize(FVector2D(180, 76));
	Sign->SetRelativeLocation(FVector(40.5f, 0, 180));
	Sign->SetRelativeScale3D(FVector(0.5f));
	Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AVendingMachineActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshColors();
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
	if (DisplayMesh->GetStaticMesh()) DisplayPivot->AddLocalRotation(FRotator(0, DisplaySpinSpeed * DeltaSeconds, 0));
}

FText AVendingMachineActor::GetInteractionText_Implementation() const
{
	const AItemBase* Item = GetItemDefaults();
	if (!Item) return FText::GetEmpty();

	// 안내 문구는 화면을 보는 로컬 플레이어가 자기 PC에 가진 돈으로 판단합니다.
	const UPlayerWallet* Wallet = UWalletSubsystem::FindWallet(this);
	if (Wallet && !Wallet->CanAfford(Price))
		return FText::Format(NSLOCTEXT("Shop", "CannotAffordPrompt", "{0} 구매 (${1}) - 돈이 부족합니다"),
			Item->GetDisplayName(), FText::AsNumber(Price));
	return FText::Format(NSLOCTEXT("Shop", "BuyPrompt", "{0} 구매 (${1})"), Item->GetDisplayName(), FText::AsNumber(Price));
}

bool AVendingMachineActor::TryPayLocally() const
{
	UPlayerWallet* Wallet = UWalletSubsystem::FindWallet(this);
	if (!ItemClass || !Wallet || !Wallet->TrySpend(Price))
	{
		UE_LOG(Loggogameso, Log, TEXT("[Shop] Not bought: not enough money / Price: %d / Money: %d"), Price, Wallet ? Wallet->GetMoney() : 0);
		return false;
	}
	UE_LOG(Loggogameso, Log, TEXT("[Shop] Paid %d for %s / Money left: %d"), Price, *GetNameSafe(ItemClass), Wallet->GetMoney());
	return true;
}

void AVendingMachineActor::RefundLocally() const
{
	if (UPlayerWallet* Wallet = UWalletSubsystem::FindWallet(this))
	{
		Wallet->Add(Price);
		UE_LOG(Loggogameso, Log, TEXT("[Shop] Purchase turned down by the server. Refunded %d / Money: %d"), Price, Wallet->GetMoney());
	}
}

bool AVendingMachineActor::TryPurchase(AgogamesoCharacter* Buyer)
{
	if (!HasAuthority() || !IsValid(Buyer) || !ItemClass) return false;
	// 돈은 구매자가 자기 PC에서 이미 냈습니다. 서버는 구매 목록에만 추가하고, 아이템은 다음 판 시작 때 줍니다.
	AgogamesoPlayerState* State = Buyer->GetPlayerState<AgogamesoPlayerState>();
	if (!State) return false;
	State->AddPurchase(ItemClass);
	UE_LOG(Loggogameso, Log, TEXT("[Shop][Server] Bought: %s by %s / Owned now: %d"),
		*GetNameSafe(ItemClass), *State->GetPlayerName(), State->GetPurchaseCount(ItemClass));
	return true;
}

const AItemBase* AVendingMachineActor::GetItemDefaults() const
{
	return ItemClass ? GetDefault<AItemBase>(ItemClass) : nullptr;
}

void AVendingMachineActor::RefreshDisplay()
{
	const AItemBase* Item = GetItemDefaults();
	const UStaticMeshComponent* Source = Item ? Item->GetItemMesh() : nullptr;
	UStaticMesh* Mesh = Source ? Source->GetStaticMesh() : nullptr;
	DisplayMesh->SetStaticMesh(Mesh);
	DisplayMesh->EmptyOverrideMaterials();
	if (!Mesh) return;
	for (int32 Index = 0; Index < Source->GetNumMaterials(); ++Index)
		DisplayMesh->SetMaterial(Index, Source->GetMaterial(Index));

	// 아이템의 비율은 그대로 두고 가장 긴 변을 DisplaySize에 맞춥니다.
	// 메시 중심을 회전축에 두어 제자리에서 돌게 합니다.
	const FVector ItemScale = Source->GetRelativeScale3D();
	const FBox Bounds = Mesh->GetBoundingBox();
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
		const AItemBase* Item = GetItemDefaults();
		Widget->SetLines(Item ? Item->GetDisplayName() : FText::GetEmpty(),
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
	Paint(Pedestal, FLinearColor(0.35f, 0.75f, 1.0f));
}
