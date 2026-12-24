#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "HAL/CriticalSection.h"

class UTexture2D;

/**
 *  Loading progress shared by the game thread, which reports it, and the loading screens, which draw it.
 *  The movie player draws on its own thread while a map load blocks the game thread, so every access is locked
 */
class FLoadingProgress
{
public:
	/** Raises the progress the bar moves toward, 0 to 1. It never goes back down */
	void SetTarget(float Value);
	/** While the game thread is blocked by a map load, lets the bar estimate its own progress between From and To. */
	void BeginEstimate(float From, float To);
	/** Stops estimating, keeping what the estimate had reached. */
	void EndEstimate();
	/** Moves the shown progress toward the target for this frame and returns it. Called while painting */
	float Advance(double Now);
	/** Progress shown on the last painted frame. */
	float GetShown() const;
private:
	/** Estimated progress at Now while estimating, otherwise 0. Call with the lock held */
	float EstimateAt(double Now) const;

	mutable FCriticalSection Lock;
	float Target = 0.0f;
	float Shown = 0.0f;
	double LastAdvance = 0.0;
	bool bEstimating = false;
	double EstimateStart = 0.0;
	float EstimateFrom = 0.0f;
	float EstimateTo = 0.0f;
};

/** Thin ring with a turning arc. */
class SLoadingIndicator : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SLoadingIndicator) : _Size(FVector2D(40, 40)) {}
		/** Desired size. */
		SLATE_ARGUMENT(FVector2D, Size)
	SLATE_END_ARGS()

	/** Stores the size and repaints every frame. */
	void Construct(const FArguments& InArgs);
	/** Draws the animation from wall-clock time, so it also moves on the loading thread. */
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override;
	/** Returns the size given at construction. */
	virtual FVector2D ComputeDesiredSize(float) const override { return Size; }
private:
	/** Desired size. */
	FVector2D Size;
};

/** Hairline track with an ivory fill for the loading progress. */
class SLoadingProgressBar : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SLoadingProgressBar) {}
		/** Progress to draw. */
		SLATE_ARGUMENT(TSharedPtr<FLoadingProgress>, Progress)
	SLATE_END_ARGS()

	/** Stores the progress and repaints every frame. */
	void Construct(const FArguments& InArgs);
	/** Advances and draws the shown progress. */
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override;
	/** Fills whatever width it is given. */
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(100, 4); }
private:
	/** Progress to draw. */
	TSharedPtr<FLoadingProgress> Progress;
};

/**
 *  Full-screen Silent Fog loading screen, built from plain Slate so the movie player can draw it
 *  while the game thread is blocked by a map load
 */
class SLoadingScreen : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLoadingScreen) : _bMapCard(false), _MapImage(nullptr), _TipInterval(5.0f) {}
		/** Short line under the spinner, or above the progress bar on the map card. */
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
		/** Progress shown by the bar and the percentage along the bottom. */
		SLATE_ARGUMENT(TSharedPtr<FLoadingProgress>, Progress)
		/** Hints shown one at a time above the progress bar, in random order. None hides the line */
		SLATE_ARGUMENT(TArray<FText>, Tips)
		/** Seconds each hint stays */
		SLATE_ARGUMENT(float, TipInterval)
	SLATE_END_ARGS()

	/** Builds the centered spinner layout or the map card layout. */
	void Construct(const FArguments& InArgs);
private:
	/** Centered spinner with the message below it. */
	TSharedRef<SWidget> MakeSimple(const FArguments& InArgs);
	/** Map picture on the left, name and description on the right. */
	TSharedRef<SWidget> MakeMapCard(const FArguments& InArgs);
	/** Progress bar along the bottom with the percentage above its right end, and optionally the message at the left. */
	TSharedRef<SWidget> MakeProgressRow(const FText& LeftText);

	/** Progress shown along the bottom. */
	TSharedPtr<FLoadingProgress> Progress;
	/** Hints in the order they are shown, shuffled when the screen is built */
	TArray<FText> Tips;
	/** Seconds each hint stays */
	float TipInterval = 5.0f;
	/** Wall-clock time the screen was built, so the hint also changes on the loading thread */
	double TipStart = 0.0;
	/** Near-black screen fill, the same tone as the settings panel. */
	FSlateColorBrush BackgroundBrush{FLinearColor(0.003f, 0.004f, 0.0045f)};
	/** Faint hairline used for dividers. */
	FSlateColorBrush LineBrush{FLinearColor(0.72f, 0.73f, 0.66f, 0.32f)};
	/** Short ivory stroke beside the map name. */
	FSlateColorBrush AccentBrush{FLinearColor(0.86f, 0.85f, 0.78f)};
	/** Dark box with a hairline border around the map picture. */
	FSlateRoundedBoxBrush FrameBrush{FLinearColor(0.005f, 0.006f, 0.007f), 0.0f, FLinearColor(0.72f, 0.73f, 0.66f, 0.32f), 1.0f};
	/** Map picture, when the map has one. */
	FSlateBrush MapBrush;
};
