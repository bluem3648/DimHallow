#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HitEffectWidget.generated.h"

/**
 *  Full screen overlay that flashes a colored vignette around the screen edges and fades it out.
 *  Paints itself with gradients, so it needs no widget blueprint or texture
 */
UCLASS()
class DIMHALLOW_API UHitEffectWidget : public UUserWidget
{
	GENERATED_BODY()

	/** Color of the vignette */
	FLinearColor EffectColor = FLinearColor::Red;

	/** Opacity at the screen edge at the moment of the flash */
	float MaxOpacity = 0.0f;

	/** Time the flash takes to fade out */
	float Duration = 0.0f;

	/** How far the vignette reaches in from each edge, as a fraction of the screen */
	float EdgeSize = 0.25f;

	/** World time at which the flash started */
	float StartTime = 0.0f;

public:

	/** Starts the flash over from full strength */
	void Play(const FLinearColor& InColor, float InMaxOpacity, float InDuration, float InEdgeSize);

	/** Returns the opacity at the screen edge right now, zero when no flash is playing */
	float GetCurrentOpacity() const;

protected:

	/** Paints the vignette */
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};
