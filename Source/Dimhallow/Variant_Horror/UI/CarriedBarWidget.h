#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CarriedBarWidget.generated.h"

/**
 *  Bar shown while a monster is carrying this player off, draining until it sets them down.
 *  Drawn by hand as a crooked band of ink rather than a clean rectangle, so it reads as
 *  something scratched onto the screen. The wobble is fixed per point along the bar and only
 *  drifts slowly, or it would crawl like static
 */
UCLASS()
class DIMHALLOW_API UCarriedBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Size of the drawn bar */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carried UI")
	FVector2D BarSize = FVector2D(430.0f, 44.0f);

	/** How far above the bottom of the screen it sits */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carried UI", meta=(ClampMin=0))
	float BottomMargin = 150.0f;

protected:

	/** Ink the remaining time is drawn in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carried UI")
	FLinearColor FillColor = FLinearColor(0.33f, 0.60f, 0.24f);

	/** Ink the run-down part is drawn in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carried UI")
	FLinearColor SpentColor = FLinearColor(0.10f, 0.11f, 0.10f, 0.85f);

	/** Ink of the scratched outline around the whole bar */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carried UI")
	FLinearColor OutlineColor = FLinearColor(0.72f, 0.73f, 0.66f, 0.30f);

	/** Ink of the head of the bar, which flicks about as the time runs out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carried UI")
	FLinearColor HeadColor = FLinearColor(0.70f, 0.24f, 0.16f);

	/** How many segments the crooked line is drawn from. More is smoother and less hand drawn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carried UI", meta=(ClampMin=6, ClampMax=80))
	int32 Segments = 26;

	/** How far the spine of the bar strays from level */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carried UI", meta=(ClampMin=0))
	float Wobble = 5.0f;

	/** How much the thickness of the band varies along its length, as a share of the bar height */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carried UI", meta=(ClampMin=0, ClampMax=0.9))
	float ThicknessVary = 0.26f;

	/** How fast the crooked line drifts. Slow, or the bar crawls */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carried UI", meta=(ClampMin=0))
	float DriftRate = 0.35f;

	/** Below this much time left the head of the bar starts to shudder */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Carried UI", meta=(ClampMin=0, ClampMax=1))
	float PanicBelow = 0.22f;

	//~Begin UUserWidget interface
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	//~End UUserWidget interface

	/** How much of the carry is left, 1 down to 0. Negative while nothing is carrying us */
	float Remaining = -1.0f;

	/** Eased copy of Remaining, so the bar slides rather than stepping with the network */
	float Shown = -1.0f;

	/** Clock the drift and the shudder run on */
	float Clock = 0.0f;
};
