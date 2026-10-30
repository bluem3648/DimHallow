#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TitleScreenWidget.generated.h"

/** Temporary title screen; does not create or join a network session. */
UCLASS()
class GOGAMESO_API UTitleScreenWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	/** Builds the temporary layout without requiring a new map or binary asset. */
	virtual TSharedRef<SWidget> RebuildWidget() override;
	/** Places keyboard focus on the primary action. */
	virtual void NativeConstruct() override;
	/** Opens the existing multiplayer lobby menu. */
	UFUNCTION() void HandleStart();
	/** Exits the game through Unreal's standard quit handling. */
	UFUNCTION() void HandleQuit();
	/** Placeholder name until the final title is decided. */
	UPROPERTY(EditDefaultsOnly, Category="Title") FText GameTitle = FText::FromString(TEXT("DimHallow"));
	/** Disable to reveal the placed TitleCamera and the actual title map. */
	UPROPERTY(EditDefaultsOnly, Category="Title") bool bUseForestBackdrop = true;
	/** Optional settings panel visibility. */
	UFUNCTION() void HandleSettings();
	/** Cycles and saves the local graphics quality preset. */
	UFUNCTION() void HandleQuality();
	/** Toggles and saves vertical synchronization. */
	UFUNCTION() void HandleVSync();
	/** Refreshes the current settings labels. */
	void RefreshSettings();
	/** Local settings controls. */
	UPROPERTY(Transient) TObjectPtr<class UVerticalBox> SettingsPanel;
	/** Current quality preset label. */
	UPROPERTY(Transient) TObjectPtr<class UTextBlock> QualityLabel;
	/** Current vertical synchronization label. */
	UPROPERTY(Transient) TObjectPtr<class UTextBlock> VSyncLabel;
	/** Primary keyboard and mouse target. */
	UPROPERTY(Transient) TObjectPtr<class UButton> StartButton;
};
