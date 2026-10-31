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
class GOGAMESO_API ULobbyMenuWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Multiplayer|UI") void RefreshMenu();
protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    /** Thin ivory selection marker matching the reference menu. */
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
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText ReturnToTitleLabel = NSLOCTEXT("LobbyUI", "ReturnToTitle", "타이틀로 돌아가기");
    /** Label of the button that opens the screen and graphics settings. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText SettingsLabel = NSLOCTEXT("LobbyUI", "Settings", "설정");
    /** Host's leave button during a game: ends the game and brings everyone back to the room. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText ReturnToRoomLabel = NSLOCTEXT("LobbyUI", "ReturnToRoom", "방으로 나가기");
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
protected:
    /** Heading of the voice panel. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText VoiceHeading = NSLOCTEXT("LobbyUI", "VoiceHeading", "플레이어 음성");
    /** Shown in the voice panel when no one else is in the room. */
    UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText VoiceEmptyLabel = NSLOCTEXT("LobbyUI", "VoiceEmpty", "다른 플레이어가 없습니다.");
};
