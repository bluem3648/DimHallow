#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QuotaScreenWidget.generated.h"

/**
 *  Screen of the quota board (AQuotaMonitor), drawn in code like a command post status board: a table of white glowing
 *  lines and text on dark glass with a column of status lamps on the right, laid out 2:1 for the console's 260 x 130 cm glass.
 *  It shows the quota and how much of it is filled, where the keycard is, money the round has paid into the room, the
 *  commission being worked on and the time limit
 */
UCLASS()
class DIMHALLOW_API UQuotaScreenWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	/** Size the screen is laid out at */
	static const FVector2D DrawSize;
protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
};
