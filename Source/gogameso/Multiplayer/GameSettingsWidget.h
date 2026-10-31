#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Types/SlateEnums.h"
#include "GameSettingsWidget.generated.h"

class UComboBoxString;

/**
 *  Screen and graphics settings (window mode, resolution, frame limit, quality, vsync), applied and saved as soon as they change.
 *  Embedded in the title screen, and opened as a framed popup from the Tab menu in the lobby, room and game
 */
UCLASS()
class GOGAMESO_API UGameSettingsWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/**
	 *  Applies the saved settings once per game launch, ignoring window sizes given on the command line.
	 *  Until the player picks a resolution, uses the largest one the monitor supports, and keeps the frame limit at or below the monitor's refresh rate
	 */
	static void ApplyStartupScreenSettings();
	/** Highest refresh rate the monitor offers, or 60 when it can't be read. */
	static int32 GetMaxMonitorRefreshRate();

	/** Shows the current settings in the dropdowns. */
	void RefreshSettings();

	/** Draws a dark frame with a heading and a close button around the settings, for use over the game. Set before the widget is added to the screen */
	UPROPERTY(EditDefaultsOnly, Category="Settings")
	bool bPopup = false;

	/** Frame rate limits offered in the settings, in order. Values at or above the monitor's refresh rate are left out and the refresh rate itself is offered last */
	UPROPERTY(EditDefaultsOnly, Category="Settings", meta = (ClampMin = 1))
	TArray<int32> FrameRateOptions = { 30, 60, 120, 144, 165, 240 };

	/** Broadcast when the popup's close button, Esc or Tab is pressed. */
	FSimpleMulticastDelegate OnCloseRequested;

protected:
	/** Builds the dropdown rows, and the popup frame when bPopup is set. */
	virtual TSharedRef<SWidget> RebuildWidget() override;
	/** Fills the dropdowns with the current settings. */
	virtual void NativeConstruct() override;
	/** Esc and Tab close the popup. */
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

	/** Builds the text shown for each dropdown entry and for the picked entry. */
	UFUNCTION() class UWidget* MakeDropdownItem(FString Item);
	/** Applies and saves the screen mode picked from the dropdown. */
	UFUNCTION() void HandleWindowModeSelected(FString Item, ESelectInfo::Type SelectionType);
	/** Applies and saves the screen resolution picked from the dropdown. */
	UFUNCTION() void HandleResolutionSelected(FString Item, ESelectInfo::Type SelectionType);
	/** Applies and saves the frame rate limit picked from the dropdown. */
	UFUNCTION() void HandleFrameRateSelected(FString Item, ESelectInfo::Type SelectionType);
	/** Applies and saves the graphics quality preset picked from the dropdown. */
	UFUNCTION() void HandleQualitySelected(FString Item, ESelectInfo::Type SelectionType);
	/** Applies and saves the vertical synchronization picked from the dropdown. */
	UFUNCTION() void HandleVSyncSelected(FString Item, ESelectInfo::Type SelectionType);
	/** Asks the owner to close the popup. */
	UFUNCTION() void HandleClose();
	/** Applies and saves the screen mode and resolution. */
	void ApplyScreenSettings();

	/** Dropdown listing fullscreen, borderless window and windowed mode. */
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> WindowModeBox;
	/** Dropdown listing the resolutions the monitor supports. */
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> ResolutionBox;
	/** Dropdown listing the frame rate limits up to the monitor's refresh rate. */
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> FrameRateBox;
	/** Dropdown listing the graphics quality presets. */
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> QualityBox;
	/** Dropdown turning vertical synchronization on or off. */
	UPROPERTY(Transient) TObjectPtr<UComboBoxString> VSyncBox;
	/** Resolutions shown in the resolution dropdown, in the same order. */
	TArray<FIntPoint> Resolutions;
};
