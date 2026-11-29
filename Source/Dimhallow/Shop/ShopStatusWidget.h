#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ShopStatusWidget.generated.h"

class UBorder;
class UTextBlock;
class APlayerController;

/** One kind of item the team bought, with how many. */
struct FShopStatusLine
{
	/** Item name shown to players */
	FText Name;

	/** Item kind, for selling one back */
	TSubclassOf<class AItemBase> ItemClass;

	/** How many the team has */
	int32 Count = 0;
};

/**
 *  Thin lobby band across the top of the screen while the TAB menu is closed.
 *  Shows the room title, the player count, the room money and what the team bought.
 *  The TAB menu (ULobbyMenuWidget) opens the same band downward with the full purchase table, voice sliders and buttons
 */
UCLASS()
class DIMHALLOW_API UShopStatusWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/**
	 *  Lists the team's bought items per kind, in the order kinds were first bought.
	 *  @return the room money, or 0 before the room's bank reached this machine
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
