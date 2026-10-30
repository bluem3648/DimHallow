#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Types/SlateEnums.h"
#include "TitleScreenWidget.generated.h"

/** Temporary title screen; does not create or join a network session. */
UCLASS()
class GOGAMESO_API UTitleScreenWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/**
	 *  Applies the saved screen mode and resolution once per game launch, ignoring window sizes given on the command line.
	 *  Until the player picks a resolution, uses the largest one the monitor supports
	 */
	static void ApplyStartupScreenSettings();
protected:
	/** Builds the temporary layout without requiring a new map or binary asset. */
	virtual TSharedRef<SWidget> RebuildWidget() override;
	/** Places keyboard focus on the primary action. */
	virtual void NativeConstruct() override;
	/** Opens the existing multiplayer lobby menu. */
	UFUNCTION() void HandleStart();
	/** Exits the game through Unreal's standard quit handling. */
	UFUNCTION() void HandleQuit();
	/** Title shown as text when the logo image is missing. */
	UPROPERTY(EditDefaultsOnly, Category="Title") FText GameTitle = FText::FromString(TEXT("DimHallow"));
	/** Width of the title logo image on screen. Height follows the image's aspect ratio */
	UPROPERTY(EditDefaultsOnly, Category="Title", meta = (ClampMin = 1)) float LogoWidth = 630.0f;
	/** Disable to reveal the placed TitleCamera and the actual title map. */
	UPROPERTY(EditDefaultsOnly, Category="Title") bool bUseForestBackdrop = true;
	/** Optional settings panel visibility. */
	UFUNCTION() void HandleSettings();
	/** Builds the text shown for each dropdown entry and for the picked entry. */
	UFUNCTION() class UWidget* MakeDropdownItem(FString Item);
	/** Applies and saves the graphics quality preset picked from the dropdown. */
	UFUNCTION() void HandleQualitySelected(FString Item, ESelectInfo::Type SelectionType);
	/** Applies and saves the vertical synchronization picked from the dropdown. */
	UFUNCTION() void HandleVSyncSelected(FString Item, ESelectInfo::Type SelectionType);
	/** Applies and saves the screen mode picked from the dropdown. */
	UFUNCTION() void HandleWindowModeSelected(FString Item, ESelectInfo::Type SelectionType);
	/** Applies and saves the screen resolution picked from the dropdown. */
	UFUNCTION() void HandleResolutionSelected(FString Item, ESelectInfo::Type SelectionType);
	/** Applies and saves the screen mode and resolution. */
	void ApplyScreenSettings();
	/** Shows the current settings in the dropdowns. */
	void RefreshSettings();
	/** Local settings controls. */
	UPROPERTY(Transient) TObjectPtr<class UVerticalBox> SettingsPanel;
	/** Dropdown listing the graphics quality presets. */
	UPROPERTY(Transient) TObjectPtr<class UComboBoxString> QualityBox;
	/** Dropdown turning vertical synchronization on or off. */
	UPROPERTY(Transient) TObjectPtr<class UComboBoxString> VSyncBox;
	/** Dropdown listing fullscreen, borderless window and windowed mode. */
	UPROPERTY(Transient) TObjectPtr<class UComboBoxString> WindowModeBox;
	/** Dropdown listing the resolutions the monitor supports. */
	UPROPERTY(Transient) TObjectPtr<class UComboBoxString> ResolutionBox;
	/** Resolutions shown in the resolution dropdown, in the same order. */
	TArray<FIntPoint> Resolutions;
	/** Primary keyboard and mouse target. */
	UPROPERTY(Transient) TObjectPtr<class UButton> StartButton;
};
