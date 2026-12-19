#include "Variant_Horror/UI/DownedDarknessWidget.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

void UDownedDarknessWidget::SetDarkness(float InClearRadius, float InFeather, float InCenterOpacity)
{
	ClearRadius = FMath::Max(InClearRadius, 0.0f);
	Feather = FMath::Max(InFeather, 0.001f);
	CenterOpacity = FMath::Clamp(InCenterOpacity, 0.0f, 1.0f);
}

int32 UDownedDarknessWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const FVector2f Size = AllottedGeometry.GetLocalSize();
	if (Size.X <= 0.0f || Size.Y <= 0.0f || !FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
	{
		return LayerId;
	}
	++LayerId;

	// a round hole in the black: the clear middle, a soft band out to full black, and solid black past the screen corners
	const FVector2f Center = Size * 0.5f;
	const float HalfDiagonal = Center.Size();
	const float Inner = ClearRadius * HalfDiagonal;
	const float Outer = Inner + Feather * HalfDiagonal;
	const float Corner = FMath::Max(Outer, HalfDiagonal) + 4.0f;
	const float Tint = InWidgetStyle.GetColorAndOpacityTint().A;
	const FColor CenterColor = FLinearColor(0.0f, 0.0f, 0.0f, CenterOpacity * Tint).ToFColor(false);
	const FColor Black = FLinearColor(0.0f, 0.0f, 0.0f, Tint).ToFColor(false);

	const FSlateRenderTransform& Transform = AllottedGeometry.GetAccumulatedRenderTransform();
	const FVector2f TexCoord(0.5f, 0.5f);
	constexpr int32 Segments = 72;
	TArray<FSlateVertex> Verts;
	TArray<SlateIndex> Indexes;
	Verts.Reserve(1 + Segments * 3);
	Indexes.Reserve(Segments * 15);

	// vertex 0 is the middle; each segment then adds a point on the clear edge, the black edge and past the corner
	Verts.Add(FSlateVertex::Make(Transform, Center, TexCoord, CenterColor));
	for (int32 i = 0; i < Segments; ++i)
	{
		const float Angle = 2.0f * UE_PI * i / Segments;
		const FVector2f Dir(FMath::Cos(Angle), FMath::Sin(Angle));
		Verts.Add(FSlateVertex::Make(Transform, Center + Dir * Inner, TexCoord, CenterColor));
		Verts.Add(FSlateVertex::Make(Transform, Center + Dir * Outer, TexCoord, Black));
		Verts.Add(FSlateVertex::Make(Transform, Center + Dir * Corner, TexCoord, Black));
	}
	for (int32 i = 0; i < Segments; ++i)
	{
		const SlateIndex A = 1 + i * 3, B = 1 + ((i + 1) % Segments) * 3;
		// the middle, only drawn once it starts going dark
		if (CenterOpacity > 0.0f) Indexes.Append({ SlateIndex(0), A, B });
		// soft band and the solid black outside it
		for (SlateIndex Ring = 0; Ring < 2; ++Ring)
		{
			Indexes.Append({ SlateIndex(A + Ring), SlateIndex(A + Ring + 1), SlateIndex(B + Ring + 1) });
			Indexes.Append({ SlateIndex(A + Ring), SlateIndex(B + Ring + 1), SlateIndex(B + Ring) });
		}
	}

	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*White);
	FSlateDrawElement::MakeCustomVerts(OutDrawElements, LayerId, Handle, Verts, Indexes, nullptr, 0, 0);
	return LayerId;
}
