#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TitleScreenWidget.generated.h"

/** Temporary title screen; does not create or join a network session. */
UCLASS()
class GOGAMESO_API UTitleScreenWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/** Opens the screen and graphics settings as a popup over the title, the same one the Tab menu uses. */
	UFUNCTION() void HandleSettings();
protected:
	/** Builds the temporary layout without requiring a new map or binary asset. */
	virtual TSharedRef<SWidget> RebuildWidget() override;
	/** Places keyboard focus on the primary action. */
	virtual void NativeConstruct() override;
	/** Removes the settings popup together with the title. */
	virtual void NativeDestruct() override;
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
	/** Closes the settings popup and gives focus back to the title menu. */
	void CloseSettings();
	/** Settings popup, created the first time Settings is pressed. */
	UPROPERTY(Transient) TObjectPtr<class UGameSettingsWidget> SettingsPopup;
	/** Primary keyboard and mouse target. */
	UPROPERTY(Transient) TObjectPtr<class UButton> StartButton;
};
