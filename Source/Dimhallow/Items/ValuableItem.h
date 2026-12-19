#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "ValuableItem.generated.h"

/**
 *  Base for valuables such as totems and coins. They can be picked up and dropped like any other item,
 *  but clicking does nothing. Each valuable is worth a price, paid out when it is carried out of the map.
 *  Make a Blueprint child per valuable and set its name, mesh and price there
 */
UCLASS(Abstract)
class DIMHALLOW_API AValuableItem : public AItemBase
{
	GENERATED_BODY()

protected:

	/** Money this valuable is worth when the sell price table (Project Settings > Game > Shop) has no row for it. Replicated, since some valuables (monster remains) get theirs when they are made */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadOnly, Category="Item|Valuable", meta = (ClampMin = 0))
	int32 Price = 100;

public:

	/** Constructor */
	AValuableItem();

	/** Replicates the price */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Returns the money this valuable is worth */
	UFUNCTION(BlueprintPure, Category="Item|Valuable")
	int32 GetPrice() const { return Price; }
};
