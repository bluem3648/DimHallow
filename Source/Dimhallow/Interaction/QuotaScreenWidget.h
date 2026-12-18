#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "QuotaScreenWidget.generated.h"

/**
 *  Screen of the quota monitor (AQuotaMonitor), drawn in code in the same phosphor green as the lobby's map monitor:
 *  the quota and how much of it is filled, where the keycard is, money paid into the room past the quota, and the time limit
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
