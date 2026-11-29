#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "JoinGameWidget.generated.h"

class UButton;
class UBorder;
class USizeBox;
class UTextBlock;
class UVerticalBox;
class UMultiplayerSessionSubsystem;
class UJoinGameWidget;

/** Joins one row of the room list when it is clicked. */
UCLASS()
class DIMHALLOW_API UJoinGameRoomRow : public UObject
{
	GENERATED_BODY()
public:
	/** Popup the row belongs to. */
	UPROPERTY() TObjectPtr<UJoinGameWidget> Owner;
	/** Index of the room in the search results. */
	int32 RoomIndex = INDEX_NONE;
	/** Search the row was built from, so an old row never joins a different room. */
	int32 SearchRevision = INDEX_NONE;
	/** Asks the popup to join this room. */
	UFUNCTION() void Join();
};

/** Picks one room save slot when it is clicked: to start it over, or to continue it. */
UCLASS()
class DIMHALLOW_API UJoinGameSlotRow : public UObject
{
	GENERATED_BODY()
public:
	/** Popup the row belongs to. */
	UPROPERTY() TObjectPtr<UJoinGameWidget> Owner;
	/** Save slot index, 0 to URoomSaveSubsystem::NumSlots - 1. */
	int32 SlotIndex = INDEX_NONE;
	/** Whether the row continues the saved room instead of starting the slot over. */
	bool bContinue = false;
	/** Tells the popup which slot was picked. */
	UFUNCTION() void Pick();
};

/**
 *  Title screen popup for making or joining a room, framed like the settings popup.
 *  Making a room asks which of the three save slots to start over, asking again before a used one is overwritten.
 *  Used slots are also listed under the found rooms, to open the saved room again as host. Picking a found room
 *  joins it. Searches for rooms each time it opens
 */
UCLASS()
class DIMHALLOW_API UJoinGameWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/** Broadcast when the close button, Esc or Tab is pressed. */
	FSimpleMulticastDelegate OnCloseRequested;
	/** Joins a room from the list, if the list has not been replaced since the row was built. */
	void JoinRoom(int32 RoomIndex, int32 SearchRevision);
	/** Starts a slot over (asking first when it holds a save) or continues it, then makes the room. */
	void PickSlot(int32 SlotIndex, bool bContinue);

protected:
	/** Builds the frame, the new room column, the room list column and the status line. */
	virtual TSharedRef<SWidget> RebuildWidget() override;
	/** Starts a room search and the periodic refresh. */
	virtual void NativeConstruct() override;
	/** Stops the periodic refresh. */
	virtual void NativeDestruct() override;
	/** Fades the hover arrows and label brightness. */
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	/** Corner marks, heading underline and hover arrows. */
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	/** Esc and Tab close the popup. */
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

	/** Heading and English caption. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText HeadingLabel = NSLOCTEXT("JoinGame", "Heading", "게임 참가");
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText CaptionLabel = NSLOCTEXT("JoinGame", "Caption", "Join game");
	/** Section names of the two columns. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText NewRoomHeading = NSLOCTEXT("JoinGame", "NewRoom", "새 방");
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText RoomsHeading = NSLOCTEXT("JoinGame", "Rooms", "참가 가능한 방");
	/** Shown in place of the room list when the search found nothing. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText EmptyRoomsLabel = NSLOCTEXT("JoinGame", "Empty", "아직 불빛이 보이지 않습니다.\n다시 검색하거나 새 방을 만들어 보세요.");
	/** Room capacity text in each list row. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText CapacityFormat = NSLOCTEXT("JoinGame", "Capacity", "{Count} / {Capacity}");
	/** Names of the visibility settings, in ERoomVisibility order, and a line explaining each. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") TArray<FText> VisibilityLabels = {
		NSLOCTEXT("JoinGame", "Public", "공개"), NSLOCTEXT("JoinGame", "FriendsOnly", "친구만"), NSLOCTEXT("JoinGame", "Private", "비공개") };
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") TArray<FText> VisibilityHints = {
		NSLOCTEXT("JoinGame", "PublicHint", "누구나 방 목록에서 찾을 수 있습니다."),
		NSLOCTEXT("JoinGame", "FriendsOnlyHint", "Steam 친구만 방 목록에서 찾을 수 있습니다."),
		NSLOCTEXT("JoinGame", "PrivateHint", "방 목록에 보이지 않습니다. 방에서 친구를 초대하세요.") };
	/** Section name of the saved rooms under the room list, and the line shown when there is none. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText SavedRoomsHeading = NSLOCTEXT("JoinGame", "SavedRooms", "이어하기");
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText NoSavedRoomsLabel = NSLOCTEXT("JoinGame", "NoSavedRooms", "저장된 방이 없습니다.");
	/** Line above the save slots when making a room. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText PickSlotLabel = NSLOCTEXT("JoinGame", "PickSlot", "어느 슬롯에 새로 시작할까요?");
	/** Name of a save slot. {Slot} is its number from 1. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText SlotNameFormat = NSLOCTEXT("JoinGame", "SlotName", "슬롯 {Slot}");
	/** Shown beside a slot with no save. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText EmptySlotLabel = NSLOCTEXT("JoinGame", "EmptySlot", "비어 있음");
	/** Question before a used slot is started over. {Slot} is its number, {Money} the money saved in it. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText OverwriteQuestion = NSLOCTEXT("JoinGame", "Overwrite", "슬롯 {Slot}의 기록(${Money})을 지우고 새로 시작할까요?");
	/** Heading of the settings shown before a saved room opens. {Slot} is its number, {Money} the money saved in it. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText ContinueTitleFormat = NSLOCTEXT("JoinGame", "ContinueTitle", "슬롯 {Slot} 이어하기 (${Money})");
	/** Button that opens the saved room with the picked settings. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText OpenRoomLabel = NSLOCTEXT("JoinGame", "OpenRoom", "방 열기");
	/** Buttons of the overwrite question. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText OverwriteLabel = NSLOCTEXT("JoinGame", "OverwriteYes", "지우고 시작");
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText CancelLabel = NSLOCTEXT("JoinGame", "OverwriteNo", "취소");
	/** Speed of the hover fade; higher is snappier. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Look", meta = (ClampMin = 0.1)) float HoverAnimSpeed = 14.0f;
	/** Height of the room list before it scrolls. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Look", meta = (ClampMin = 40)) float RoomListHeight = 220.0f;

private:
	/** Updates the status line, button states and room rows. */
	void RefreshMenu();
	/** Rebuilds the room rows from the latest search. */
	void RebuildRoomRows();
	UFUNCTION() void HandleCreate();
	/** Answers to the overwrite question. */
	UFUNCTION() void HandleOverwriteConfirm();
	UFUNCTION() void HandleOverwriteCancel();
	/** Answers to the settings shown before a saved room opens. */
	UFUNCTION() void HandleContinueConfirm();
	UFUNCTION() void HandleContinueCancel();
	/** Reads the save slots again and rebuilds the slot picker and the saved room list. */
	void RebuildSlotRows();
	/** Makes the room for the picked slot. */
	void CreateRoomInSlot(int32 SlotIndex, bool bContinue);
	UFUNCTION() void HandleFind();
	UFUNCTION() void HandleClose();
	/** ‹ › beside the new room's capacity and visibility. */
	UFUNCTION() void HandleCapacityDown();
	UFUNCTION() void HandleCapacityUp();
	UFUNCTION() void HandleVisibilityPrev();
	UFUNCTION() void HandleVisibilityNext();
	/** Shows the picked capacity and visibility. */
	void RefreshRoomSettings();

	UPROPERTY(Transient) TObjectPtr<UMultiplayerSessionSubsystem> Sessions;
	/** Panel the corner marks are drawn around. */
	UPROPERTY(Transient) TObjectPtr<UBorder> FrameWidget;
	/** Space under the heading where the scratched underline is drawn. */
	UPROPERTY(Transient) TObjectPtr<USizeBox> HeadingUnderline;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HostNameText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CapacityText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VisibilityText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VisibilityHintText;
	/** ‹ › buttons of the room settings, disabled while a room is being made or joined. */
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> StepButtons;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatusText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> EmptyText;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> RoomList;
	UPROPERTY(Transient) TObjectPtr<UButton> CreateButton;
	UPROPERTY(Transient) TObjectPtr<UButton> FindButton;
	UPROPERTY(Transient) TObjectPtr<UButton> CloseButton;
	/** Buttons that show a hand-drawn arrow on hover (make room, close), their arrow space, label and highlight (0 to 1). */
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> ArrowButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<USizeBox>> ArrowSpaces;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> ArrowLabels;
	TArray<float> ArrowHighlight;
	/** Click handlers of the room rows. */
	UPROPERTY(Transient) TArray<TObjectPtr<UJoinGameRoomRow>> RowHandlers;
	/** Room row buttons, enabled only while the room can be joined. */
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> RowButtons;
	/** Save slot picker under the make room button, shown once it is pressed. */
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> SlotPicker;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> SlotPickerRows;
	/** Overwrite question for a used slot, in place of the slot rows. */
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> OverwritePanel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OverwriteText;
	/** Saved rooms under the room list. */
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> SavedRoomList;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> NoSavedText;
	/** Click handlers and buttons of the slot rows in both lists. */
	UPROPERTY(Transient) TArray<TObjectPtr<UJoinGameSlotRow>> SlotHandlers;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> SlotButtons;
	/** Capacity and visibility to pick before a saved room opens, in place of the saved room list. Same settings as a new room */
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> ContinuePanel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ContinueTitleText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ContinueCapacityText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ContinueVisibilityText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ContinueHintText;
	/** Saved slot waiting for its room settings. */
	int32 PendingContinueSlot = INDEX_NONE;
	/** Slot waiting for the answer to the overwrite question. */
	int32 PendingOverwriteSlot = INDEX_NONE;
	/** Search the room rows were last built for. */
	int32 BuiltSearchRevision = INDEX_NONE;
	/** Set while the status line reports a failure, so it is written in red ink. */
	bool bStatusIsWarning = false;
	FTimerHandle RefreshTimer;
};
