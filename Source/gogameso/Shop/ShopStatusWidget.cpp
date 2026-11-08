#include "Shop/ShopStatusWidget.h"
#include "Shop/PlayerWallet.h"
#include "gogamesoPlayerState.h"
#include "Items/ItemBase.h"
#include "SilentFogStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"

TSharedRef<SWidget> UShopStatusWidget::RebuildWidget()
{
	auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	// 임시 위젯: 화면 위쪽 가운데에 반투명 상자를 두고 돈과 구매 목록을 적습니다.
	auto* Frame = WidgetTree->ConstructWidget<UBorder>();
	Frame->SetBrushColor(FLinearColor(0, 0, 0, 0.35f));
	Frame->SetPadding(FMargin(18, 10));
	auto* FrameSlot = Root->AddChildToCanvas(Frame);
	FrameSlot->SetAnchors(FAnchors(0.5f, 0));
	FrameSlot->SetAlignment(FVector2D(0.5f, 0));
	FrameSlot->SetPosition(FVector2D(0, 24));
	FrameSlot->SetAutoSize(true);

	auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Frame->SetContent(Column);
	auto MakeText = [this](int32 Size)
	{
		auto* Text = WidgetTree->ConstructWidget<UTextBlock>();
		Text->SetFont(SilentFog::Font(Size));
		Text->SetColorAndOpacity(SilentFog::Ivory);
		Text->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.85f));
		Text->SetShadowOffset(FVector2D(1, 1));
		Text->SetJustification(ETextJustify::Center);
		return Text;
	};
	MoneyLabel = MakeText(20);
	Column->AddChildToVerticalBox(MoneyLabel)->SetHorizontalAlignment(HAlign_Center);
	ItemsLabel = MakeText(16);
	Column->AddChildToVerticalBox(ItemsLabel)->SetHorizontalAlignment(HAlign_Center);
	LastText.Reset();

	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

void UShopStatusWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);

	const UPlayerWallet* Wallet = UWalletSubsystem::FindWallet(this);
	const APlayerController* Owner = GetOwningPlayer();
	const auto* State = Owner ? Owner->GetPlayerState<AgogamesoPlayerState>() : nullptr;

	const FString Money = FText::Format(NSLOCTEXT("Shop", "StatusMoney", "${0}"), FText::AsNumber(Wallet ? Wallet->GetMoney() : 0)).ToString();
	FString Items;
	if (State)
		for (const FPurchasedItem& Entry : State->GetPurchases())
		{
			const AItemBase* Item = Entry.ItemClass ? GetDefault<AItemBase>(Entry.ItemClass) : nullptr;
			if (!Item || Entry.Count <= 0) continue;
			if (!Items.IsEmpty()) Items += TEXT("\n");
			Items += FString::Printf(TEXT("%s ×%d"), *Item->GetDisplayName().ToString(), Entry.Count);
		}
	if (Items.IsEmpty()) Items = NSLOCTEXT("Shop", "StatusNoItems", "구매한 아이템 없음").ToString();

	const FString Text = Money + TEXT("|") + Items;
	if (Text == LastText) return;
	LastText = Text;
	MoneyLabel->SetText(FText::FromString(Money));
	ItemsLabel->SetText(FText::FromString(Items));
}
