#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "MicrophoneIndicatorWidget.generated.h"

/**
 *  Microphone icon that turns from gray to white while the player's microphone picks up sound.
 *  The icon is drawn in code, so it stays sharp at any size. A slash is drawn over it while voice chat hasn't been set up
 */
UCLASS()
class DIMHALLOW_API UMicrophoneIndicatorWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** When set, the icon is only shown while the player is in a multiplayer room. Set before the widget is added to the screen */
	UPROPERTY(EditDefaultsOnly, Category="Microphone")
	bool bOnlyInRoom = false;

	/** Size of the icon on screen */
	UPROPERTY(EditDefaultsOnly, Category="Microphone", meta = (ClampMin = 8))
	FVector2D IconSize = FVector2D(36.0, 48.0);

	/** Microphone level, from 0 to 1, at which the icon is fully lit. Quieter sound lights it partly */
	UPROPERTY(EditDefaultsOnly, Category="Microphone", meta = (ClampMin = 0.001, ClampMax = 1))
	float FullLevel = 0.15f;

	/** How fast the light comes on and fades out, in changes per second */
	UPROPERTY(EditDefaultsOnly, Category="Microphone", meta = (ClampMin = 0.1))
	float LightUpSpeed = 20.0f;
	UPROPERTY(EditDefaultsOnly, Category="Microphone", meta = (ClampMin = 0.1))
	float FadeSpeed = 6.0f;

	/** Icon color while quiet, and while the player talks */
	UPROPERTY(EditDefaultsOnly, Category="Microphone")
	FLinearColor IdleColor = FLinearColor(0.22f, 0.22f, 0.22f, 0.75f);
	UPROPERTY(EditDefaultsOnly, Category="Microphone")
	FLinearColor LitColor = FLinearColor(1.0f, 1.0f, 1.0f, 1.0f);

	/** Color of the slash drawn while voice chat hasn't been set up */
	UPROPERTY(EditDefaultsOnly, Category="Microphone")
	FLinearColor OffColor = FLinearColor(0.80f, 0.32f, 0.26f, 0.9f);

protected:

	/** Gives the widget the icon's size */
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** Follows the microphone level and the room state */
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

	/** Draws the glow, the microphone and, when off, the slash */
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:

	/** How lit the icon is, from 0 to 1, smoothed over time */
	float LitAmount = 0.0f;

	/** Set once voice chat has a microphone */
	bool bRecording = false;

	/** White rounded shape tinted when drawn */
	FSlateRoundedBoxBrush CapsuleBrush = FSlateRoundedBoxBrush(FLinearColor::White, 6.0f);
};
