#include "Shop/ShopStatusWidget.h"
#include "Shop/PlayerWallet.h"
#include "gogamesoPlayerState.h"
#include "Items/ItemBase.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "SilentFogStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

int32 UShopStatusWidget::GatherPurchases(const APlayerController* Owner, TArray<FShopStatusLine>& OutLines)
{
	OutLines.Reset();
	if (!Owner) return 0;
	const UPlayerWallet* Wallet = UWalletSubsystem::FindWallet(Owner);
	const auto* State = Owner->GetPlayerState<AgogamesoPlayerState>();

	// 아이템 종류마다 한 줄씩, 처음 나온 순서를 유지합니다.
	TArray<TSubclassOf<AItemBase>> Kinds;
	auto Count = [&Kinds, &OutLines](const AgogamesoPlayerState* From, bool bMine)
	{
		if (!From) return;
		for (const FPurchasedItem& Entry : From->GetPurchases())
		{
			if (!Entry.ItemClass || Entry.Count <= 0) continue;
			int32 Index = Kinds.Find(Entry.ItemClass);
			if (Index == INDEX_NONE)
			{
				Index = Kinds.Add(Entry.ItemClass);
				FShopStatusLine& Line = OutLines.AddDefaulted_GetRef();
				Line.Name = GetDefault<AItemBase>(Entry.ItemClass)->GetDisplayName();
				Line.ItemClass = Entry.ItemClass;
			}
			(bMine ? OutLines[Index].Mine : OutLines[Index].Team) += Entry.Count;
		}
	};
	Count(State, true);
	if (const AGameStateBase* GameState = Owner->GetWorld() ? Owner->GetWorld()->GetGameState() : nullptr)
	{
		for (const APlayerState* Other : GameState->PlayerArray) Count(Cast<AgogamesoPlayerState>(Other), false);
	}
	else
	{
		Count(State, false);
	}
	return Wallet ? Wallet->GetMoney() : 0;
}

TSharedRef<SWidget> UShopStatusWidget::RebuildWidget()
{
	auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	// 화면 위쪽에 가로로 긴 판을 하나 둡니다. TAB 메뉴는 같은 자리에서 아래로 펼쳐집니다.
	Band = WidgetTree->ConstructWidget<UBorder>();
	Band->SetBrush(SilentFog::PanelBrush(0.94f));
	Band->SetPadding(FMargin(26, 0));
	Band->SetVerticalAlignment(VAlign_Center);
	auto* BandSlot = Root->AddChildToCanvas(Band);
	BandSlot->SetAnchors(FAnchors(0, 0, 1, 0));
	BandSlot->SetOffsets(FMargin(32, 24, 32, 64));

	auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	Band->SetContent(Row);
	auto MakeText = [this](const FSlateFontInfo& Font, const FLinearColor& Color)
	{
		auto* Text = WidgetTree->ConstructWidget<UTextBlock>();
		Text->SetFont(Font);
		Text->SetColorAndOpacity(Color);
		Text->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.85f));
		Text->SetShadowOffset(FVector2D(1, 1));
		return Text;
	};
	auto Add = [Row](UWidget* Widget, float Left, float Right = 0.f)
	{
		auto* Slot = Row->AddChildToHorizontalBox(Widget);
		Slot->SetVerticalAlignment(VAlign_Center);
		Slot->SetPadding(FMargin(Left, 0, Right, 0));
		return Slot;
	};
	auto Divider = [this, &Add]()
	{
		auto* Line = WidgetTree->ConstructWidget<UBorder>();
		Line->SetBrushColor(SilentFog::Ember.CopyWithNewOpacity(0.18f));
		auto* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(1); Size->SetHeightOverride(30); Size->SetContent(Line);
		Add(Size, 22, 22);
	};
	FSlateFontInfo LabelFont = SilentFog::Font(13); LabelFont.LetterSpacing = 200;

	FSlateFontInfo TitleFont = SilentFog::Font(21); TitleFont.LetterSpacing = 60;
	TitleLabel = MakeText(TitleFont, FLinearColor(0.92f, 0.90f, 0.84f));
	Add(TitleLabel, 0);
	CaptionLabel = MakeText(SilentFog::LatinFont(16), SilentFog::Ember.CopyWithNewOpacity(0.6f));
	Add(CaptionLabel, 10);
	CountLabel = MakeText(SilentFog::Font(13), SilentFog::Ivory.CopyWithNewOpacity(0.55f));
	Add(CountLabel, 22);
	Divider();
	MoneyLabel = MakeText(SilentFog::LatinFont(28), SilentFog::Ivory);
	Add(MoneyLabel, 0);
	Divider();
	auto* MineHeading = MakeText(LabelFont, SilentFog::Ember);
	MineHeading->SetText(NSLOCTEXT("Shop", "BandMine", "내 구매"));
	Add(MineHeading, 0, 10);
	ItemsLabel = MakeText(SilentFog::Font(14), SilentFog::Ivory.CopyWithNewOpacity(0.75f));
	ItemsLabel->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	ItemsLabel->SetClipping(EWidgetClipping::ClipToBounds);
	Add(ItemsLabel, 0)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	auto* TeamHeading = MakeText(LabelFont, SilentFog::Ember);
	TeamHeading->SetText(NSLOCTEXT("Shop", "BandTeam", "팀"));
	Add(TeamHeading, 22, 8);
	TeamLabel = MakeText(SilentFog::LatinFont(17), SilentFog::Ember);
	Add(TeamLabel, 0);
	// 영문 글꼴에는 한글이 없어 "개"가 네모로 깨지므로, 숫자와 단위를 따로 씁니다.
	auto* TeamUnit = MakeText(SilentFog::Font(13), SilentFog::Ember.CopyWithNewOpacity(0.7f));
	TeamUnit->SetText(NSLOCTEXT("Shop", "BandTeamUnit", "개"));
	Add(TeamUnit, 3);
	LastText.Reset();

	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

void UShopStatusWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);

	TArray<FShopStatusLine> Lines;
	const int32 Money = GatherPurchases(GetOwningPlayer(), Lines);
	FString Items;
	int32 TeamTotal = 0;
	for (const FShopStatusLine& Line : Lines)
	{
		TeamTotal += Line.Team;
		if (Line.Mine <= 0) continue;
		if (!Items.IsEmpty()) Items += TEXT("  ·  ");
		Items += FString::Printf(TEXT("%s ×%d"), *Line.Name.ToString(), Line.Mine);
	}
	if (Items.IsEmpty()) Items = NSLOCTEXT("Shop", "BandNone", "아직 산 물건이 없습니다").ToString();

	int32 Players = 0;
	if (const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr)
		for (const APlayerState* Player : GameState->PlayerArray)
			if (Player && !Player->IsOnlyASpectator()) ++Players;
	const auto* Sessions = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>() : nullptr;
	const bool bInRoom = Sessions && Sessions->IsInRoom();
	const int32 Capacity = Sessions ? Sessions->GetRoomCapacity() : UMultiplayerSessionSubsystem::MaxRoomPlayers;

	const FString Title = bInRoom ? TEXT("대기실") : TEXT("로비");
	const FString Caption = bInRoom ? TEXT("Waiting room") : TEXT("Lobby");
	const FString Count = FString::Printf(TEXT("팀원 %d / %d"), Players, Capacity);
	const FString MoneyText = FText::Format(NSLOCTEXT("Shop", "StatusMoney", "${0}"), FText::AsNumber(Money)).ToString();
	const FString Team = FString::FromInt(TeamTotal);

	const FString Text = Title + TEXT("|") + Count + TEXT("|") + MoneyText + TEXT("|") + Items + TEXT("|") + Team;
	if (Text == LastText) return;
	LastText = Text;
	TitleLabel->SetText(FText::FromString(Title));
	CaptionLabel->SetText(FText::FromString(Caption));
	CountLabel->SetText(FText::FromString(Count));
	MoneyLabel->SetText(FText::FromString(MoneyText));
	ItemsLabel->SetText(FText::FromString(Items));
	TeamLabel->SetText(FText::FromString(Team));
}

int32 UShopStatusWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	const int32 Top = Super::NativePaint(Args, Geometry, CullingRect, Elements, Layer, Style, bEnabled) + 1;
	const FLinearColor Tint = Style.GetColorAndOpacityTint();
	auto LocalRect = [&Geometry](const UWidget* Widget, FVector2D& OutPos, FVector2D& OutSize)
	{
		if (!Widget || !Widget->IsVisible()) return false;
		const FGeometry& G = Widget->GetCachedGeometry();
		OutPos = Geometry.AbsoluteToLocal(G.GetAbsolutePosition());
		OutSize = Geometry.AbsoluteToLocal(G.GetAbsolutePosition() + G.GetAbsoluteSize()) - OutPos;
		return OutSize.X > 0.f;
	};
	FVector2D Pos, Size;
	if (LocalRect(Band, Pos, Size))
		SilentFog::DrawCornerMarks(Elements, Top, Geometry, Pos - FVector2D(4, 4), Size + FVector2D(8, 8), 12.f, SilentFog::Ember * Tint);
	if (LocalRect(TitleLabel, Pos, Size))
		SilentFog::DrawScratchUnderline(Elements, Top, Geometry, Pos + FVector2D(0, Size.Y + 1), 90.f, SilentFog::Ember * Tint);
	return Top;
}
