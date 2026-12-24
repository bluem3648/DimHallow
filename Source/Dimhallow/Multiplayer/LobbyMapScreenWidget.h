#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LobbyMapScreenWidget.generated.h"

class ALobbyMapMonitor;
class ARoomBank;
class UBorder;
class UButton;
class UImage;
class UScrollBox;
class UTextBlock;
class UVerticalBox;

/** Click handler of one row of the map list, since a button's click carries no index */
UCLASS()
class ULobbyMapRowHandler : public UObject
{
	GENERATED_BODY()

public:

	/** Screen the row belongs to */
	TWeakObjectPtr<class ULobbyMapScreenWidget> Screen;

	/** Index of the row's map in UMultiplayerMapSettings::SelectableMaps */
	int32 Index = INDEX_NONE;

	/** Shows the row's map, and picks it straight away when the host may */
	UFUNCTION()
	void HandleClicked();
};

/**
 *  The lobby map monitor's screen: the list of maps on the left, the picture and details of one map on the right.
 *  The same widget is drawn on the monitor in the world, where it only shows the room's pick, and full screen
 *  while a player looks into the monitor, where the host clicks through it. Everything it shows comes from the
 *  room bank (ARoomBank), so every player sees the same pick and unlocks
 */
UCLASS()
class DIMHALLOW_API ULobbyMapScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Sets the monitor this screen belongs to and whether it takes clicks. Call before the widget is shown */
	void Setup(ALobbyMapMonitor* InMonitor, bool bInInteractive);

	/** Rebuilds the rows and the details from the room bank */
	void Refresh();

	/** Shows a map in the details, and picks it when the host may and it is unlocked */
	void ClickRow(int32 Index);

protected:

	/** Builds the screen out of widgets made in code */
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** Hooks onto the room bank once it reaches this machine, and keeps the lock state current */
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Escape or the interaction key leaves the monitor */
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	/** Stops listening to the room bank */
	virtual void NativeDestruct() override;

	/** Draws the old screen's scanlines over everything */
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	/** Unlocks or picks the map shown in the details */
	UFUNCTION()
	void HandleAction();

	/** Leaves the monitor */
	UFUNCTION()
	void HandleLeave();

	/** Host: turns corpse lift modules out in the woods on or off for the next maps */
	UFUNCTION()
	void HandleCorpseLiftToggle();

	/** Host: killed monsters pay by the trophy they drop */
	UFUNCTION()
	void HandlePickMonsterDrops();

	/** Host: killed monsters pay by dragging the body to a corpse lift */
	UFUNCTION()
	void HandlePickCorpseDrag();

private:

	/** Host: picks trophies (true) or dragging bodies (false), if the settings can be changed now */
	void SetMonsterDrops(bool bOn);

	/** Whether the local player is the host, the only one who may pick and unlock */
	bool IsLocalHost() const;

	/** Whether picking is closed, such as once the lift has left */
	bool IsLocked() const;

	/** Fills the details for the shown map */
	void RefreshDetails();

	/** Temporary: adds the map debug mode row to the list, below the default map */
	void AddDebugRow(bool bPicked);

	/** Temporary: fills the right side with the map debug mode */
	void RefreshDebugDetails();

	/** Monitor this screen belongs to */
	TWeakObjectPtr<ALobbyMapMonitor> Monitor;

	/** Room bank the screen listens to */
	TWeakObjectPtr<ARoomBank> Bank;

	/** Handle of the bank's change listener */
	FDelegateHandle BankHandle;

	/** Whether this copy takes clicks */
	bool bInteractive = false;

	/** Map shown in the details, as an index into the map list. INDEX_NONE shows the room's pick */
	int32 ShownIndex = INDEX_NONE;

	/** Whether the unlock button was pressed once and waits for the second press that pays */
	bool bConfirmUnlock = false;

	/** Lock state the screen was last drawn with */
	bool bDrawnLocked = false;

	/** Room money on the header */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MoneyText;

	/** Rows of the map list */
	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> List;

	/** Click handlers of the rows */
	UPROPERTY(Transient)
	TArray<TObjectPtr<ULobbyMapRowHandler>> RowHandlers;

	/** Picture of the shown map */
	UPROPERTY(Transient)
	TObjectPtr<UImage> Picture;

	/** Name of the shown map */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameText;

	/** Description of the shown map */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DescriptionText;

	/** Whether the shown map is picked, free, locked and so on */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatusText;

	/** Unlock or pick button */
	UPROPERTY(Transient)
	TObjectPtr<UButton> ActionButton;

	/** Label of the unlock or pick button */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ActionText;

	/** Room setting under corpse dragging, only for that choice: corpse lift modules out in the woods, on or off */
	UPROPERTY(Transient)
	TObjectPtr<UButton> CorpseLiftButton;

	/** Label of the corpse lift setting */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CorpseLiftText;

	/** Room setting, one of two: killed monsters pay by dragging the body off */
	UPROPERTY(Transient)
	TObjectPtr<UButton> CorpseDragButton;

	/** Label of the corpse dragging choice */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CorpseDragText;

	/** Room setting, one of two: killed monsters pay by the trophy they drop */
	UPROPERTY(Transient)
	TObjectPtr<UButton> MonsterDropButton;

	/** Label of the monster drop choice */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MonsterDropText;

	/** Line at the bottom telling what the keys do */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintText;

	/** Blinking block cursor after the title */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> CursorText;

	/** The 1024 x 768 screen area the scanlines cover */
	UPROPERTY(Transient)
	TObjectPtr<class USizeBox> DesignBox;

	/** Seconds since the screen was built, for the cursor blink */
	float BlinkTime = 0.0f;
};
