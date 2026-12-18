#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "BloodOverlayWidget.generated.h"

/**
 *  Full screen blood soaked in from the edges of the view, with spatter.
 *  The stronger it is, the further in it creeps and the more it shows. Paints a texture itself, so it needs no widget blueprint
 */
UCLASS()
class DIMHALLOW_API UBloodOverlayWidget : public UUserWidget
{
	GENERATED_BODY()

	/** How strong the blood is right now, 0 to 1 */
	float Amount = 0.0f;

	/** How strongly the whole view is washed red right now, 0 to 1 */
	float Wash = 0.0f;

	/** Plain brush the wash is painted with */
	FSlateBrush WashBrush;

	/** The blood texture, stretched over the screen */
	FSlateBrush Brush;

	/** Keeps the texture loaded */
	UPROPERTY(Transient)
	TObjectPtr<class UTexture2D> Texture;

public:

	/** Loads the blood texture */
	virtual void NativeConstruct() override;

	/** Sets how strong the blood is, 0 to 1 */
	void SetAmount(float InAmount) { Amount = FMath::Clamp(InAmount, 0.0f, 1.0f); }

	/** How strong the blood is right now */
	float GetAmount() const { return Amount; }

	/** Sets how strongly the whole view is washed red, 0 to 1 */
	void SetWash(float InWash) { Wash = FMath::Clamp(InWash, 0.0f, 1.0f); }

protected:

	/** Paints the blood */
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};
