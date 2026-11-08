#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "ShopSettings.generated.h"

class AItemBase;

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
 *  Money and shop rules, under Project Settings > Game > Shop.
 *  Money is kept on each player's own computer; see UWalletSubsystem
 */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Shop"))
class GOGAMESO_API UShopSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	/** Constructor. Fills the default starting items */
	UShopSettings();

	/** Returns the settings */
	static const UShopSettings* Get() { return GetDefault<UShopSettings>(); }

	/** Money a player has the first time they play, or when their save is missing or broken */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Money", meta = (ClampMin = 0))
	int32 StartingMoney = 1000;

	/** Money given to every player who escaped when the round is won */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Money", meta = (ClampMin = 0))
	int32 VictoryReward = 1000;

	/**
	 *  Items the whole team gets once at the start of every round, laid on the floor in front of the start.
	 *  Carrying these out does not add them to anyone's bought items
	 */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Starting Items")
	TArray<FShopItemCount> TeamStartingItems;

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
};
