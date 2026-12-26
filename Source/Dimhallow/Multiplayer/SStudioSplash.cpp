#include "Multiplayer/SStudioSplash.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

void SStudioSplash::Construct(const FArguments& InArgs)
{
	FadeIn = FMath::Max(InArgs._FadeIn, 0.01f);
	Hold = FMath::Max(InArgs._Hold, 0.0f);
	FadeOut = FMath::Max(InArgs._FadeOut, 0.01f);
	Reveal = FMath::Max(InArgs._Reveal, 0.01f);
	OnFinished = InArgs._OnFinished;
	const FVector2D Pixels = InArgs._LogoPixelSize.X > 0 && InArgs._LogoPixelSize.Y > 0 ? InArgs._LogoPixelSize : FVector2D(1, 1);
	LogoSize = FVector2D(InArgs._LogoHeight * Pixels.X / Pixels.Y, InArgs._LogoHeight);
	// 스타일에 등록되지 않은 파일이라 동적 브러시로 읽어야 합니다. FSlateImageBrush로 만들면 흰 네모로 보입니다. 패키지에서는 pak 안의 파일을 읽습니다.
	if (FPaths::FileExists(InArgs._LogoFile)) LogoBrush = MakeShared<FSlateDynamicImageBrush>(FName(*InArgs._LogoFile), Pixels);
	RegisterActiveTimer(0.0f, FWidgetActiveTimerDelegate::CreateSP(this, &SStudioSplash::Advance));
}

EActiveTimerReturnType SStudioSplash::Advance(double, float DeltaTime)
{
	// 로딩 직후 첫 프레임의 긴 시간 때문에 페이드 인이 건너뛰어지지 않게 한 프레임 길이를 제한합니다.
	Elapsed += FMath::Min(DeltaTime, 0.05f);
	if (Elapsed < FadeIn + Hold + FadeOut + Reveal) return EActiveTimerReturnType::Continue;
	bFinished = true;
	OnFinished.ExecuteIfBound();
	return EActiveTimerReturnType::Stop;
}

void SStudioSplash::Skip()
{
	Elapsed = FMath::Max(Elapsed, FadeIn + Hold);
}

FReply SStudioSplash::OnKeyDown(const FGeometry&, const FKeyEvent&)
{
	Skip();
	return FReply::Handled();
}

FReply SStudioSplash::OnMouseButtonDown(const FGeometry&, const FPointerEvent&)
{
	Skip();
	return FReply::Handled();
}

int32 SStudioSplash::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const
{
	const float FadeOutStart = FadeIn + Hold;
	const float RevealStart = FadeOutStart + FadeOut;
	float LogoAlpha = 1.0f;
	if (Elapsed < FadeIn) LogoAlpha = Elapsed / FadeIn;
	else if (Elapsed >= RevealStart) LogoAlpha = 0.0f;
	else if (Elapsed >= FadeOutStart) LogoAlpha = 1.0f - (Elapsed - FadeOutStart) / FadeOut;
	const float BlackAlpha = Elapsed < RevealStart ? 1.0f : 1.0f - FMath::Clamp((Elapsed - RevealStart) / Reveal, 0.0f, 1.0f);
	LogoAlpha = FMath::InterpEaseInOut(0.0f, 1.0f, LogoAlpha, 2.0f);

	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId, Geometry.ToPaintGeometry(), White, ESlateDrawEffect::None,
		FLinearColor(0.0f, 0.0f, 0.0f, BlackAlpha));
	if (LogoBrush && LogoAlpha > 0.0f)
	{
		const FVector2D Area = Geometry.GetLocalSize();
		// 화면 높이가 1080보다 작으면 로고도 같이 줄여 잘리지 않게 합니다.
		const float Fit = FMath::Min(1.0f, FMath::Min(Area.Y * 0.8f / LogoSize.Y, Area.X * 0.8f / LogoSize.X));
		const FVector2D Size = LogoSize * Fit;
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
			Geometry.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f((Area - Size) * 0.5))),
			LogoBrush.Get(), ESlateDrawEffect::None, FLinearColor(1.0f, 1.0f, 1.0f, LogoAlpha));
	}
	return LayerId + 1;
}
