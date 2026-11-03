#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VendingSignWidget.generated.h"

class UTextBlock;

/** Sign above a vending machine that shows the item's name and price */
UCLASS()
class GOGAMESO_API UVendingSignWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Sets the item name and price shown on the sign */
	void SetItem(const FText& InItemName, int32 InPrice);

protected:

	/** Builds the framed name and price */
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** Applies the stored name and price to the labels */
	void ApplyItem();

	/** Item name label */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameLabel;

	/** Price label */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PriceLabel;

	/** Name to show, kept until the labels are built */
	FText ItemName;

	/** Price to show, kept until the labels are built */
	int32 Price = 0;
};
