#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ShopStatusWidget.generated.h"

class UTextBlock;

/**
 *  Temporary lobby panel at the top center of the screen.
 *  Shows the local player's own money, the items they bought, such as "구급상자 ×2", and what the whole team bought
 */
UCLASS()
class GOGAMESO_API UShopStatusWidget : public UUserWidget
{
	GENERATED_BODY()

protected:

	/** Builds the panel in code */
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** Refreshes the text when the money or the bought items change */
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

	/** The local player's money */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MoneyLabel;

	/** One line per bought item kind */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ItemsLabel;

	/** Last text shown, to avoid setting the same text every frame */
	FString LastText;
};
