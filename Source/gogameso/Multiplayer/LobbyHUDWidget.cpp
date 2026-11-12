#include "Multiplayer/LobbyHUDWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "SilentFogStyle.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"

TSharedRef<SWidget> ULobbyHUDWidget::RebuildWidget()
{
	auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;
	// 방 이름과 팀원 수는 위쪽 띠(UShopStatusWidget)에 있으므로 여기에는 키 안내만 둡니다.
	auto* Hints = WidgetTree->ConstructWidget<UVerticalBox>();
	auto* HintsSlot = Root->AddChildToCanvas(Hints); HintsSlot->SetAnchors(FAnchors(0, 1));
	HintsSlot->SetAlignment(FVector2D(0, 1)); HintsSlot->SetPosition(FVector2D(32, -32)); HintsSlot->SetAutoSize(true);
	auto KeyHint = [this, Hints](const TArray<FString>& Keys, const FString& Caption)
	{
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Hints->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 0, 0, 10));
		for (const FString& Key : Keys)
		{
			auto* Frame = WidgetTree->ConstructWidget<UBorder>();
			Frame->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0, 0, 0, 0.25f), 2.f, SilentFog::Ivory, 1.f));
			Frame->SetPadding(FMargin(6, 2));
			auto* Text = WidgetTree->ConstructWidget<UTextBlock>(); Text->SetText(FText::FromString(Key));
			Text->SetFont(SilentFog::Font(16)); Text->SetColorAndOpacity(SilentFog::Ivory); Frame->SetContent(Text);
			Row->AddChildToHorizontalBox(Frame)->SetPadding(FMargin(0, 0, 5, 0));
		}
		auto* Text = WidgetTree->ConstructWidget<UTextBlock>(); Text->SetText(FText::FromString(Caption));
		Text->SetFont(SilentFog::Font(16)); Text->SetColorAndOpacity(SilentFog::Ivory);
		Text->SetShadowColorAndOpacity(FLinearColor::Black); Text->SetShadowOffset(FVector2D(1, 1));
		Row->AddChildToHorizontalBox(Text)->SetPadding(FMargin(8, 0, 0, 0));
	};
	KeyHint({ TEXT("TAB") }, TEXT("· 로비 메뉴"));
	KeyHint({ TEXT("W"), TEXT("A"), TEXT("S"), TEXT("D") }, TEXT("· 이동"));
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}
