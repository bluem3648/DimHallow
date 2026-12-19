#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SurvivalHUDWidget.generated.h"

/**
 *  Local presentation of stamina and the player's state, with the microphone indicator, in gameplay maps.
 *  There is no health bar: any hit downs the player. The downed or escaped state shows in the top left corner.
 *  Stamina appears under the middle of the screen only while it is being used up, with the microphone indicator above it
 */
UCLASS()
class DIMHALLOW_API USurvivalHUDWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/** How fast the stamina bar fades in and out, in changes per second */
	UPROPERTY(EditDefaultsOnly, Category="HUD", meta = (ClampMin = 0.1))
	float StaminaFadeSpeed = 6.0f;

	/** Stamina bar colour while it can be used */
	UPROPERTY(EditDefaultsOnly, Category="HUD")
	FLinearColor StaminaColor = FLinearColor(0.92f, 0.92f, 0.87f);

	/** Colour of the stamina bar while it fills back up after running out */
	UPROPERTY(EditDefaultsOnly, Category="HUD")
	FLinearColor StaminaExhaustedColor = FLinearColor(0.85f, 0.32f, 0.27f);

	/** How fast the exhausted stamina bar pulses, in pulses per second */
	UPROPERTY(EditDefaultsOnly, Category="HUD", meta = (ClampMin = 0))
	float StaminaExhaustedPulse = 1.2f;

	/** Outer size of the ring crosshair in the middle of the screen, in screen pixels */
	UPROPERTY(EditDefaultsOnly, Category="HUD", meta = (ClampMin = 2))
	float CrosshairSize = 10.0f;

	/** Line width of the ring crosshair, in screen pixels */
	UPROPERTY(EditDefaultsOnly, Category="HUD", meta = (ClampMin = 0.5))
	float CrosshairThickness = 1.5f;

	/** Color and opacity of the ring crosshair */
	UPROPERTY(EditDefaultsOnly, Category="HUD")
	FLinearColor CrosshairColor = FLinearColor(0.92f, 0.92f, 0.87f, 0.8f);

	/** Grab hand shown in place of the ring crosshair while the player drags an item or pushes a cart */
	UPROPERTY(EditDefaultsOnly, Category="HUD")
	TSoftObjectPtr<class UTexture2D> GrabHandIcon = TSoftObjectPtr<class UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/SilentFog/T_Icon_grab_hand.T_Icon_grab_hand")));

	/** How see-through the grab hand is, 0 invisible to 1 solid */
	UPROPERTY(EditDefaultsOnly, Category="HUD", meta = (ClampMin = 0, ClampMax = 1))
	float GrabHandOpacity = 0.5f;

	/** Size of the grab hand in the middle of the screen, in screen pixels */
	UPROPERTY(EditDefaultsOnly, Category="HUD", meta = (ClampMin = 4))
	float GrabHandSize = 26.0f;

	/** How fast the room money fades in and out when walking into or out of a shelter. Higher is faster */
	UPROPERTY(EditDefaultsOnly, Category="HUD", meta = (ClampMin = 0.1))
	float ShelterMoneyFadeSpeed = 6.0f;

	/** Fill color of the health bar in the top left corner */
	UPROPERTY(EditDefaultsOnly, Category="HUD")
	FLinearColor HealthColor = FLinearColor(0.62f, 0.07f, 0.06f, 0.9f);

	/** Width and height of the health bar */
	UPROPERTY(EditDefaultsOnly, Category="HUD", meta = (ClampMin = 2))
	FVector2D HealthBarSize = FVector2D(220.0f, 8.0f);

protected:
	/** Creates the state line and the stamina bar with the microphone indicator. */
	virtual TSharedRef<SWidget> RebuildWidget() override;
	/** Reads state without changing gameplay or network authority. */
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	/** Shown in the top left corner while the player is downed or has escaped. */
	UPROPERTY(Transient) TObjectPtr<class UTextBlock> StatusText;
	/** The player's health in the top left corner, hidden while out of play */
	UPROPERTY(Transient) TObjectPtr<class UProgressBar> HealthBar;
	/** Stamina comes from the horror character's replicated meter. */
	UPROPERTY(Transient) TObjectPtr<class UProgressBar> StaminaBar;
	/** Holds the stamina bar so it can fade without moving the microphone indicator. */
	UPROPERTY(Transient) TObjectPtr<class UWidget> StaminaGroup;
	/** Current opacity of the stamina bar, from 0 to 1. */
	float StaminaOpacity = 0.f;
	/** The ring crosshair in the middle of the screen */
	UPROPERTY(Transient) TObjectPtr<class UImage> CrosshairImage;
	/** The grab hand, in the same place as the ring, shown while grabbing */
	UPROPERTY(Transient) TObjectPtr<class UImage> GrabHandImage;
	/** Room money in the top right corner, shown while the player stands in a shelter where the shop is. */
	UPROPERTY(Transient) TObjectPtr<class UWidget> ShelterMoneyGroup;
	UPROPERTY(Transient) TObjectPtr<class UTextBlock> ShelterMoneyText;
	/** Current opacity of the room money, from 0 to 1. */
	float ShelterMoneyOpacity = 0.f;
};
