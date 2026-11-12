#include "Items/MapItem.h"
#include "Map/FieldMapWidget.h"
#include "gogamesoCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AMapItem::AMapItem()
{
	// 서버에서 들고 있던 사람이 쓰러지거나 탈출하면 지도를 접습니다.
	PrimaryActorTick.bCanEverTick = true;

	InteractionText = NSLOCTEXT("Item", "PickupMap", "지도 줍기");
	DisplayName = NSLOCTEXT("Item", "Map", "지도");
	MapWidgetClass = UFieldMapWidget::StaticClass();

	// 바닥과 손에는 접힌 종이 한 장으로 보입니다. 전용 모델이 생기면 블루프린트에서 바꿉니다.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (Plane.Succeeded()) ItemMesh->SetStaticMesh(Plane.Object);
	ItemMesh->SetRelativeScale3D(FVector(0.24f, 0.2f, 1.0f));
	HeldOffset = FTransform(FRotator(0.0f, 0.0f, 70.0f), FVector(30.0f, 14.0f, -12.0f));
}

void AMapItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AMapItem, bOpen);
}

FText AMapItem::GetSlotLabel() const
{
	return bOpen ? FText::Format(NSLOCTEXT("Item", "MapOpenLabel", "{0} (펼침)"), DisplayName) : DisplayName;
}

void AMapItem::StartUse()
{
	bOpen = !bOpen;
	UpdateSheet();
	ForceNetUpdate();
	PlayItemSound(PickupSound);
}

void AMapItem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || !bOpen) return;
	const AgogamesoCharacter* Character = Cast<AgogamesoCharacter>(Holder);
	if (!Character || Character->IsOutOfPlay())
	{
		bOpen = false;
		UpdateSheet();
		ForceNetUpdate();
	}
}

void AMapItem::ApplyHeldState()
{
	Super::ApplyHeldState();

	// 손에서 내려가거나 바닥에 놓이면 지도를 접습니다.
	if (HasAuthority() && bOpen && (!Holder || !bEquipped))
	{
		bOpen = false;
		ForceNetUpdate();
	}
	UpdateSheet();
}

void AMapItem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (MapWidget) MapWidget->RemoveFromParent();
	MapWidget = nullptr;
	Super::EndPlay(EndPlayReason);
}

void AMapItem::OnRep_Open()
{
	UpdateSheet();
}

void AMapItem::UpdateSheet()
{
	// 지도 화면은 들고 있는 사람의 화면에만 뜹니다. 다른 사람에게는 손에 든 지도가 보입니다.
	APlayerController* PC = Holder ? Cast<APlayerController>(Holder->GetController()) : nullptr;
	const bool bShow = bOpen && bEquipped && PC && PC->IsLocalController();
	if (!bShow)
	{
		if (MapWidget) MapWidget->RemoveFromParent();
		return;
	}
	if (!MapWidget && MapWidgetClass) MapWidget = CreateWidget<UFieldMapWidget>(PC, MapWidgetClass);
	if (!MapWidget) return;
	// 화면 입력은 막지 않아서, 보는 동안에도 좌클릭으로 접고 천천히 걸을 수 있습니다.
	MapWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (!MapWidget->IsInViewport()) MapWidget->AddToPlayerScreen(MapWidgetZOrder);
}
