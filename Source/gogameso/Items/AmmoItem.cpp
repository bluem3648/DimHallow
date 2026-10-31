#include "Items/AmmoItem.h"

AAmmoItem::AAmmoItem()
{
	InteractionText = NSLOCTEXT("Item", "PickupAmmo", "샷건탄 줍기");
	DisplayName = NSLOCTEXT("Item", "Ammo", "샷건탄");
}

FText AAmmoItem::GetSlotLabel() const
{
	return FText::Format(NSLOCTEXT("Item", "AmmoLabel", "{0} ({1})"), DisplayName, FText::AsNumber(ShellCount));
}
