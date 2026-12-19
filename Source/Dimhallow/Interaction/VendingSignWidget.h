#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VendingSignWidget.generated.h"

class UTextBlock;

/** Sign above a shop machine: a large title line and a smaller line below it, such as an item's name and price */
UCLASS()
class DIMHALLOW_API UVendingSignWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Sets the two lines shown on the sign */
	void SetLines(const FText& InTitle, const FText& InSubtitle);

	/** true: dark letters with no board, as if painted on a light panel of a model. false: gold letters on a framed board */
	void SetPainted(bool bInPainted);

protected:

	/** Builds the framed title and subtitle */
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** Applies the stored lines to the labels */
	void ApplyLines();

	/** Applies the board and letter colors for the current style */
	void ApplyStyle();

	/** Board behind the lines */
	UPROPERTY(Transient)
	TObjectPtr<class UBorder> Frame;

	/** Large top line */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleLabel;

	/** Smaller line below the title */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SubtitleLabel;

	/** Title to show, kept until the labels are built */
	FText Title;

	/** Subtitle to show, kept until the labels are built */
	FText Subtitle;

	/** Whether the lines look painted on a panel instead of on a framed board */
	bool bPainted = false;
};
