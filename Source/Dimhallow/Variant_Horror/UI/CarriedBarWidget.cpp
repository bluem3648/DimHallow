#include "Variant_Horror/UI/CarriedBarWidget.h"
#include "DimhallowCharacter.h"
#include "Dimhallow.h"
#include "Monster/MonsterBase.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Rendering/DrawElements.h"

namespace
{
	/** Fixed pseudo random value in -1..1 for a point along the bar. Same every frame for the same Seed */
	float Scratch(float Seed)
	{
		const float A = FMath::Sin(Seed * 12.9898f) * 43758.5453f;
		return (A - FMath::FloorToFloat(A)) * 2.0f - 1.0f;
	}

	/** Smooth value noise: the same fixed values, but eased between so the line waves rather than jumps */
	float Wave(float X)
	{
		const float Whole = FMath::FloorToFloat(X);
		const float Part = X - Whole;
		return FMath::Lerp(Scratch(Whole), Scratch(Whole + 1.0f), Part * Part * (3.0f - 2.0f * Part));
	}

	/** Two octaves of it, which reads like a line drawn by a shaky hand rather than a sawtooth */
	float Crooked(float X)
	{
		return Wave(X) * 0.70f + Wave(X * 2.3f + 7.0f) * 0.30f;
	}
}

TSharedRef<SWidget> UCarriedBarWidget::RebuildWidget()
{
	// an empty canvas that fills the screen. The bar is drawn straight onto this widget's own
	// area in NativePaint, so nothing depends on a child's layout reporting a size
	WidgetTree->RootWidget = WidgetTree->ConstructWidget<UCanvasPanel>();
	// never collapse the root: a collapsed widget stops ticking and would never come back
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

void UCarriedBarWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);

	Clock += DeltaTime;

	const ADimhallowCharacter* Me = Cast<ADimhallowCharacter>(GetOwningPlayerPawn());
	const AMonsterBase* Captor = Me ? Cast<AMonsterBase>(Me->GetCaptor()) : nullptr;
	const float Was = Remaining;
	Remaining = Captor ? Captor->GetHeldProgress() : -1.0f;

	if ((Was < 0.0f) != (Remaining < 0.0f))
	{
		UE_LOG(LogDimhallow, Log, TEXT("[CarriedBar] pawn=%s captor=%s remaining=%.2f"),
			*GetNameSafe(Me), *GetNameSafe(Captor), Remaining);
	}

	if (Remaining < 0.0f)
	{
		Shown = -1.0f;
		return;
	}

	// the first frame snaps, after that it eases, so a late network update doesn't jump the bar
	Shown = Shown < 0.0f ? Remaining : FMath::FInterpTo(Shown, Remaining, DeltaTime, 9.0f);
}

int32 UCarriedBarWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	int32 Top = Super::NativePaint(Args, Geometry, CullingRect, Elements, Layer, Style, bEnabled);

	if (Shown < 0.0f)
	{
		return Top;
	}

	// the bar's own rectangle, placed by hand in this widget's area: centred, up from the bottom
	const FVector2D Screen = Geometry.GetLocalSize();
	const FVector2D Size = BarSize;

	if (Screen.X <= 1.0f || Screen.Y <= 1.0f || Size.X <= 1.0f || Size.Y <= 1.0f)
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[CarriedBar] nothing to paint into: screen %s bar %s"),
			*Screen.ToString(), *Size.ToString());
		return Top;
	}

	const FVector2D Origin((Screen.X - Size.X) * 0.5f, Screen.Y - BottomMargin - Size.Y);

	const FLinearColor Tint = Style.GetColorAndOpacityTint();
	const int32 Count = FMath::Max(Segments, 6);
	const float Middle = Size.Y * 0.5f;
	// the whole line creeps along slowly, so the crookedness breathes instead of sitting dead still
	const float Drift = Clock * DriftRate;

	auto Local = [&Origin](float X, float Y)
	{
		return Origin + FVector2D(X, Y);
	};

	auto Stroke = [&](const FVector2D& From, const FVector2D& To, const FLinearColor& Colour, float Thickness)
	{
		TArray<FVector2D> Points = { From, To };
		FSlateDrawElement::MakeLines(Elements, ++Top, Geometry.ToPaintGeometry(), Points,
			ESlateDrawEffect::None, Colour * Tint, true, Thickness);
	};

	// where the spine of the bar sits at this point along it, and how thick the band is there.
	// the seeds advance slowly along the bar, so it waves a few times over its whole length
	// rather than once per segment, which would read as a sawtooth
	auto SpineY = [&](int32 I)
	{
		return Middle + Crooked(I * 0.16f + Drift) * Wobble;
	};
	auto Thick = [&](int32 I)
	{
		const float Vary = 1.0f + Crooked(I * 0.11f + 53.0f + Drift * 0.5f) * ThicknessVary;
		return FMath::Max(Size.Y * 0.52f * Vary, 2.0f);
	};

	// the band itself, segment by segment, so both the line and its weight stray
	const float HeadAt = Size.X * FMath::Clamp(Shown, 0.0f, 1.0f);

	for (int32 I = 0; I < Count; ++I)
	{
		const float X0 = Size.X * I / Count;
		const float X1 = Size.X * (I + 1) / Count;
		const FVector2D A = Local(X0, SpineY(I));
		const FVector2D B = Local(X1, SpineY(I + 1));
		// a segment straddling the head is drawn in both inks, split at the head
		if (X1 <= HeadAt || X0 >= HeadAt)
		{
			Stroke(A, B, X1 <= HeadAt ? FillColor : SpentColor, Thick(I));
		}
		else
		{
			const float Share = (HeadAt - X0) / FMath::Max(X1 - X0, KINDA_SMALL_NUMBER);
			const FVector2D Split = A + (B - A) * Share;
			Stroke(A, Split, FillColor, Thick(I));
			Stroke(Split, B, SpentColor, Thick(I));
		}
	}

	// a scratched outline, drawn with its own wobble so it never lines up with the band
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float Away = Side == 0 ? -1.0f : 1.0f;

		for (int32 I = 0; I < Count; ++I)
		{
			const float X0 = Size.X * I / Count;
			const float X1 = Size.X * (I + 1) / Count;
			auto EdgeY = [&](int32 J)
			{
				return SpineY(J) + Away * (Thick(J) * 0.5f + 3.0f + Crooked(J * 0.19f + Side * 31.0f + Drift) * 2.0f);
			};
			Stroke(Local(X0, EdgeY(I)), Local(X1, EdgeY(I + 1)), OutlineColor, 1.6f);
		}
	}

	// the head of the bar: a short upright scratch that shudders once the time is nearly up
	const float Panic = PanicBelow > 0.0f ? FMath::Clamp(1.0f - Shown / PanicBelow, 0.0f, 1.0f) : 0.0f;
	const float Jitter = Panic * Scratch(FMath::RoundToFloat(Clock * 26.0f)) * 5.0f;
	const int32 HeadSeg = FMath::Clamp(FMath::RoundToInt(Shown * Count), 0, Count);
	const float HeadY = SpineY(HeadSeg) + Jitter;
	const float HeadHalf = Thick(HeadSeg) * 0.5f + 7.0f;
	Stroke(Local(HeadAt, HeadY - HeadHalf), Local(HeadAt + Jitter * 0.4f, HeadY + HeadHalf), HeadColor, 3.0f);

	return Top;
}
