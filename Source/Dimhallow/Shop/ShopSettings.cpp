#include "Shop/ShopSettings.h"
#include "Match/SubMission.h"
#include "Match/RepairGeneratorsMission.h"
#include "Match/DumpWasteMission.h"
#include "Match/RitualMission.h"
#include "Match/RetrievePhonographMission.h"
#include "Items/ItemBase.h"

UShopSettings::UShopSettings()
{
	CategoryName = TEXT("Game");
	SellPriceTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Shop/DT_ItemSellPrice.DT_ItemSellPrice")));

	// 의뢰는 모듈 기능을 늘리면서 더 추가합니다. 판매 의뢰는 기능 확인용 임시 의뢰입니다
	SubMissions.Add(URepairGeneratorsMission::StaticClass());
	SubMissions.Add(USellValuablesMission::StaticClass());
	SubMissions.Add(UDumpWasteEasyMission::StaticClass());
	SubMissions.Add(UDumpWasteNormalMission::StaticClass());
	SubMissions.Add(UDumpWasteHardMission::StaticClass());
	SubMissions.Add(URitualMission::StaticClass());
	SubMissions.Add(URetrievePhonographMission::StaticClass());

	// 판마다 기본으로 주는 것은 사람마다 손전등 하나뿐입니다(12/15 회의). 팀 공용 기본 세트는 비워 둡니다.
	// 생성 맵에서는 맵 생성기의 StartingItems가 팀 공용 세트입니다(FShopRules::GetTeamStartingItems(World)).
	FShopItemCount Flashlight;
	Flashlight.ItemClass = TSoftClassPtr<AItemBase>(FSoftObjectPath(TEXT("/Game/Items/BP_Item_Flashlight.BP_Item_Flashlight_C")));
	Flashlight.Count = 1;
	PlayerStartingItems.Add(Flashlight);
	AmmoItemClass = TSoftClassPtr<AItemBase>(FSoftObjectPath(TEXT("/Game/Items/BP_Item_Ammo.BP_Item_Ammo_C")));

	// 쉘터 창구가 뽑아 쓰는 표입니다. 같은 물건이라도 가격이 다르면 다른 행이고, 창구는 그중 여섯 개를
	// 뽑아 차립니다. 싼 행의 가중치를 높여 두어, 비싼 쪽은 어쩌다 한 번 걸리는 바가지가 됩니다.
	// 수치는 첫 안이고, Project Settings > Game > Shop에서 판을 돌려 보며 고칠 것입니다.
	auto Stock = [this](const TCHAR* Path, int32 Price, float Weight)
	{
		FShopStockEntry& Entry = ShelterStock.AddDefaulted_GetRef();
		Entry.ItemClass = TSoftClassPtr<AItemBase>(FSoftObjectPath(Path));
		Entry.Price = Price;
		Entry.Weight = Weight;
	};
	// 발전기 배터리는 팔지 않습니다(2026-12-20). 발전기 의뢰에서 리프트가 실어 보내 주는 것으로만 얻습니다.
	Stock(TEXT("/Game/Items/BP_Item_Ammo.BP_Item_Ammo_C"), 40, 2.0f);
	Stock(TEXT("/Game/Items/BP_Item_Ammo.BP_Item_Ammo_C"), 75, 1.0f);
	Stock(TEXT("/Game/Items/BP_Item_Medkit.BP_Item_Medkit_C"), 120, 1.5f);
	Stock(TEXT("/Game/Items/BP_Item_Medkit.BP_Item_Medkit_C"), 210, 1.0f);
	Stock(TEXT("/Script/Dimhallow.BandageItem"), 50, 1.5f);
	Stock(TEXT("/Script/Dimhallow.BandageItem"), 90, 1.0f);
	Stock(TEXT("/Script/Dimhallow.SedativeItem"), 70, 1.5f);
	Stock(TEXT("/Script/Dimhallow.SedativeItem"), 130, 1.0f);
	Stock(TEXT("/Game/Items/BP_Item_Flare.BP_Item_Flare_C"), 60, 1.5f);
	Stock(TEXT("/Game/Items/BP_Item_Flare.BP_Item_Flare_C"), 110, 1.0f);
	Stock(TEXT("/Game/Items/BP_Item_Flashlight.BP_Item_Flashlight_C"), 150, 1.0f);
	Stock(TEXT("/Game/Items/BP_Item_Radio.BP_Item_Radio_C"), 180, 0.8f);
	Stock(TEXT("/Game/Items/BP_Item_MusicBox.BP_Item_MusicBox_C"), 250, 0.7f);
	Stock(TEXT("/Game/Items/BP_Item_Shotgun.BP_Item_Shotgun_C"), 400, 0.5f);
	Stock(TEXT("/Script/Dimhallow.CrowbarItem"), 180, 1.0f);
	Stock(TEXT("/Script/Dimhallow.CrowbarItem"), 280, 0.6f);
}
