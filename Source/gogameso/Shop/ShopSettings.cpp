#include "Shop/ShopSettings.h"
#include "Items/ItemBase.h"

UShopSettings::UShopSettings()
{
	CategoryName = TEXT("Game");

	// 시작 모듈이 없는 맵의 팀 기본 세트: 샷건(장전 2발, 예비 탄은 플레이어마다 10발), 손전등, 오르골.
	// 생성 맵에서는 맵 생성기의 StartingItems가 기본 세트입니다(FShopRules::GetTeamStartingItems(World)).
	auto Add = [this](const TCHAR* Path)
	{
		FShopItemCount Entry;
		Entry.ItemClass = TSoftClassPtr<AItemBase>(FSoftObjectPath(Path));
		Entry.Count = 1;
		TeamStartingItems.Add(Entry);
	};
	Add(TEXT("/Game/Items/BP_Item_Shotgun.BP_Item_Shotgun_C"));
	Add(TEXT("/Game/Items/BP_Item_Flashlight.BP_Item_Flashlight_C"));
	Add(TEXT("/Game/Items/BP_Item_MusicBox.BP_Item_MusicBox_C"));
	AmmoItemClass = TSoftClassPtr<AItemBase>(FSoftObjectPath(TEXT("/Game/Items/BP_Item_Ammo.BP_Item_Ammo_C")));
}
