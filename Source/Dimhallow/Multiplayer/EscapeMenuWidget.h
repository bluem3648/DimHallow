#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EscapeMenuWidget.generated.h"

class UButton;
class UTextBlock;
class UMultiplayerSessionSubsystem;

/**
 *  Small framed menu opened with Esc in the lobby and in game maps: resume, the settings popup, and leaving.
 *  Built entirely in code in the same look as the settings popup, so it needs no blueprint
 */
UCLASS()
class DIMHALLOW_API UEscapeMenuWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/** Updates the leave button's label for where the player is (lobby or game, host or guest). */
	void RefreshMenu();

protected:
	/** Builds the dim backdrop, the frame, the heading and the three buttons. */
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	/** Fades the hover arrows and label brightness of the buttons. */
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	/** Corner marks of the frame, the heading underline and caption, and the hover arrows. */
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	/** Esc and Tab close the menu even while a button has focus. */
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

	/** Heading of the menu and its English caption. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText Heading = NSLOCTEXT("EscapeMenu", "Heading", "메뉴");
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText Caption = NSLOCTEXT("EscapeMenu", "Caption", "Menu");
	/** Button labels. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText ResumeLabel = NSLOCTEXT("EscapeMenu", "Resume", "돌아가기");
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText SettingsLabel = NSLOCTEXT("EscapeMenu", "Settings", "설정");
	/** Leave label in the lobby outside a room. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText ToTitleLabel = NSLOCTEXT("EscapeMenu", "ToTitle", "타이틀로 돌아가기");
	/** Leave label of the host in the lobby room: closes the room for everyone. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText HostCloseRoomLabel = NSLOCTEXT("EscapeMenu", "HostCloseRoom", "방 종료하고 나가기");
	/** Leave label of a guest, in the lobby room or in a game: leaves the room for the title. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText GuestLeaveLabel = NSLOCTEXT("EscapeMenu", "GuestLeave", "게임에서 나가기");
	/** Leave label of the host in a game: ends the game and brings everyone back to the waiting room. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText HostReturnLabel = NSLOCTEXT("EscapeMenu", "HostReturn", "포기하고 대기실로");
	/** Leave label of a guest during a game: gives up, losing what they carry, and leaves the room for the title. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Text") FText GuestGiveUpLabel = NSLOCTEXT("EscapeMenu", "GuestGiveUp", "포기하고 나가기");
	/** Speed of the hover arrow fade; higher is snappier. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Look", meta = (ClampMin = 0.1)) float HoverAnimSpeed = 14.0f;
	/** Width of the button column. */
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|Look", meta = (ClampMin = 150)) float MenuWidth = 300.f;

private:
	UFUNCTION() void HandleResume();
	UFUNCTION() void HandleSettings();
	UFUNCTION() void HandleLeave();
	/** [개발용 - 나중에 삭제] Host in a game: back to the lobby with the round undone */
	UFUNCTION() void HandleDevLeaveKeep();
	/** Makes a borderless button with a label, which shows a scratched arrow on hover. */
	UButton* MakeMenuButton(class UVerticalBox* Column, const FText& Label, UTextBlock*& OutLabel);
	/** Colour a button's label rests at: red ink for leaving a room, muted ivory otherwise. */
	FLinearColor GetRestingLabelColor(const UButton* Button) const;
	/** Whether leaving from here ends or leaves a room, rather than only going back to the title. */
	bool IsLeavingRoom() const;

	UPROPERTY(Transient) TObjectPtr<UMultiplayerSessionSubsystem> Sessions;
	UPROPERTY(Transient) TObjectPtr<class UWidget> FrameWidget;
	UPROPERTY(Transient) TObjectPtr<class UWidget> HeadingUnderline;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeadingText;
	UPROPERTY(Transient) TObjectPtr<UButton> ResumeButton;
	UPROPERTY(Transient) TObjectPtr<UButton> SettingsButton;
	UPROPERTY(Transient) TObjectPtr<UButton> LeaveButton;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LeaveText;
	/** [개발용 - 나중에 삭제] Undoes the round and returns to the lobby. Shown only to the host in a game, never in shipping builds */
	UPROPERTY(Transient) TObjectPtr<UButton> DevLeaveKeepButton;
	/** Every button with its hover amount (0 to 1), in order from the top. */
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> Buttons;
	TArray<float> Highlight;
};
