#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TitleScreenWidget.generated.h"

/** Title screen. Its join button opens a popup for making or joining a room. */
UCLASS()
class DIMHALLOW_API UTitleScreenWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/** Opens the screen and graphics settings as a popup over the title, the same one the Tab menu uses. */
	UFUNCTION() void HandleSettings();
	/** Gives keyboard focus to the first menu button. */
	void FocusPrimary();
protected:
	/** Builds the temporary layout without requiring a new map or binary asset. */
	virtual TSharedRef<SWidget> RebuildWidget() override;
	/** Places keyboard focus on the primary action. */
	virtual void NativeConstruct() override;
	/** Removes the settings and join popups together with the title. */
	virtual void NativeDestruct() override;
	/** Opens the popup for making or joining a room. */
	UFUNCTION() void HandleStart();
	/** Closes the join popup and gives focus back to the title menu. */
	void CloseJoinGame();
	/** Join popup, created the first time the join button is pressed. */
	UPROPERTY(Transient) TObjectPtr<class UJoinGameWidget> JoinPopup;
	/** Exits the game through Unreal's standard quit handling. */
	UFUNCTION() void HandleQuit();
	/** Title shown as text when the logo image is missing. */
	UPROPERTY(EditDefaultsOnly, Category="Title") FText GameTitle = FText::FromString(TEXT("DimHallow"));
	/** Width of the title logo image on screen. Height follows the image's aspect ratio */
	UPROPERTY(EditDefaultsOnly, Category="Title", meta = (ClampMin = 1)) float LogoWidth = 630.0f;
	/** Disable to reveal the placed TitleCamera and the actual title map. */
	UPROPERTY(EditDefaultsOnly, Category="Title") bool bUseForestBackdrop = true;
	/** Closes the settings popup and gives focus back to the title menu. */
	void CloseSettings();
	/** Settings popup, created the first time Settings is pressed. */
	UPROPERTY(Transient) TObjectPtr<class UGameSettingsWidget> SettingsPopup;
	/** Primary keyboard and mouse target. */
	UPROPERTY(Transient) TObjectPtr<class UButton> StartButton;
	/** Slides in the hover arrow of the hovered (or keyboard-focused) menu button. */
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	/** Draws the scratchy hand-drawn arrows in front of highlighted menu buttons. */
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	/** Width of the arrow area when a menu button is highlighted. */
	UPROPERTY(EditDefaultsOnly, Category="Title|Menu", meta = (ClampMin = 0)) float ArrowWidth = 42.0f;
	/** Size multiplier of the hand-drawn arrow (1 = 28 x 14). */
	UPROPERTY(EditDefaultsOnly, Category="Title|Menu", meta = (ClampMin = 0.1)) float ArrowScale = 1.15f;
	/** Colour of the hand-drawn arrow. */
	UPROPERTY(EditDefaultsOnly, Category="Title|Menu") FLinearColor ArrowColor = FLinearColor(0.86f, 0.74f, 0.55f);
	/** Speed of the arrow fade and slide; higher is snappier. */
	UPROPERTY(EditDefaultsOnly, Category="Title|Menu", meta = (ClampMin = 0.1)) float ArrowAnimSpeed = 14.0f;
	/** Menu buttons in the order they are laid out. */
	UPROPERTY(Transient) TArray<TObjectPtr<class UButton>> MenuButtons;
	/** Arrow area per menu button; its width grows as the arrow appears. */
	UPROPERTY(Transient) TArray<TObjectPtr<class USizeBox>> MenuArrows;
	/** Label per menu button; brightens while highlighted. */
	UPROPERTY(Transient) TArray<TObjectPtr<class UTextBlock>> MenuLabels;
	/** Current highlight amount per menu button, from 0 (idle) to 1 (fully highlighted). */
	TArray<float> MenuHighlight;
};
