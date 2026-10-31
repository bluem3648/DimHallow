#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SurvivalHUDWidget.generated.h"

/**
 *  Local presentation of replicated health and stamina, with the microphone indicator, in gameplay maps.
 *  Health stays in the top left corner. Stamina appears under the middle of the screen only while it is being used up,
 *  with the microphone indicator above it
 */
UCLASS()
class GOGAMESO_API USurvivalHUDWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/** Health bar color when full, and when nearly empty. The bar turns from one to the other as health drops */
	UPROPERTY(EditDefaultsOnly, Category="HUD")
	FLinearColor FullHealthColor = FLinearColor(0.95f, 0.95f, 0.92f);
	UPROPERTY(EditDefaultsOnly, Category="HUD")
	FLinearColor LowHealthColor = FLinearColor(0.78f, 0.12f, 0.10f);

	/** How fast the stamina bar fades in and out, in changes per second */
	UPROPERTY(EditDefaultsOnly, Category="HUD", meta = (ClampMin = 0.1))
	float StaminaFadeSpeed = 6.0f;

protected:
	/** Creates the health bar and the stamina bar with the microphone indicator. */
	virtual TSharedRef<SWidget> RebuildWidget() override;
	/** Reads state without changing gameplay or network authority. */
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	/** Shown above the health bar while the player is downed or has escaped. */
	UPROPERTY(Transient) TObjectPtr<class UTextBlock> StatusText;
	/** Health meter in the top left corner. */
	UPROPERTY(Transient) TObjectPtr<class UProgressBar> HealthBar;
	/** Stamina comes from the horror character's replicated meter. */
	UPROPERTY(Transient) TObjectPtr<class UProgressBar> StaminaBar;
	/** Holds the stamina bar so it can fade without moving the microphone indicator. */
	UPROPERTY(Transient) TObjectPtr<class UWidget> StaminaGroup;
	/** Current opacity of the stamina bar, from 0 to 1. */
	float StaminaOpacity = 0.f;
};
