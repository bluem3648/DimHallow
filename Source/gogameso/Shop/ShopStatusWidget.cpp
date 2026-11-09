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
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"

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
	// 내 구매와 팀 전체(나 포함) 구매를 아이템 종류별로 셉니다. 순서는 처음 나온 순서를 유지합니다
	TArray<TSubclassOf<AItemBase>> Kinds;
	TMap<TSubclassOf<AItemBase>, int32> Mine, Team;
	auto Count = [&Kinds](TMap<TSubclassOf<AItemBase>, int32>& Into, const AgogamesoPlayerState* From)
	{
		if (!From) return;
		for (const FPurchasedItem& Entry : From->GetPurchases())
		{
			if (!Entry.ItemClass || Entry.Count <= 0) continue;
			Kinds.AddUnique(Entry.ItemClass);
			Into.FindOrAdd(Entry.ItemClass) += Entry.Count;
		}
	};
	Count(Mine, State);
	if (const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr)
	{
		for (const APlayerState* Other : GameState->PlayerArray) Count(Team, Cast<AgogamesoPlayerState>(Other));
	}
	else
	{
		Count(Team, State);
	}

	auto List = [&Kinds](const TMap<TSubclassOf<AItemBase>, int32>& Counts)
	{
		FString Lines;
		for (const TSubclassOf<AItemBase>& Kind : Kinds)
		{
			const int32 Amount = Counts.FindRef(Kind);
			if (Amount <= 0) continue;
			if (!Lines.IsEmpty()) Lines += TEXT("\n");
			Lines += FString::Printf(TEXT("%s ×%d"), *GetDefault<AItemBase>(Kind)->GetDisplayName().ToString(), Amount);
		}
		return Lines.IsEmpty() ? NSLOCTEXT("Shop", "StatusNone", "없음").ToString() : Lines;
	};
	const FString Items = NSLOCTEXT("Shop", "StatusMine", "[내 구매]").ToString() + TEXT("\n") + List(Mine)
		+ TEXT("\n\n") + NSLOCTEXT("Shop", "StatusTeam", "[팀 전체]").ToString() + TEXT("\n") + List(Team);

	const FString Text = Money + TEXT("|") + Items;
	if (Text == LastText) return;
	LastText = Text;
	MoneyLabel->SetText(FText::FromString(Money));
	ItemsLabel->SetText(FText::FromString(Items));
}
