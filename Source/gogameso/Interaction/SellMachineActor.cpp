#include "Interaction/SellMachineActor.h"
#include "Interaction/VendingSignWidget.h"
#include "Inventory/InventoryComponent.h"
#include "Items/ValuableItem.h"
#include "gogamesoCharacter.h"
#include "Match/RoundState.h"
#include "gogameso.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

ASellMachineActor::ASellMachineActor()
{
	PrimaryActorTick.bCanEverTick = false;

	// 클라이언트가 판매 요청 RPC에 이 액터를 넘길 수 있도록 복제합니다. 바뀌는 상태는 없습니다.
	bReplicates = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultSell(TEXT("/Game/Audio/Interaction/Shop_Sell.Shop_Sell"));
	if (DefaultSell.Succeeded()) SellSound = DefaultSell.Object;

	// 호퍼 모델은 앞면이 -Y라서, 액터 앞면(+X)을 보도록 90도 돌려 놓습니다. 폭 126, 깊이 157, 테두리 높이 120cm입니다.
	Hopper = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hopper"));
	Hopper->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HopperMesh(TEXT("/Game/MapGen/Props/Meshes/SM_Prop_SellHopper.SM_Prop_SellHopper"));
	if (HopperMesh.Succeeded()) Hopper->SetStaticMesh(HopperMesh.Object);
	Hopper->SetRelativeRotation(FRotator(0, 90, 0));
	Hopper->SetCollisionProfileName(TEXT("BlockAll"));

	Sign = CreateDefaultSubobject<UWidgetComponent>(TEXT("Sign"));
	Sign->SetupAttachment(Root);
	Sign->SetWidgetSpace(EWidgetSpace::World);
	Sign->SetWidgetClass(UVendingSignWidget::StaticClass());
	Sign->SetDrawSize(FVector2D(180, 76));
	// 앞면 노란 표지판 자리, 테두리 바로 아래
	Sign->SetRelativeLocation(FVector(66.0f, 0, 98));
	Sign->SetRelativeScale3D(FVector(0.35f));
	Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ASellMachineActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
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
	if (!Item) return NSLOCTEXT("Shop", "NothingToSell", "판매할 상품(동전·토템)을 손에 드세요");
	return FText::Format(NSLOCTEXT("Shop", "SellPrompt", "{0} 판매\n클리어 시 생존자 전원 +${1}"), Item->GetDisplayName(), FText::AsNumber(Item->GetPrice()));
}

bool ASellMachineActor::TrySell(AgogamesoCharacter* Seller)
{
	if (!HasAuthority() || !IsValid(Seller)) return false;
	AValuableItem* Item = GetSellableItem(Seller);
	if (!Item)
	{
		UE_LOG(Loggogameso, Log, TEXT("[Shop][Server] Sell rejected: nothing sellable in hand / Seller: %s"), *GetNameSafe(Seller));
		return false;
	}
	// 판매 대금은 이번 판 정산에 들어가므로 판이 진행 중일 때만 받습니다.
	ARoundState* Round = ARoundState::Find(GetWorld());
	if (!Round || Round->Outcome != ERoundOutcome::Playing)
	{
		UE_LOG(Loggogameso, Log, TEXT("[Shop][Server] Sell rejected: no round in play / Seller: %s"), *GetNameSafe(Seller));
		return false;
	}

	// 인벤토리에서 먼저 빼고 나서 판매 수익에 더합니다. 빼지 못하면 아무것도 바뀌지 않습니다.
	if (!Seller->GetInventory()->RemoveItem(Item)) return false;
	const int32 Price = Item->GetPrice();
	const FString ItemName = GetNameSafe(Item->GetClass());
	Item->Destroy();
	Round->AddSoldValue(Price);
	MulticastPlaySellSound();
	UE_LOG(Loggogameso, Log, TEXT("[Shop][Server] Bought from player: %s / Price: %d / Round takings: %d"), *ItemName, Price, Round->SoldValue);
	return true;
}

void ASellMachineActor::MulticastPlaySellSound_Implementation()
{
	if (SellSound && GetNetMode() != NM_DedicatedServer) UGameplayStatics::PlaySoundAtLocation(this, SellSound, GetActorLocation());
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
