#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Match/RoundSummary.h"
#include "RoundResultsWidget.generated.h"

class UButton;
class UTextBlock;
class UVerticalBox;

/**
 *  Results of the last round, shown over the lobby after everyone returns: the outcome, how each teammate ended,
 *  the player's own money and a few round records. Built in code in the same look as the Esc menu
 */
UCLASS()
class DIMHALLOW_API URoundResultsWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/** Fills the screen with a round's summary. */
	void SetSummary(const FRoundSummary& Summary);

protected:
	/** Builds the dim backdrop, the frame, the empty sections and the confirm button. */
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	/** Brightens the confirm button while hovered. */
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	/** Corner marks of the frame, the heading underline and caption, and the lines next to the section titles. */
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	/** Esc, Tab, Enter, Space and E close the screen. */
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

	/** Heading of a won round. */
	UPROPERTY(EditDefaultsOnly, Category="Round|Text") FText VictoryHeading = NSLOCTEXT("RoundResults", "Victory", "탈출 성공");
	/** Heading of a lost round. */
	UPROPERTY(EditDefaultsOnly, Category="Round|Text") FText DefeatHeading = NSLOCTEXT("RoundResults", "Defeat", "전멸");
	/** English caption next to the heading of a won round. */
	UPROPERTY(EditDefaultsOnly, Category="Round|Text") FText VictoryCaption = NSLOCTEXT("RoundResults", "VictoryCaption", "Escaped");
	/** English caption next to the heading of a lost round. */
	UPROPERTY(EditDefaultsOnly, Category="Round|Text") FText DefeatCaption = NSLOCTEXT("RoundResults", "DefeatCaption", "Lost");
	/** Width of the content column. */
	UPROPERTY(EditDefaultsOnly, Category="Round|Look", meta = (ClampMin = 250)) float PanelWidth = 420.f;
	/** Speed of the confirm button's hover fade; higher is snappier. */
	UPROPERTY(EditDefaultsOnly, Category="Round|Look", meta = (ClampMin = 0.1)) float HoverAnimSpeed = 14.0f;

private:
	UFUNCTION() void HandleConfirm();
	/** Adds a small section title such as 팀원 to the column. */
	void AddSectionTitle(UVerticalBox* Column, const FText& Title);
	/** Adds a row with a label on the left and a value on the right. */
	void AddRow(UVerticalBox* Column, const FString& Label, const FString& Value, const FLinearColor& ValueColor, bool bStrong = false);

	/** Framed panel, for the corner marks. */
	UPROPERTY(Transient) TObjectPtr<class UWidget> FrameWidget;
	/** Space under the heading where the underline is drawn. */
	UPROPERTY(Transient) TObjectPtr<class UWidget> HeadingUnderline;
	/** Outcome heading. */
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeadingText;
	/** Teammate rows, refilled by SetSummary. */
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> TeamList;
	/** Money rows, refilled by SetSummary. */
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> MoneyList;
	/** Round record rows, refilled by SetSummary. */
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> RecordList;
	/** Section title texts, for the lines drawn next to them. */
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> SectionTitles;
	/** Button that closes the screen. */
	UPROPERTY(Transient) TObjectPtr<UButton> ConfirmButton;
	/** Label of the confirm button. */
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ConfirmText;
	/** Summary on screen, kept so a rebuild can fill the screen again. */
	FRoundSummary Current;
	/** Whether Current holds a summary. */
	bool bHasSummary = false;
	/** Hover amount of the confirm button, 0 to 1. */
	float ConfirmHighlight = 0.f;
};
