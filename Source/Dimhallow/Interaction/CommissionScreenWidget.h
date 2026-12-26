#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CommissionScreenWidget.generated.h"

class ACommissionTerminal;
class ARoundState;
class UButton;
class UScrollBox;
class UTextBlock;

/** Click handler of one row of the commission list, since a button's click carries no index */
UCLASS()
class UCommissionRowHandler : public UObject
{
	GENERATED_BODY()

public:

	/** Screen the row belongs to */
	TWeakObjectPtr<class UCommissionScreenWidget> Screen;

	/** Index of the row's commission in ARoundState::SubMissions */
	int32 Index = INDEX_NONE;

	/** Shows the row's commission in the details */
	UFUNCTION()
	void HandleClicked();
};

/**
 *  The commission terminal's screen: the round's offers on the left, the details of one on the right with a button to take it
 *  or give up the one in progress. The same widget is drawn on the terminal in the world, where it only shows, and full screen
 *  while a player looks into the terminal, where it takes clicks. Everything it shows comes from ARoundState
 */
UCLASS()
class DIMHALLOW_API UCommissionScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Sets the terminal this screen belongs to and whether it takes clicks. Call before the widget is shown */
	void Setup(ACommissionTerminal* InTerminal, bool bInInteractive);

	/** Rebuilds the rows and the details from the round */
	void Refresh();

	/** Shows a commission in the details */
	void ClickRow(int32 Index);

protected:

	/** Builds the screen out of widgets made in code */
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** Redraws when the round's commissions change */
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Escape or the interaction key leaves the terminal */
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	/** Takes the shown commission, or gives up the one in progress */
	UFUNCTION()
	void HandleAction();

private:

	/** Fills the details for the shown commission */
	void RefreshDetails();

	/** Returns the round, or null before it reaches this machine */
	const ARoundState* GetRound() const;

	/** Returns a short text of everything the screen shows, to notice changes */
	FString MakeSignature() const;

	/** Terminal this screen belongs to */
	TWeakObjectPtr<ACommissionTerminal> Terminal;

	/** Whether this copy takes clicks */
	bool bInteractive = false;

	/** Commission shown in the details, as an index into ARoundState::SubMissions. INDEX_NONE shows the one in progress or the first */
	int32 ShownIndex = INDEX_NONE;

	/** Whether the give up button was pressed once and waits for the second press */
	bool bConfirmAbandon = false;

	/** What the screen was last drawn with */
	FString DrawnSignature;

	/** Commission in progress on the header */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ActiveText;

	/** Rows of the commission list */
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> List;

	/** Click handlers of the rows */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UCommissionRowHandler>> RowHandlers;

	/** Title of the shown commission */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameText;

	/** Reward and state of the shown commission */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatusText;

	/** What to do for the shown commission */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DescriptionText;

	/** Progress of the shown commission */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ProgressText;

	/** Take or give up button */
	UPROPERTY(Transient)
	TObjectPtr<UButton> ActionButton;

	/** Label of the action button */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ActionText;

	/** Controls under the screen */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintText;
};
