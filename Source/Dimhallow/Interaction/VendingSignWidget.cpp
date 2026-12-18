#include "Interaction/VendingSignWidget.h"
#include "SilentFogStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/ScaleBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

void UVendingSignWidget::SetLines(const FText& InTitle, const FText& InSubtitle)
{
	Title = InTitle;
	Subtitle = InSubtitle;
	ApplyLines();
}

void UVendingSignWidget::SetPainted(bool bInPainted)
{
	bPainted = bInPainted;
	ApplyStyle();
}

TSharedRef<SWidget> UVendingSignWidget::RebuildWidget()
{
	Frame = WidgetTree->ConstructWidget<UBorder>();
	Frame->SetPadding(FMargin(10, 2));
	Frame->SetHorizontalAlignment(HAlign_Center);
	Frame->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Frame;

	// 이름이 길면 판 안에 들어가게 글씨만 줄입니다.
	auto* Fit = WidgetTree->ConstructWidget<UScaleBox>();
	Fit->SetStretch(EStretch::ScaleToFit);
	Fit->SetStretchDirection(EStretchDirection::DownOnly);
	Frame->SetContent(Fit);

	auto* Rows = WidgetTree->ConstructWidget<UVerticalBox>();
	Fit->SetContent(Rows);
	auto AddLabel = [this, Rows](int32 Size)
	{
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetFont(SilentFog::Font(Size));
		Label->SetJustification(ETextJustify::Center);
		Rows->AddChildToVerticalBox(Label)->SetHorizontalAlignment(HAlign_Center);
		return Label;
	};
	TitleLabel = AddLabel(20);
	SubtitleLabel = AddLabel(17);
	ApplyStyle();
	ApplyLines();
	return Super::RebuildWidget();
}

void UVendingSignWidget::ApplyStyle()
{
	if (!Frame) return;
	if (bPainted)
	{
		// 모델의 흰 판에 칠한 글씨처럼 판 없이 거의 검은 잉크색으로 씁니다.
		const FLinearColor Ink(0.035f, 0.03f, 0.025f);
		Frame->SetBrush(FSlateNoResource());
		if (TitleLabel) TitleLabel->SetColorAndOpacity(Ink);
		if (SubtitleLabel) SubtitleLabel->SetColorAndOpacity(FLinearColor(0.25f, 0.04f, 0.02f));
		return;
	}
	// 참고 이미지처럼 짙은 갈색 판에 주황 테두리, 금색 글씨를 씁니다.
	const FLinearColor Gold(1.0f, 0.78f, 0.42f);
	Frame->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.10f, 0.04f, 0.02f), 6.f, FLinearColor(0.95f, 0.55f, 0.15f), 3.f));
	if (TitleLabel) TitleLabel->SetColorAndOpacity(Gold);
	if (SubtitleLabel) SubtitleLabel->SetColorAndOpacity(Gold);
}

void UVendingSignWidget::ApplyLines()
{
	if (TitleLabel) TitleLabel->SetText(Title);
	if (SubtitleLabel) SubtitleLabel->SetText(Subtitle);
}
