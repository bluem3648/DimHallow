#include "Multiplayer/SLoadingScreen.h"
#include "SilentFogStyle.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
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

	/** How quickly the estimate approaches its upper end during a blocking map load. About two thirds of the way after this long */
	constexpr double EstimateSeconds = 1.5;

	/** How quickly the shown progress catches up with the reported progress, per second. */
	constexpr float CatchUpRate = 6.0f;

	/** Shape of the map picture frame. The picture is cropped to it instead of being stretched */
	constexpr float PictureAspect = 16.0f / 9.0f;
}

void FLoadingProgress::SetTarget(float Value)
{
	FScopeLock Guard(&Lock);
	Target = FMath::Max(Target, FMath::Clamp(Value, 0.0f, 1.0f));
}

void FLoadingProgress::BeginEstimate(float From, float To)
{
	FScopeLock Guard(&Lock);
	bEstimating = true;
	EstimateStart = FPlatformTime::Seconds();
	EstimateFrom = FMath::Max(From, Target);
	EstimateTo = FMath::Max(To, EstimateFrom);
}

void FLoadingProgress::EndEstimate()
{
	FScopeLock Guard(&Lock);
	Target = FMath::Max(Target, EstimateAt(FPlatformTime::Seconds()));
	bEstimating = false;
}

float FLoadingProgress::EstimateAt(double Now) const
{
	if (!bEstimating) return 0.0f;
	const double Elapsed = FMath::Max(0.0, Now - EstimateStart);
	return EstimateFrom + (EstimateTo - EstimateFrom) * float(1.0 - FMath::Exp(-Elapsed / EstimateSeconds));
}

float FLoadingProgress::Advance(double Now)
{
	FScopeLock Guard(&Lock);
	const float Goal = FMath::Max(Target, EstimateAt(Now));
	const float DeltaTime = LastAdvance > 0.0 ? float(FMath::Clamp(Now - LastAdvance, 0.0, 0.1)) : 0.0f;
	LastAdvance = Now;
	Shown = FMath::Max(Shown, Shown + (Goal - Shown) * FMath::Min(1.0f, DeltaTime * CatchUpRate));
	if (Goal >= 1.0f && Shown > 0.995f) Shown = 1.0f;
	return Shown;
}

float FLoadingProgress::GetShown() const
{
	FScopeLock Guard(&Lock);
	return Shown;
}

void SLoadingIndicator::Construct(const FArguments& InArgs)
{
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
	Arc(0.0f, UE_TWO_PI, SilentFog::Line * Tint, 1.0f);
	Arc(Time * 4.0f, UE_HALF_PI, SilentFog::Ivory * Tint, 1.6f);
	return LayerId + 1;
}

void SLoadingProgressBar::Construct(const FArguments& InArgs)
{
	Progress = InArgs._Progress;
	ForceVolatile(true);
}

int32 SLoadingProgressBar::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const
{
	const FVector2f Local = FVector2f(Geometry.GetLocalSize());
	const FLinearColor Tint = WidgetStyle.GetColorAndOpacityTint();
	const float Y = Local.Y * 0.5f;
	const float Fraction = Progress.IsValid() ? Progress->Advance(FPlatformTime::Seconds()) : 0.0f;
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Geometry.ToPaintGeometry(), TArray<FVector2f>{ {0.0f, Y}, {Local.X, Y} }, ESlateDrawEffect::None, SilentFog::Line * Tint, true, 1.0f);
	if (Fraction > 0.0f)
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, Geometry.ToPaintGeometry(), TArray<FVector2f>{ {0.0f, Y}, {Local.X * Fraction, Y} }, ESlateDrawEffect::None, SilentFog::Ivory * Tint, true, 2.0f);
	return LayerId + 1;
}

void SLoadingScreen::Construct(const FArguments& InArgs)
{
	Progress = InArgs._Progress;
	Tips = InArgs._Tips;
	for (int32 i = Tips.Num() - 1; i > 0; --i) Tips.Swap(i, FMath::RandRange(0, i));
	TipInterval = FMath::Max(InArgs._TipInterval, 1.0f);
	TipStart = FPlatformTime::Seconds();
	if (UTexture2D* Image = InArgs._MapImage)
	{
		MapBrush.SetResourceObject(Image);
		MapBrush.ImageSize = FVector2D(960.0, 540.0);
		MapBrush.DrawAs = ESlateBrushDrawType::Image;
		// 그림을 틀 모양(16:9)에 맞게 가운데만 잘라 씁니다. 틀이 어떤 크기로 잡혀도 그림 비율은 그대로입니다.
		const float Width = float(FMath::Max(Image->GetSizeX(), 1));
		const float Height = float(FMath::Max(Image->GetSizeY(), 1));
		const float Aspect = Width / Height;
		FVector2f Min(0.0f, 0.0f), Max(1.0f, 1.0f);
		if (Aspect > PictureAspect)
		{
			const float Cut = (1.0f - PictureAspect / Aspect) * 0.5f;
			Min.X = Cut; Max.X = 1.0f - Cut;
		}
		else if (Aspect < PictureAspect)
		{
			const float Cut = (1.0f - Aspect / PictureAspect) * 0.5f;
			Min.Y = Cut; Max.Y = 1.0f - Cut;
		}
		MapBrush.SetUVRegion(FBox2f(Min, Max));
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

TSharedRef<SWidget> SLoadingScreen::MakeProgressRow(const FText& LeftText)
{
	TWeakPtr<FLoadingProgress> WeakProgress = Progress;
	// 팁 한 줄이 게이지 위에 무작위 순서로 TipInterval마다 바뀝니다. 로딩 스레드에서도 바뀌게 실제 시간으로 고릅니다
	TSharedRef<SVerticalBox> Row = SNew(SVerticalBox);
	if (Tips.Num() > 0)
	{
		Row->AddSlot().AutoHeight().Padding(0, 0, 0, 18)
		[
			SNew(STextBlock)
			.Font(SilentFog::Font(17))
			.ColorAndOpacity(SilentFog::Ivory.CopyWithNewOpacity(0.8f))
			.Text_Lambda([this]()
			{
				const int32 Step = FMath::FloorToInt((FPlatformTime::Seconds() - TipStart) / TipInterval);
				return Tips[FMath::Max(Step, 0) % Tips.Num()];
			})
		];
	}
	Row->AddSlot().AutoHeight()
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Bottom)
			[
				SNew(STextBlock).Text(LeftText).Font(SilentFog::Font(15)).ColorAndOpacity(SilentFog::Muted)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)
			[
				SNew(STextBlock)
				.Font(WordmarkFont(20))
				.ColorAndOpacity(SilentFog::Ivory)
				.Text_Lambda([WeakProgress]()
				{
					const TSharedPtr<FLoadingProgress> Pinned = WeakProgress.Pin();
					return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::FloorToInt((Pinned.IsValid() ? Pinned->GetShown() : 0.0f) * 100.0f)));
				})
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
		[
			SNew(SLoadingProgressBar).Progress(Progress)
		]
	];
	return Row;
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
				SNew(SLoadingIndicator).Size(FVector2D(40, 40))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 24, 0, 0)
			[
				SNew(STextBlock).Text(InArgs._Message).Font(SilentFog::Font(18)).ColorAndOpacity(SilentFog::Ivory)
			]
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(56, 40, 0, 0)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("DimHallow"))).Font(WordmarkFont(24)).ColorAndOpacity(SilentFog::Muted.CopyWithNewOpacity(0.6f))
		]
		+ SOverlay::Slot()
		.VAlign(VAlign_Bottom)
		.Padding(96, 0, 96, 64)
		[
			MakeProgressRow(FText::GetEmpty())
		];
}

TSharedRef<SWidget> SLoadingScreen::MakeMapCard(const FArguments& InArgs)
{
	// 맵 그림이 없으면 같은 크기의 빈 틀에 안내 글자만 둡니다.
	TSharedRef<SWidget> Picture = InArgs._MapImage
		? StaticCastSharedRef<SWidget>(SNew(SImage).Image(&MapBrush))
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
				// 화면이 낮아 틀이 줄어들 때도 16:9를 지켜서 그림이 위아래나 옆으로 늘어나지 않게 합니다.
				SNew(SBox).WidthOverride(960).HeightOverride(540).MinAspectRatio(PictureAspect).MaxAspectRatio(PictureAspect)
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
			MakeProgressRow(InArgs._Message)
		];
}
