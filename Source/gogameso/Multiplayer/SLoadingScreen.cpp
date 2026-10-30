#include "Multiplayer/SLoadingScreen.h"
#include "SilentFogStyle.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	/** Latin serif used by the DimHallow wordmark on the title screen. */
	FSlateFontInfo WordmarkFont(int32 Size)
	{
		static TSharedPtr<const FCompositeFont> Typeface = MakeShared<FCompositeFont>(FName(TEXT("Regular")),
			FPaths::ProjectContentDir() / TEXT("UI/Fonts/CormorantGaramond.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		return FSlateFontInfo(Typeface, Size);
	}
}

void SLoadingIndicator::Construct(const FArguments& InArgs)
{
	bRing = InArgs._bRing;
	Size = InArgs._Size;
	// 시간만으로 그리므로 매 프레임 다시 그리게 합니다.
	ForceVolatile(true);
}

int32 SLoadingIndicator::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const
{
	// 로딩 스레드에서는 게임 시간이 멈춰 있으므로 실제 시간을 씁니다.
	const float Time = float(FMath::Fmod(FPlatformTime::Seconds(), 3600.0));
	const FVector2f Local = FVector2f(Geometry.GetLocalSize());
	const FLinearColor Tint = WidgetStyle.GetColorAndOpacityTint();
	const FLinearColor Faint = SilentFog::Line * Tint;
	const FLinearColor Bright = SilentFog::Ivory * Tint;
	if (bRing)
	{
		const FVector2f Center = Local * 0.5f;
		const float Radius = FMath::Min(Local.X, Local.Y) * 0.5f - 2.0f;
		auto Arc = [&](float From, float Length, const FLinearColor& Color, float Thickness)
		{
			const int32 Steps = FMath::Max(4, FMath::CeilToInt(64.0f * Length / UE_TWO_PI));
			TArray<FVector2f> Points;
			for (int32 i = 0; i <= Steps; ++i)
			{
				const float Angle = From + Length * i / Steps;
				Points.Add(Center + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
			}
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Color, true, Thickness);
		};
		Arc(0.0f, UE_TWO_PI, Faint, 1.0f);
		Arc(Time * 4.0f, UE_HALF_PI, Bright, 1.6f);
	}
	else
	{
		const float Y = Local.Y * 0.5f;
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Geometry.ToPaintGeometry(), TArray<FVector2f>{ {0.0f, Y}, {Local.X, Y} }, ESlateDrawEffect::None, Faint, true, 1.0f);
		// 진행률을 알 수 없으므로 짧은 구간이 왼쪽에서 오른쪽으로 계속 흘러갑니다.
		const float Segment = 0.22f;
		const float Phase = FMath::Fmod(Time, 1.8f) / 1.8f * (1.0f + Segment) - Segment;
		const float Start = FMath::Clamp(Phase, 0.0f, 1.0f) * Local.X;
		const float End = FMath::Clamp(Phase + Segment, 0.0f, 1.0f) * Local.X;
		if (End > Start)
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, Geometry.ToPaintGeometry(), TArray<FVector2f>{ {Start, Y}, {End, Y} }, ESlateDrawEffect::None, Bright, true, 1.6f);
	}
	return LayerId + 1;
}

void SLoadingScreen::Construct(const FArguments& InArgs)
{
	if (UTexture2D* Image = InArgs._MapImage)
	{
		MapBrush.SetResourceObject(Image);
		MapBrush.ImageSize = FVector2D(Image->GetSizeX(), Image->GetSizeY());
		MapBrush.DrawAs = ESlateBrushDrawType::Image;
	}
	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(&BackgroundBrush)
		.Padding(0)
		[
			InArgs._bMapCard ? MakeMapCard(InArgs) : MakeSimple(InArgs)
		]
	];
}

TSharedRef<SWidget> SLoadingScreen::MakeSimple(const FArguments& InArgs)
{
	return SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SLoadingIndicator).bRing(true).Size(FVector2D(40, 40))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 24, 0, 0)
			[
				SNew(STextBlock).Text(InArgs._Message).Font(SilentFog::Font(18)).ColorAndOpacity(SilentFog::Ivory)
			]
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Bottom)
		.Padding(56, 0, 0, 40)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("DimHallow"))).Font(WordmarkFont(24)).ColorAndOpacity(SilentFog::Muted.CopyWithNewOpacity(0.6f))
		];
}

TSharedRef<SWidget> SLoadingScreen::MakeMapCard(const FArguments& InArgs)
{
	// 맵 그림이 없으면 같은 크기의 빈 틀에 안내 글자만 둡니다.
	TSharedRef<SWidget> Picture = InArgs._MapImage
		? StaticCastSharedRef<SWidget>(SNew(SScaleBox).Stretch(EStretch::ScaleToFill)[SNew(SImage).Image(&MapBrush)])
		: StaticCastSharedRef<SWidget>(SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(FText::FromString(TEXT("MAP IMAGE"))).Font(WordmarkFont(18)).ColorAndOpacity(SilentFog::Muted.CopyWithNewOpacity(0.45f))
			]);

	TSharedRef<SVerticalBox> Info = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
		[
			SNew(STextBlock).Text(InArgs._MapLabel).Font(WordmarkFont(16)).ColorAndOpacity(SilentFog::Muted)
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 18, 0)
			[
				SNew(SBox).WidthOverride(2).HeightOverride(40)[SNew(SImage).Image(&AccentBrush)]
			]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(InArgs._MapName).Font(SilentFog::Font(40)).ColorAndOpacity(SilentFog::Ivory).AutoWrapText(true)
			]
		];
	if (!InArgs._MapDescription.IsEmpty())
	{
		Info->AddSlot().AutoHeight().Padding(20, 16, 0, 0)
		[
			SNew(STextBlock).Text(InArgs._MapDescription).Font(SilentFog::Font(17)).ColorAndOpacity(SilentFog::Muted).AutoWrapText(true)
		];
	}
	Info->AddSlot().AutoHeight().Padding(0, 32, 0, 0)
	[
		SNew(SBox).HeightOverride(1)[SNew(SImage).Image(&LineBrush)]
	];

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().FillHeight(1).Padding(96, 72, 96, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				// 화면 크기는 UI 배율이 맞춰 주므로 1920x1080 기준 크기로 고정합니다.
				SNew(SBox).WidthOverride(960).HeightOverride(540)
				[
					SNew(SBorder).BorderImage(&FrameBrush).Padding(1).Clipping(EWidgetClipping::ClipToBounds)
					[
						Picture
					]
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(64, 0, 0, 0)
			[
				Info
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(96, 40, 96, 64)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Text(InArgs._Message).Font(SilentFog::Font(15)).ColorAndOpacity(SilentFog::Muted)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)
			[
				SNew(SLoadingIndicator).bRing(false).Size(FVector2D(100, 4))
			]
		];
}
