#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"

class UTexture2D;

/** Animated loading mark: a thin ring with a turning arc, or a hairline with a sliding segment. */
class SLoadingIndicator : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SLoadingIndicator) : _bRing(true), _Size(FVector2D(40, 40)) {}
		/** Ring spinner when true, horizontal progress line when false. */
		SLATE_ARGUMENT(bool, bRing)
		/** Desired size; the line fills whatever width it is given. */
		SLATE_ARGUMENT(FVector2D, Size)
	SLATE_END_ARGS()

	/** Stores the style and repaints every frame. */
	void Construct(const FArguments& InArgs);
	/** Draws the animation from wall-clock time, so it also moves on the loading thread. */
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override;
	/** Returns the size given at construction. */
	virtual FVector2D ComputeDesiredSize(float) const override { return Size; }
private:
	/** Ring spinner when true, horizontal progress line when false. */
	bool bRing = true;
	/** Desired size. */
	FVector2D Size;
};

/**
 *  Full-screen Silent Fog loading screen, built from plain Slate so the movie player can draw it
 *  while the game thread is blocked by a map load
 */
class SLoadingScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLoadingScreen) : _bMapCard(false), _MapImage(nullptr) {}
		/** Short line under the spinner, or above the progress line on the map card. */
		SLATE_ARGUMENT(FText, Message)
		/** Shows the map card layout instead of the centered spinner. */
		SLATE_ARGUMENT(bool, bMapCard)
		/** Small label above the map name, such as MAP 01. */
		SLATE_ARGUMENT(FText, MapLabel)
		/** Map name shown in large type. */
		SLATE_ARGUMENT(FText, MapName)
		/** One line under the map name. */
		SLATE_ARGUMENT(FText, MapDescription)
		/** Map preview picture. An empty frame is drawn when null. */
		SLATE_ARGUMENT(UTexture2D*, MapImage)
	SLATE_END_ARGS()

	/** Builds the centered spinner layout or the map card layout. */
	void Construct(const FArguments& InArgs);
private:
	/** Centered spinner with the message below it. */
	TSharedRef<SWidget> MakeSimple(const FArguments& InArgs);
	/** Map picture on the left, name and description on the right, progress line along the bottom. */
	TSharedRef<SWidget> MakeMapCard(const FArguments& InArgs);

	/** Near-black screen fill. */
	FSlateColorBrush BackgroundBrush{FLinearColor(0.006f, 0.008f, 0.010f)};
	/** Faint hairline used for dividers. */
	FSlateColorBrush LineBrush{FLinearColor(0.72f, 0.73f, 0.66f, 0.32f)};
	/** Short ivory stroke beside the map name. */
	FSlateColorBrush AccentBrush{FLinearColor(0.86f, 0.85f, 0.78f)};
	/** Dark box with a hairline border around the map picture. */
	FSlateRoundedBoxBrush FrameBrush{FLinearColor(0.018f, 0.021f, 0.024f), 0.0f, FLinearColor(0.72f, 0.73f, 0.66f, 0.32f), 1.0f};
	/** Map picture, when the map has one. */
	FSlateBrush MapBrush;
};
