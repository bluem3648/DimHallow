#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"
#include "Brushes/SlateDynamicImageBrush.h"

/** Full-screen studio logo shown once when the game starts: fades the logo in and out over black, then fades the black away. */
class SStudioSplash : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SStudioSplash)
		: _LogoHeight(540.0f), _FadeIn(1.0f), _Hold(2.0f), _FadeOut(1.0f), _Reveal(0.6f) {}
		/** Image file of the logo, with a transparent background. */
		SLATE_ARGUMENT(FString, LogoFile)
		/** Pixel size of the image file, for its aspect ratio. */
		SLATE_ARGUMENT(FVector2D, LogoPixelSize)
		/** Height of the logo on screen at 1080p. */
		SLATE_ARGUMENT(float, LogoHeight)
		/** Seconds the logo takes to appear. */
		SLATE_ARGUMENT(float, FadeIn)
		/** Seconds the logo stays fully visible. */
		SLATE_ARGUMENT(float, Hold)
		/** Seconds the logo takes to disappear. */
		SLATE_ARGUMENT(float, FadeOut)
		/** Seconds the black background takes to fade away and show the title. */
		SLATE_ARGUMENT(float, Reveal)
		/** Called once the splash has fully faded away. */
		SLATE_EVENT(FSimpleDelegate, OnFinished)
	SLATE_END_ARGS()

	/** Loads the logo and starts the animation. */
	void Construct(const FArguments& InArgs);
	/** Draws the black background and the logo at the current fade. */
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override;
	/** Fills whatever space it is given. */
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920, 1080); }
	/** Accepts focus so a key press can skip the splash. */
	virtual bool SupportsKeyboardFocus() const override { return true; }
	/** Any key skips ahead to the fade out. */
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent) override;
	/** A click skips ahead to the fade out. */
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent) override;
	/** True once the splash has fully faded away. */
	bool IsFinished() const { return bFinished; }
private:
	/** Advances the animation each frame and reports when it ends. */
	EActiveTimerReturnType Advance(double CurrentTime, float DeltaTime);
	/** Jumps to the start of the logo fade out, if it has not started yet. */
	void Skip();

	/** Logo image loaded from the file. */
	TSharedPtr<FSlateDynamicImageBrush> LogoBrush;
	/** Logo size on screen. */
	FVector2D LogoSize;
	/** Animation timings, in seconds. */
	float FadeIn = 1.0f, Hold = 2.0f, FadeOut = 1.0f, Reveal = 0.6f;
	/** Seconds since the splash appeared. */
	float Elapsed = 0.0f;
	/** Set when the animation has ended and OnFinished was called. */
	bool bFinished = false;
	/** Called once the splash has fully faded away. */
	FSimpleDelegate OnFinished;
};
