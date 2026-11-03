#include "Interaction/VendingSignWidget.h"
#include "SilentFogStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

void UVendingSignWidget::SetItem(const FText& InItemName, int32 InPrice)
{
	ItemName = InItemName;
	Price = InPrice;
	ApplyItem();
}

TSharedRef<SWidget> UVendingSignWidget::RebuildWidget()
{
	// 참고 이미지처럼 짙은 갈색 판에 주황 테두리, 금색 글씨를 씁니다.
	const FLinearColor Gold(1.0f, 0.78f, 0.42f);
	auto* Frame = WidgetTree->ConstructWidget<UBorder>();
	Frame->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.10f, 0.04f, 0.02f), 6.f, FLinearColor(0.95f, 0.55f, 0.15f), 3.f));
	Frame->SetPadding(FMargin(10, 2));
	Frame->SetHorizontalAlignment(HAlign_Center);
	Frame->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Frame;

	auto* Rows = WidgetTree->ConstructWidget<UVerticalBox>();
	Frame->SetContent(Rows);
	auto AddLabel = [this, Rows, &Gold](int32 Size)
	{
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetFont(SilentFog::Font(Size));
		Label->SetColorAndOpacity(Gold);
		Label->SetJustification(ETextJustify::Center);
		Rows->AddChildToVerticalBox(Label)->SetHorizontalAlignment(HAlign_Center);
		return Label;
	};
	NameLabel = AddLabel(20);
	PriceLabel = AddLabel(17);
	ApplyItem();
	return Super::RebuildWidget();
}

void UVendingSignWidget::ApplyItem()
{
	if (NameLabel) NameLabel->SetText(ItemName);
	if (PriceLabel) PriceLabel->SetText(FText::Format(NSLOCTEXT("Shop", "SignPrice", "${0}"), FText::AsNumber(Price)));
}
