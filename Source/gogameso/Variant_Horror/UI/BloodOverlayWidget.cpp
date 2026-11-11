#include "Variant_Horror/UI/BloodOverlayWidget.h"
#include "Engine/Texture2D.h"
#include "Rendering/DrawElements.h"

void UBloodOverlayWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (!Texture)
	{
		Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Textures/T_BloodVignette.T_BloodVignette"));
	}
	Brush.SetResourceObject(Texture);
	Brush.DrawAs = ESlateBrushDrawType::Image;
	WashBrush.DrawAs = ESlateBrushDrawType::Image;
	WashBrush.TintColor = FSlateColor(FLinearColor::White);
}

int32 UBloodOverlayWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	// the whole view washed the same dark red as the blood, under it
	if (Wash > KINDA_SMALL_NUMBER)
	{
		++LayerId;
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), &WashBrush, ESlateDrawEffect::None, FLinearColor(0.32f, 0.008f, 0.015f, Wash));
	}

	if (Amount <= KINDA_SMALL_NUMBER || !Texture)
	{
		return LayerId;
	}

	++LayerId;

	// weak blood sits out at the very edges: the picture is drawn larger than the screen, centred, so only its outer soak shows.
	// As it grows the picture shrinks to the screen and the blood creeps in
	const FVector2f ScreenSize = AllottedGeometry.GetLocalSize();
	const float Spread = FMath::Lerp(1.45f, 1.0f, FMath::SmoothStep(0.0f, 1.0f, Amount));
	const FVector2f Size = ScreenSize * Spread;
	const FVector2f Position = (ScreenSize - Size) * 0.5f;
	const FLinearColor Tint(1.0f, 1.0f, 1.0f, FMath::Clamp(Amount * 1.6f, 0.0f, 1.0f));

	FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Position)), &Brush, ESlateDrawEffect::None, Tint);
	return LayerId;
}
