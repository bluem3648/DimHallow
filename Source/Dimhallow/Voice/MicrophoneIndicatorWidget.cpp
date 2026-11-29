#include "Voice/MicrophoneIndicatorWidget.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Multiplayer/PlayerOptions.h"
#include "Blueprint/WidgetTree.h"
#include "Components/SizeBox.h"
#include "Engine/GameInstance.h"
#include "Rendering/DrawElements.h"

namespace
{
	/** The icon is laid out on a 24 x 32 grid and scaled to the widget */
	const FVector2f IconGrid(24.f, 32.f);

	/** Lets the icon be checked without a microphone or a voice session */
	float PreviewMicLevel = -1.f;
	FAutoConsoleVariableRef CVarPreviewMicLevel(
		TEXT("Dimhallow.Voice.PreviewMicLevel"),
		PreviewMicLevel,
		TEXT("Shows the microphone icon as if the microphone were at this level (0 to 1). -1 uses the real microphone."),
		ECVF_Cheat);
}

TSharedRef<SWidget> UMicrophoneIndicatorWidget::RebuildWidget()
{
	auto* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetWidthOverride(IconSize.X);
	Size->SetHeightOverride(IconSize.Y);
	WidgetTree->RootWidget = Size;
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

void UMicrophoneIndicatorWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);

	if (bOnlyInRoom)
	{
		const auto* Sessions = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>() : nullptr;
		SetRenderOpacity(Sessions && Sessions->IsInRoom() ? 1.f : 0.f);
	}

	const float Level = PreviewMicLevel >= 0.f ? PreviewMicLevel : UPlayerOptionsSubsystem::GetMicrophoneLevel(this);
	bRecording = Level >= 0.f;

	// 소리가 들어오면 빠르게 켜지고, 그치면 천천히 꺼집니다.
	const float Target = bRecording ? FMath::Clamp(Level / FullLevel, 0.f, 1.f) : 0.f;
	LitAmount = FMath::FInterpTo(LitAmount, Target, DeltaTime, Target > LitAmount ? LightUpSpeed : FadeSpeed);
}

int32 UMicrophoneIndicatorWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	// 24 x 32 격자를 위젯 크기에 맞춰 가운데에 그립니다.
	const FVector2f Size = AllottedGeometry.GetLocalSize();
	const float Scale = FMath::Min(Size.X / IconGrid.X, Size.Y / IconGrid.Y);
	const FVector2f Origin = (Size - IconGrid * Scale) * 0.5f;
	auto At = [&](float X, float Y) { return Origin + FVector2f(X, Y) * Scale; };
	const float Thickness = FMath::Max(1.2f, 1.6f * Scale);
	const FLinearColor Color = FMath::Lerp(IdleColor, LitColor, LitAmount) * InWidgetStyle.GetColorAndOpacityTint();

	++LayerId;

	// capsule, narrower than the holder so the gap between them stays visible at small sizes
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
		AllottedGeometry.ToPaintGeometry(FVector2f(8.f, 16.f) * Scale, FSlateLayoutTransform(At(8.f, 1.f))),
		&CapsuleBrush, ESlateDrawEffect::None, Color);

	// holder around the lower half of the capsule
	TArray<FVector2f> Holder;
	for (int32 Step = 0; Step <= 20; ++Step)
	{
		const float Angle = PI * Step / 20.f;
		Holder.Add(At(12.f + 8.5f * FMath::Cos(Angle), 10.f + 8.5f * FMath::Sin(Angle)));
	}
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), Holder, ESlateDrawEffect::None, Color, true, Thickness);

	// stand and base
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), { At(12.f, 18.5f), At(12.f, 26.f) }, ESlateDrawEffect::None, Color, true, Thickness);
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), { At(7.f, 26.f), At(17.f, 26.f) }, ESlateDrawEffect::None, Color, true, Thickness);

	// slash while voice chat hasn't been set up
	if (!bRecording)
	{
		++LayerId;
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), { At(3.f, 2.f), At(21.f, 29.f) },
			ESlateDrawEffect::None, OffColor * InWidgetStyle.GetColorAndOpacityTint(), true, Thickness);
	}

	return LayerId;
}
