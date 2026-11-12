#include "Inventory/ShellDropWidget.h"
#include "SilentFogStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

TSharedRef<SWidget> UShellDropWidget::RebuildWidget()
{
	auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	// 화면 아래 가운데, 인벤토리 위쪽에 반투명 상자를 두고 수량과 조작법을 적습니다
	auto* Frame = WidgetTree->ConstructWidget<UBorder>();
	Frame->SetBrushColor(FLinearColor(0, 0, 0, 0.45f));
	Frame->SetPadding(FMargin(18, 8));
	auto* FrameSlot = Root->AddChildToCanvas(Frame);
	FrameSlot->SetAnchors(FAnchors(0.5f, 1.0f));
	FrameSlot->SetAlignment(FVector2D(0.5f, 1.0f));
	FrameSlot->SetPosition(FVector2D(0, -190));
	FrameSlot->SetAutoSize(true);

	auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Frame->SetContent(Column);

	CountText = WidgetTree->ConstructWidget<UTextBlock>();
	CountText->SetFont(SilentFog::Font(22));
	CountText->SetColorAndOpacity(SilentFog::Ivory);
	CountText->SetJustification(ETextJustify::Center);
	Column->AddChildToVerticalBox(CountText)->SetHorizontalAlignment(HAlign_Center);

	auto* Hint = WidgetTree->ConstructWidget<UTextBlock>();
	Hint->SetFont(SilentFog::Font(14));
	Hint->SetColorAndOpacity(FLinearColor(0.75f, 0.72f, 0.65f, 0.9f));
	Hint->SetJustification(ETextJustify::Center);
	Hint->SetText(NSLOCTEXT("Inventory", "ShellDropHint", "휠로 수량 조절 · G를 떼면 버리기 · 0발이면 취소"));
	Column->AddChildToVerticalBox(Hint)->SetHorizontalAlignment(HAlign_Center);

	LastDrop = LastHeld = -1;
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

void UShellDropWidget::SetCounts(int32 ToDrop, int32 Held)
{
	if (!CountText || (ToDrop == LastDrop && Held == LastHeld)) return;
	LastDrop = ToDrop;
	LastHeld = Held;
	CountText->SetText(FText::Format(NSLOCTEXT("Inventory", "ShellDropCount", "버릴 탄: {0}발 / 보유 {1}발"), FText::AsNumber(ToDrop), FText::AsNumber(Held)));
}
