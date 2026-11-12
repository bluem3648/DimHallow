#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ShopStatusWidget.generated.h"

class UBorder;
class UTextBlock;
class APlayerController;

/** One kind of bought item, with how many the local player and the whole team (local player included) bought. */
struct FShopStatusLine
{
	/** Item name shown to players */
	FText Name;

	/** Item kind, for selling one back */
	TSubclassOf<class AItemBase> ItemClass;

	/** Bought by the local player */
	int32 Mine = 0;

	/** Bought by everyone in the room */
	int32 Team = 0;
};

/**
 *  Thin lobby band across the top of the screen while the TAB menu is closed.
 *  Shows the room title, the player count, the local player's own money, what they bought and how many items the team bought.
 *  The TAB menu (ULobbyMenuWidget) opens the same band downward with the full purchase table, voice sliders and buttons
 */
UCLASS()
class GOGAMESO_API UShopStatusWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/**
	 *  Counts purchases per item kind, in the order kinds were first bought, for the player of Owner and the whole team.
	 *  @return the local player's money
	 */
	static int32 GatherPurchases(const APlayerController* Owner, TArray<FShopStatusLine>& OutLines);

protected:

	/** Builds the band in code */
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** Refreshes the text when the money, the bought items or the room change */
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

	/** Corner marks and the scratched title underline */
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

	/** The band's panel */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> Band;

	/** "대기실" in a room, "로비" outside one */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleLabel;

	/** English caption beside the title */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CaptionLabel;

	/** "팀원 2 / 4" */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CountLabel;

	/** The local player's money */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MoneyLabel;

	/** The local player's purchases on one line, cut with "…" when too long */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ItemsLabel;

	/** Number of items the whole team bought */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TeamLabel;

	/** Last text shown, to avoid setting the same text every frame */
	FString LastText;
};
