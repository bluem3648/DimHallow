#include "Items/ValuableItem.h"
#include "Net/UnrealNetwork.h"

AValuableItem::AValuableItem()
{
	// 이름과 외형은 블루프린트 자식에서 정합니다.
	InteractionText = NSLOCTEXT("Item", "PickupValuable", "상품 줍기");
	DisplayName = NSLOCTEXT("Item", "Valuable", "상품");
}

void AValuableItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AValuableItem, Price);
}
