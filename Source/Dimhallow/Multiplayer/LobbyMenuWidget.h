#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LobbyMenuWidget.generated.h"

class UButton;
class UTextBlock;
class UPanelWidget;
class UMultiplayerSessionSubsystem;
class URoomEntryWidget;
class UPlayerEntryWidget;

// 화면 디자인은 WBP_LobbyMenu에 저장하고 이 클래스는 버튼 동작과 데이터 갱신만 담당합니다.
UCLASS(Abstract, Blueprintable)
class DIMHALLOW_API ULobbyMenuWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Multiplayer|UI") void RefreshMenu();
protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    /** Fades the hover arrows and label brightness of the menu buttons. */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    /** Panel corner marks, the scratched title underline and caption, section rules, the warning stroke and the hover arrows. */
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

    // Designer에서 아래 이름과 타입을 유지하면 위치/크기/스타일은 자유롭게 변경할 수 있습니다.
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> CreateRoomButton;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> FindRoomsButton;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> InviteFriendsButton;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> StartGameButton;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> LeaveRoomButton;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UButton> CloseMenuButton;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> TitleText;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> StatusText;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> PlayerCountText;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> EmptyRoomsText;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> LeaveRoomText;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UPanelWidget> RoomList;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UPanelWidget> PlayerList;

    // Class Defaults에서 다른 행 디자인으로 교체할 수 있습니다.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Multiplayer|UI") TSubclassOf<URoomEntryWidget> RoomEntryClass;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Multiplayer|UI") TSubclassOf<UPlayerEntryWidget> PlayerEntryClass;
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText MenuTitle = NSLOCTEXT("LobbyUI", "Menu", "멀티플레이 · 메인 메뉴");
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText HostTitle = NSLOCTEXT("LobbyUI", "Host", "멀티플레이 · 방장");
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText GuestTitle = NSLOCTEXT("LobbyUI", "Guest", "멀티플레이 · 참가자");
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText HostLeaveLabel = NSLOCTEXT("LobbyUI", "HostLeave", "방 종료 · 모두 연결 해제");
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText GuestLeaveLabel = NSLOCTEXT("LobbyUI", "GuestLeave", "방 나가기 / 메인 메뉴");
    /** Guest's leave button during a game: gives up, losing what they carry. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText GuestGiveUpLabel = NSLOCTEXT("LobbyUI", "GuestGiveUp", "포기하고 나가기");
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText ReturnToTitleLabel = NSLOCTEXT("LobbyUI", "ReturnToTitle", "타이틀로 돌아가기");
    /** Label of the button that opens the screen and graphics settings. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText SettingsLabel = NSLOCTEXT("LobbyUI", "Settings", "설정");
    /** Host's leave button during a game: ends the game and brings everyone back to the room. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText ReturnToRoomLabel = NSLOCTEXT("LobbyUI", "ReturnToRoom", "포기하고 대기실로");
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText PlayerCountFormat = NSLOCTEXT("LobbyUI", "Count", "참가자 {Count} / {Capacity}");
private:
    UPROPERTY(Transient) TObjectPtr<UMultiplayerSessionSubsystem> Sessions;
    UPROPERTY(Transient) TArray<TObjectPtr<URoomEntryWidget>> RoomEntries;
    int32 LastSearchRevision = INDEX_NONE;
    FString LastPlayersSignature;
    FTimerHandle RefreshTimer;
    UFUNCTION() void HandleCreate();
    UFUNCTION() void HandleFind();
    UFUNCTION() void HandleInvite();
    UFUNCTION() void HandleStart();
    UFUNCTION() void HandleLeave();
    UFUNCTION() void HandleClose();
    /** Opens the settings popup over the menu. */
    UFUNCTION() void HandleSettings();
    /** Created in code above the leave button, so the menu blueprint does not need to change. */
    UPROPERTY(Transient) TObjectPtr<UButton> SettingsButton;
    /** Panel left of the menu with a voice volume slider for each other player in the room. Created in code. */
    UPROPERTY(Transient) TObjectPtr<class UBorder> VoicePanel;
    /** Rows of the voice panel, one per other player. */
    UPROPERTY(Transient) TObjectPtr<class UVerticalBox> VoiceRows;
    /** Shown in the voice panel while the player is alone in the room. */
    UPROPERTY(Transient) TObjectPtr<UTextBlock> VoiceEmptyText;
    /** Players the voice rows were last built for. */
    FString LastVoiceSignature;
    /**
     *  Lobby map only: wide panel across the top of the screen, opened down from the top band (UShopStatusWidget).
     *  Holds the team and voice column and the purchase column; the menu panel sits in its right end. Created in code
     */
    UPROPERTY(Transient) TObjectPtr<class UBorder> SheetPanel;
    /** "2 / 4" beside the team heading of the sheet. */
    UPROPERTY(Transient) TObjectPtr<UTextBlock> TeamCountText;
    /** The local player's money in the sheet. */
    UPROPERTY(Transient) TObjectPtr<UTextBlock> SheetMoneyText;
    /** Bought item kinds of the sheet, filled top to bottom and then into the next column. */
    UPROPERTY(Transient) TObjectPtr<class UGridPanel> PurchaseGrid;
    /** Shown in the sheet while nobody has bought anything. */
    UPROPERTY(Transient) TObjectPtr<UTextBlock> PurchaseEmptyText;
    /** Money and purchases the sheet was last filled with. */
    FString LastPurchaseSignature;
    /** The ▼ buttons beside the local player's own bought items, and the item kind each sells back */
    UPROPERTY(Transient) TArray<TObjectPtr<class UButton>> SellButtons;
    TArray<TSubclassOf<class AItemBase>> SellClasses;
    /** Sells back one of the item whose ▼ button was clicked */
    UFUNCTION() void HandleSellBack();
    /** Builds SheetPanel on Canvas, behind the menu panel. */
    void BuildSheet(class UCanvasPanel* Canvas, int32 MenuZOrder);
    /** Refills the purchase column when the money or the bought items changed. */
    void RefreshPurchases();
protected:
    /** Heading of the team and voice column of the lobby sheet. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText TeamHeading = NSLOCTEXT("LobbyUI", "TeamHeading", "팀원 · 음성");
    /** Heading of the purchase column of the lobby sheet. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText PurchaseHeading = NSLOCTEXT("LobbyUI", "PurchaseHeading", "구매 현황");
    /** Shown in the purchase column while nobody has bought anything. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText PurchaseEmptyLabel = NSLOCTEXT("LobbyUI", "PurchaseEmpty", "아직 산 물건이 없습니다.");
    /** Small note under the purchase table explaining it. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText PurchaseLegend = NSLOCTEXT("LobbyUI", "PurchaseLegend", "팀 공용 · ▼ 하나 되팔기");
    /** Caption beside the money in the sheet. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText WalletCaption = NSLOCTEXT("LobbyUI", "WalletCaption", "방 돈");
    /** Item kinds per column of the purchase table before it starts a new column. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Look", meta = (ClampMin = 1, ClampMax = 20)) int32 PurchaseRowsPerColumn = 6;
    /** Width of the team and voice column of the sheet. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Look", meta = (ClampMin = 200)) float TeamColumnWidth = 350.f;
    /** Heading of the voice panel. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText VoiceHeading = NSLOCTEXT("LobbyUI", "VoiceHeading", "플레이어 음성");
    /** Shown in the voice panel when no one else is in the room. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText VoiceEmptyLabel = NSLOCTEXT("LobbyUI", "VoiceEmpty", "다른 플레이어가 없습니다.");
    /** Heading and English caption in the lobby map outside a room (only when the map is opened directly; rooms are made from the title). */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText SearchTitle = NSLOCTEXT("LobbyUI", "SearchTitle", "로비");
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText SearchCaption = NSLOCTEXT("LobbyUI", "SearchCaption", "Lobby");
    /** Heading and English caption inside a room. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText RoomTitle = NSLOCTEXT("LobbyUI", "RoomTitle", "대기실");
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText RoomCaption = NSLOCTEXT("LobbyUI", "RoomCaption", "Waiting room");
    /** Shown in place of the room list when the search found nothing. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText EmptyRoomsLabel = NSLOCTEXT("LobbyUI", "EmptyRooms", "아직 불빛이 보이지 않습니다.\n방을 검색해 팀원을 찾아보세요.");
    /** Speed of the hover arrow fade; higher is snappier. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Look", meta = (ClampMin = 0.1)) float HoverAnimSpeed = 14.0f;
private:
    /** Buttons in the lower menu list that show a hand-drawn arrow on hover, and how highlighted each is (0 to 1). */
    UPROPERTY(Transient) TArray<TObjectPtr<UButton>> ArrowButtons;
    TArray<float> ArrowHighlight;
    /** Room search buttons, which only brighten on hover. */
    UPROPERTY(Transient) TArray<TObjectPtr<UButton>> PlainButtons;
    TArray<float> PlainHighlight;
    /** Set while the status line reports a failure, so it is written in red ink with a stroke beside it. */
    bool bStatusIsWarning = false;
    /** Colour a menu button's label rests at: red ink for leaving a room, muted ivory otherwise. */
    FLinearColor GetRestingLabelColor(const UButton* Button) const;
};
