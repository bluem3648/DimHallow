#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DownedDarknessWidget.generated.h"

/**
 *  Full screen overlay for a downed player: black closes in from the edges as a soft circle, and the clear middle
 *  shrinks until the whole view is black when the time to be revived runs out. Painted as a mesh, so it needs no texture
 */
UCLASS()
class DIMHALLOW_API UDownedDarknessWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/**
	 *  Sets how far the darkness has closed in.
	 *  @param InClearRadius	Radius of the clear middle, as a share of half the screen diagonal (1 reaches the corners)
	 *  @param InFeather		Width of the soft band between clear and black, in the same units
	 *  @param InCenterOpacity	Darkness over the clear middle itself, 0 to 1; 1 makes the whole view black
	 */
	void SetDarkness(float InClearRadius, float InFeather, float InCenterOpacity);

protected:

	/** Paints the ring of darkness */
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:

	/** Radius of the clear middle, as a share of half the screen diagonal */
	float ClearRadius = 1.0f;

	/** Width of the soft band, as a share of half the screen diagonal */
	float Feather = 0.4f;

	/** Darkness over the clear middle */
	float CenterOpacity = 0.0f;
};
