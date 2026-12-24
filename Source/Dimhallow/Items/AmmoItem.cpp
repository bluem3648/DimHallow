#include "Items/AmmoItem.h"
#include "Inventory/InventoryComponent.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"

AAmmoItem::AAmmoItem()
{
	// 바닥에서 물리로 움직일 때의 무게(샷건탄 한 줌)
	ItemMassKg = 0.4f;
	InteractionText = NSLOCTEXT("Item", "PickupAmmo", "샷건탄 줍기");
	DisplayName = NSLOCTEXT("Item", "Ammo", "샷건탄");
}

FText AAmmoItem::GetSlotLabel() const
{
	return FText::Format(NSLOCTEXT("Item", "AmmoLabel", "{0} ({1})"), DisplayName, FText::AsNumber(ShellCount));
}

FText AAmmoItem::GetInteractionText_Implementation() const
{
	return FText::Format(NSLOCTEXT("Item", "PickupAmmoCount", "{0} ({1}발) 줍기"), DisplayName, FText::AsNumber(ShellCount));
}

void AAmmoItem::AddShells(int32 Count)
{
	if (!HasAuthority() || Count <= 0) return;
	ShellCount += Count;
	OnRep_ShellCount();
	ForceNetUpdate();
}

void AAmmoItem::SetShellCount(int32 Count)
{
	if (!HasAuthority()) return;
	ShellCount = FMath::Max(1, Count);
	OnRep_ShellCount();
	ForceNetUpdate();
}

void AAmmoItem::OnRep_ShellCount()
{
	// 들고 있는 사람의 슬롯 글자(샷건탄 (N))를 다시 그립니다
	if (const APawn* Pawn = GetHolder())
		if (UInventoryComponent* Inventory = Pawn->FindComponentByClass<UInventoryComponent>())
			Inventory->OnInventoryChanged.Broadcast();
}

void AAmmoItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AAmmoItem, ShellCount);
}
