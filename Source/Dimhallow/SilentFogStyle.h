#pragma once

#include "CoreMinimal.h"
#include "Fonts/CompositeFont.h"
#include "Styling/SlateTypes.h"
#include "Misc/Paths.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Rendering/DrawElements.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Slider.h"
#include "Sound/SoundBase.h"

/** Shared packaged typefaces and ink colors for the Silent Fog UI. */
namespace SilentFog
{
	inline const FLinearColor Ivory(0.86f, 0.85f, 0.78f);
	inline const FLinearColor Muted(0.58f, 0.61f, 0.58f);
	inline const FLinearColor Line(0.72f, 0.73f, 0.66f, 0.32f);
	/** Warm parchment accent used for arrows, section names and other highlights. */
	inline const FLinearColor Ember(0.86f, 0.74f, 0.55f);
	/** Near-black panel fill (about #0a0d0e on screen). */
	inline const FLinearColor Ink(0.003f, 0.004f, 0.0045f);
	/** Faded red ink for warnings and actions that end something. */
	inline const FLinearColor RedInk(0.58f, 0.26f, 0.17f);

	/** Square near-black panel with a faint parchment hairline, used by the settings, lobby and voice panels. */
	inline FSlateRoundedBoxBrush PanelBrush(float Opacity = 0.96f)
	{
		return FSlateRoundedBoxBrush(Ink.CopyWithNewOpacity(Opacity), 0.f, Ember.CopyWithNewOpacity(0.16f), 1.f);
	}

	/** Soft click when a button is pressed, and optionally a faint tick when the mouse moves onto it. */
	inline void ApplyButtonSounds(FButtonStyle& Style, bool bHoverTick = true)
	{
		// 스타일이 사운드를 잡고 있으므로 매번 찾아도 처음 한 번만 실제로 불러옵니다.
		if (USoundBase* Click = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/UI/UI_Click.UI_Click")))
			Style.PressedSlateSound.SetResourceObject(Click);
		if (bHoverTick)
			if (USoundBase* Hover = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/UI/SW_UIHover.SW_UIHover")))
				Style.HoveredSlateSound.SetResourceObject(Hover);
	}

	/** Hairline slider bar with a small upright tick as its handle. */
	inline void StyleThinSlider(USlider* Slider)
	{
		if (!Slider) return;
		FSliderStyle Style = Slider->GetWidgetStyle();
		const FSlateColorBrush Bar(FLinearColor::White);
		Style.NormalBarImage = Style.HoveredBarImage = Style.DisabledBarImage = Bar;
		Style.BarThickness = 1.f;
		FSlateColorBrush Thumb(FLinearColor::White);
		Thumb.ImageSize = FVector2D(3, 15);
		Style.NormalThumbImage = Style.HoveredThumbImage = Style.DisabledThumbImage = Thumb;
		Slider->SetWidgetStyle(Style);
		Slider->SetSliderBarColor(Ivory.CopyWithNewOpacity(0.28f));
		Slider->SetSliderHandleColor(Ember);
	}

	/** Text this size and up (headings) is set in the bold weight; smaller text in the regular weight. */
	inline constexpr int32 BoldFontSize = 22;

	/** NanumSquare in one weight (L, R, B or EB), loaded from the staged UI font directory. */
	inline TSharedPtr<const FCompositeFont> NanumSquare(const TCHAR* Weight)
	{
		return MakeShared<FCompositeFont>(FName(TEXT("Regular")),
			FPaths::ProjectContentDir() / FString::Printf(TEXT("UI/Fonts/NanumSquare%s.ttf"), Weight), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	}

	/** Korean and Latin UI and HUD text (NanumSquare): regular for body text, bold for headings. */
	inline FSlateFontInfo Font(int32 Size)
	{
		static TSharedPtr<const FCompositeFont> Regular = NanumSquare(TEXT("R"));
		static TSharedPtr<const FCompositeFont> Bold = NanumSquare(TEXT("B"));
		return FSlateFontInfo(Size >= BoldFontSize ? Bold : Regular, Size);
	}

	/**
	 *  Numbers, money, English captions and ‹ › marks (NanumSquare bold).
	 *  Scaled down a little: callers' sizes were picked for Cormorant Garamond, which draws much smaller for its point size
	 */
	inline FSlateFontInfo LatinFont(int32 Size)
	{
		static TSharedPtr<const FCompositeFont> Bold = NanumSquare(TEXT("B"));
		return FSlateFontInfo(Bold, FMath::Max(1, FMath::RoundToInt32(Size * 0.85f)));
	}

	/** Latin-only old map serif (IM Fell English), for the field map's compass, grid letters and scale. */
	inline FSlateFontInfo OldMapFont(int32 Size)
	{
		static TSharedPtr<const FCompositeFont> Typeface = MakeShared<FCompositeFont>(FName(TEXT("Regular")),
			FPaths::ProjectContentDir() / TEXT("UI/Fonts/IMFellEnglish-Regular.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		return FSlateFontInfo(Typeface, Size);
	}

	namespace Detail
	{
		/** Samples a cubic bezier into Out, skipping the first point, which the previous segment already added. */
		inline void AddCubic(TArray<FVector2D>& Out, FVector2D P0, FVector2D C0, FVector2D C1, FVector2D P1, int32 Steps = 10)
		{
			for (int32 s = 1; s <= Steps; ++s)
			{
				const double T = double(s) / Steps, U = 1.0 - T;
				Out.Add(U * U * U * P0 + 3 * U * U * T * C0 + 3 * U * T * T * C1 + T * T * T * P1);
			}
		}

		/** Keeps the part of a polyline left of MaxX, so a stroke looks like it is being scratched in. */
		inline TArray<FVector2D> ClipToX(const TArray<FVector2D>& In, double MaxX)
		{
			TArray<FVector2D> Out;
			for (int32 i = 0; i < In.Num(); ++i)
			{
				if (In[i].X <= MaxX) { Out.Add(In[i]); continue; }
				if (i > 0 && In[i - 1].X < MaxX) Out.Add(FMath::Lerp(In[i - 1], In[i], (MaxX - In[i - 1].X) / (In[i].X - In[i - 1].X)));
				break;
			}
			return Out;
		}

		/** Draws a polyline given in design units, scaled and offset into Geometry's local space. */
		inline void DrawStroke(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, FVector2D Origin, float Scale,
			const TArray<FVector2D>& Points, const FLinearColor& Color, float Thickness)
		{
			if (Points.Num() < 2 || Color.A <= 0.f) return;
			TArray<FVector2D> Scaled = Points;
			for (FVector2D& P : Scaled) P *= Scale;
			FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(FVector2D(1, 1), FSlateLayoutTransform(Origin)),
				Scaled, ESlateDrawEffect::None, Color, true, Thickness * Scale);
		}
	}

	/**
	 *  Hand-drawn, slightly wavy arrow pointing right (28 x 14 design units), with two scratch marks under its shaft.
	 *  Reveal 0..1 scratches it in from the left; the head fades in at the end
	 */
	inline void DrawScratchArrow(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, FVector2D Origin, float Scale,
		const FLinearColor& Color, float Reveal)
	{
		static const TArray<FVector2D> Shaft = []
		{
			TArray<FVector2D> P = { FVector2D(1, 8) };
			Detail::AddCubic(P, FVector2D(1, 8), FVector2D(6, 6.5), FVector2D(11, 8.5), FVector2D(16, 6.8));
			Detail::AddCubic(P, FVector2D(16, 6.8), FVector2D(21, 5.1), FVector2D(22, 6.4), FVector2D(25, 7));
			return P;
		}();
		static const TArray<FVector2D> Head = { FVector2D(19, 2.2), FVector2D(25.5, 7), FVector2D(18.6, 11.6) };
		static const TArray<FVector2D> Scratch1 = { FVector2D(4, 9.5), FVector2D(9, 8.6) };
		static const TArray<FVector2D> Scratch2 = { FVector2D(12, 8.2), FVector2D(15, 7.6) };
		if (Reveal <= 0.01f) return;
		const double MaxX = 28.0 * Reveal;
		FLinearColor Faint = Color; Faint.A *= 0.6f;
		Detail::DrawStroke(Out, Layer, Geometry, Origin, Scale, Detail::ClipToX(Shaft, MaxX), Color, 1.6f);
		Detail::DrawStroke(Out, Layer, Geometry, Origin, Scale, Detail::ClipToX(Scratch1, MaxX), Faint, 0.7f);
		Detail::DrawStroke(Out, Layer, Geometry, Origin, Scale, Detail::ClipToX(Scratch2, MaxX), Faint, 0.7f);
		if (Reveal > 0.75f)
		{
			FLinearColor HeadColor = Color; HeadColor.A *= (Reveal - 0.75f) / 0.25f;
			Detail::DrawStroke(Out, Layer, Geometry, Origin, Scale, Head, HeadColor, 1.6f);
		}
	}

	/** Hand-drawn underline (120 x 8 design units) with two faint scratches, stretched to Width. */
	inline void DrawScratchUnderline(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, FVector2D Origin, float Width,
		const FLinearColor& Color)
	{
		static const TArray<FVector2D> Stroke = []
		{
			TArray<FVector2D> P = { FVector2D(1, 5) };
			Detail::AddCubic(P, FVector2D(1, 5), FVector2D(20, 3), FVector2D(38, 6), FVector2D(60, 4), 14);
			Detail::AddCubic(P, FVector2D(60, 4), FVector2D(82, 2), FVector2D(95, 3), FVector2D(118, 4.5), 14);
			return P;
		}();
		static const TArray<FVector2D> Scratch1 = { FVector2D(14, 6.5), FVector2D(40, 5.8) };
		static const TArray<FVector2D> Scratch2 = { FVector2D(70, 5.4), FVector2D(88, 5) };
		const float Scale = Width / 120.f;
		FLinearColor Faint = Color; Faint.A *= 0.6f;
		Detail::DrawStroke(Out, Layer, Geometry, Origin, Scale, Stroke, Color, 1.2f / Scale);
		Detail::DrawStroke(Out, Layer, Geometry, Origin, Scale, Scratch1, Faint, 0.6f / Scale);
		Detail::DrawStroke(Out, Layer, Geometry, Origin, Scale, Scratch2, Faint, 0.6f / Scale);
	}

	/** Draws short L-shaped marks on the four corners of a Size box at Origin, like the corners of an old photo frame. */
	inline void DrawCornerMarks(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, FVector2D Origin, FVector2D Size,
		float Length, const FLinearColor& Color)
	{
		const FVector2D Corners[] = { Origin, Origin + FVector2D(Size.X, 0), Origin + FVector2D(0, Size.Y), Origin + Size };
		const FVector2D Dirs[] = { FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1) };
		for (int32 i = 0; i < 4; ++i)
		{
			const TArray<FVector2D> Mark = { Corners[i] + FVector2D(0, Dirs[i].Y * Length), Corners[i], Corners[i] + FVector2D(Dirs[i].X * Length, 0) };
			Detail::DrawStroke(Out, Layer, Geometry, FVector2D::ZeroVector, 1.f, Mark, Color, 1.2f);
		}
	}

	/** Preserve designer sizes while giving blueprint labels the same typeface. */
	inline void ApplyTypography(UWidgetTree* Tree)
	{
		if (!Tree) return;
		Tree->ForEachWidget([](UWidget* Widget)
		{
			if (auto* Text = Cast<UTextBlock>(Widget))
			{
				Text->SetFont(Font(Text->GetFont().Size));
				Text->SetColorAndOpacity(Ivory);
				Text->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.85f));
				Text->SetShadowOffset(FVector2D(1, 1));
			}
		});
	}
}
