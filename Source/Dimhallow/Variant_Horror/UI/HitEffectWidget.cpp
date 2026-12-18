#include "Variant_Horror/UI/HitEffectWidget.h"
#include "Engine/World.h"
#include "Rendering/DrawElements.h"

void UHitEffectWidget::Play(const FLinearColor& InColor, float InMaxOpacity, float InDuration, float InEdgeSize)
{
	EffectColor = InColor;
	MaxOpacity = InMaxOpacity;
	Duration = InDuration;
	EdgeSize = InEdgeSize;

	StartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
}

float UHitEffectWidget::GetCurrentOpacity() const
{
	const UWorld* World = GetWorld();

	if (!World || Duration <= 0.0f || MaxOpacity <= 0.0f)
	{
		return 0.0f;
	}

	const float Elapsed = World->GetTimeSeconds() - StartTime;

	return MaxOpacity * FMath::Clamp(1.0f - Elapsed / Duration, 0.0f, 1.0f);
}

int32 UHitEffectWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const float Opacity = GetCurrentOpacity();

	if (Opacity <= 0.0f)
	{
		return LayerId;
	}

	++LayerId;

	const FVector2f ScreenSize = AllottedGeometry.GetLocalSize();
	const FVector2f Edge = ScreenSize * FMath::Clamp(EdgeSize, 0.0f, 0.5f);

	// full color at the screen edge, fading to nothing towards the middle
	const FLinearColor Outer(EffectColor.R, EffectColor.G, EffectColor.B, Opacity);
	const FLinearColor Mid(EffectColor.R, EffectColor.G, EffectColor.B, Opacity * 0.3f);
	const FLinearColor Inner(EffectColor.R, EffectColor.G, EffectColor.B, 0.0f);

	// draws one edge strip. Vertical orientation runs the gradient left to right, horizontal top to bottom
	auto DrawEdge = [&](const FVector2f& Position, const FVector2f& Size, EOrientation Orientation, bool bOuterFirst)
	{
		const float Length = (Orientation == Orient_Vertical) ? Size.X : Size.Y;
		const FVector2D Axis = (Orientation == Orient_Vertical) ? FVector2D(1.0, 0.0) : FVector2D(0.0, 1.0);

		TArray<FSlateGradientStop> Stops;
		Stops.Emplace(Axis * 0.0, bOuterFirst ? Outer : Inner);
		Stops.Emplace(Axis * (Length * (bOuterFirst ? 0.45f : 0.55f)), Mid);
		Stops.Emplace(Axis * Length, bOuterFirst ? Inner : Outer);

		FSlateDrawElement::MakeGradient(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Position)), Stops, Orientation);
	};

	// left, right, top, bottom. The strips overlap in the corners, which makes them a little stronger
	DrawEdge(FVector2f(0.0f, 0.0f), FVector2f(Edge.X, ScreenSize.Y), Orient_Vertical, true);
	DrawEdge(FVector2f(ScreenSize.X - Edge.X, 0.0f), FVector2f(Edge.X, ScreenSize.Y), Orient_Vertical, false);
	DrawEdge(FVector2f(0.0f, 0.0f), FVector2f(ScreenSize.X, Edge.Y), Orient_Horizontal, true);
	DrawEdge(FVector2f(0.0f, ScreenSize.Y - Edge.Y), FVector2f(ScreenSize.X, Edge.Y), Orient_Horizontal, false);

	return LayerId;
}
