#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Engine/DeveloperSettings.h"
#include "ShopSettings.generated.h"

class AItemBase;

/**
 *  One row of the sell price table: what the start lift pays for an item kind.
 *  A row for a parent class covers every child that has no row of its own. Price 0 means the lift won't buy it
 */
USTRUCT(BlueprintType)
struct FItemSellPriceRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Item kind this row prices */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Selling")
	TSoftClassPtr<AItemBase> ItemClass;

	/** Money one of the item brings. A stack, such as shells, is worth this times how many there are. 0 is never sold */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Selling", meta = (ClampMin = 0))
	int32 Price = 0;

	/** Free note for whoever edits the sheet, such as the item's name */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Selling")
	FString Note;
};

/** An item kind and how many of it */
USTRUCT(BlueprintType)
struct FShopItemCount
{
	GENERATED_BODY()

	/** Item kind */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop")
	TSoftClassPtr<AItemBase> ItemClass;

	/** How many of the item */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop", meta = (ClampMin = 0))
	int32 Count = 1;
};

/**
 *  One thing the shelter shop may have on its counter, at one price. The same item may appear on several
 *  rows with different prices, and each row is its own offer: a cheap battery and a dear one are two rows,
 *  and the counter may end up showing either, or both. MaxSameItemPerBooth is what keeps one kind of item
 *  from filling the counter, whichever rows it came from
 */
USTRUCT(BlueprintType)
struct FShopStockEntry
{
	GENERATED_BODY()

	/** Item kind this row offers. A row with no item is skipped */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop")
	TSoftClassPtr<AItemBase> ItemClass;

	/** What this row costs. The same item at another price belongs on its own row */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop", meta = (ClampMin = 0))
	int32 Price = 50;

	/** How likely this row is against the others. 2 comes up twice as often as 1, 0 never */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop", meta = (ClampMin = 0))
	float Weight = 1.0f;

	/** How many spots on one counter this row may take. Rows are usually once, so a price is not repeated */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop", meta = (ClampMin = 1))
	int32 MaxCount = 1;
};

/**
 *  Money and shop rules, under Project Settings > Game > Shop.
 *  Money is shared by the whole room and saved on the host's computer; see ARoomBank
 */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Shop"))
class DIMHALLOW_API UShopSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	/** Constructor. Fills the default starting items */
	UShopSettings();

	/** Returns the settings */
	static const UShopSettings* Get() { return GetDefault<UShopSettings>(); }

	/** Money a new room starts with */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Money", meta = (ClampMin = 0))
	int32 StartingMoney = 500;

	/** Money the room gets once for winning a round */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Money", meta = (ClampMin = 0))
	int32 VictoryRewardBase = 100;

	/** Money the room gets on top of VictoryRewardBase for each player who escaped alive from a won round */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Money", meta = (ClampMin = 0))
	int32 VictoryRewardPerEscaped = 50;

	/** First quota: money the team must earn over QuotaRounds rounds. Only rounds the team escapes from count towards it */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Quota", meta = (ClampMin = 0))
	int32 FirstQuota = 1000;

	/** Least the quota grows each time the team fills one. The amount is picked at random between this and QuotaIncreaseMax, in tens */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Quota", meta = (ClampMin = 0))
	int32 QuotaIncreaseMin = 250;

	/** Most the quota grows each time the team fills one */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Quota", meta = (ClampMin = 0))
	int32 QuotaIncreaseMax = 400;

	/** Rounds the team has to fill a quota, lost ones included. If it isn't filled by then the room starts over from the beginning */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Quota", meta = (ClampMin = 1))
	int32 QuotaRounds = 3;

	/** Part of the quota the team must earn within a round before the keycard dispenser prints the escape keycard */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Quota", meta = (ClampMin = 0.01, ClampMax = 1))
	float KeycardShare = 0.2f;

	/** Commissions (sub-missions) a round may offer. Add a new USubMission class here to put it in the game */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Sub Missions")
	TArray<TSoftClassPtr<class USubMission>> SubMissions;

	/** Commissions offered at random on the shelter's terminal each round (fewer when the list is shorter). The team takes one at a time */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Sub Missions", meta = (ClampMin = 0))
	int32 SubMissionOffers = 5;

	/**
	 *  Items the whole team gets once at the start of every round, laid on the floor in front of the start.
	 *  Carrying these out does not add them to anyone's bought items
	 */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Starting Items")
	TArray<FShopItemCount> TeamStartingItems;

	/**
	 *  Items each player gets straight into their own inventory once at the start of every round, such as a flashlight each.
	 *  Laid in front of the player when the inventory is full. Carrying these out does not add them to anyone's bought items
	 */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Starting Items")
	TArray<FShopItemCount> PlayerStartingItems;

	/** Shell item kind. Spare shells left over the starting amount on escape are kept as this item */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Starting Items")
	TSoftClassPtr<AItemBase> AmmoItemClass;

	/** How far in front of a player's start the items are laid out */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Starting Items", meta = (ClampMin = 0, Units = "cm"))
	float ItemLayoutDistance = 150.0f;

	/** Gap between the laid out items, side to side and row to row */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Starting Items", meta = (ClampMin = 10, Units = "cm"))
	float ItemLayoutSpacing = 55.0f;

	/** Items in one row before a new row starts further out */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Starting Items", meta = (ClampMin = 1))
	int32 ItemsPerRow = 5;

	/**
	 *  Everything the shelter shop may offer. Each shelter fills its six spots from this table on its own,
	 *  so the three shelters on a map rarely carry the same goods. Leave it empty and every shop keeps
	 *  whatever was laid out by hand in its level instead
	 */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Shelter Shop")
	TArray<FShopStockEntry> ShelterStock;

	/**
	 *  How many spots on one counter may hold the same kind of item, counting every price it is offered at.
	 *  This is what stops a shop from being six batteries; it says nothing about the other shelters
	 */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Shelter Shop", meta = (ClampMin = 1))
	int32 MaxSameItemPerBooth = 2;

	/**
	 *  What the start lift pays for each item kind (rows of FItemSellPriceRow). Its source sheet is
	 *  SourceArt/Shop/ItemSellPrice.csv: edit it and reimport the table, or edit the table in the editor
	 */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Selling", meta = (RequiredAssetDataTags = "RowStructure=/Script/Dimhallow.ItemSellPriceRow"))
	TSoftObjectPtr<UDataTable> SellPriceTable;

	/** What the lift pays for an item kind missing from the table. Valuables missing from it keep their own price */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Selling", meta = (ClampMin = 0))
	int32 UnlistedSellPrice = 10;
};
