#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PlayerVoiceRowWidget.generated.h"

class APlayerState;
class USlider;
class UTextBlock;

/**
 *  One other player in the Tab menu's voice list: their name, a slider for how loud their voice plays here,
 *  and the volume beside it. Only changes what this machine hears
 */
UCLASS()
class DIMHALLOW_API UPlayerVoiceRowWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Shows the player and the volume picked for them. Call before the row is added to the screen */
	void Setup(APlayerState* InPlayer);

protected:

	/** Builds the name, slider and value */
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** Applies the volume while the slider moves */
	UFUNCTION() void HandleVolumeChanged(float Value);

	/** Saves the volume once the slider is let go */
	UFUNCTION() void HandleSliderReleased();

	/** Shows the volume as a percentage */
	void RefreshValue();

	/** Fills in the player's name and the volume picked for them */
	void ApplyPlayer();

	/** Player whose voice this row adjusts */
	TWeakObjectPtr<APlayerState> Player;

	UPROPERTY(Transient) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(Transient) TObjectPtr<USlider> VolumeSlider;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ValueText;
};
