#include "Multiplayer/LobbyHUDWidget.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/PlayerController.h"
#include "gogamesoPlayerState.h"
#include "SilentFogStyle.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"

TSharedRef<SWidget> ULobbyHUDWidget::RebuildWidget()
{
	auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;
	auto AddText = [this, Root](const FText& Text, FAnchors Anchors, FVector2D Alignment, FVector2D Offset)
	{
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(Text); Label->SetFont(SilentFog::Font(17));
		Label->SetColorAndOpacity(FLinearColor(0.90f, 0.88f, 0.82f));
		Label->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.85f)); Label->SetShadowOffset(FVector2D(1, 1));
		auto* Slot = Root->AddChildToCanvas(Label);
		Slot->SetAnchors(Anchors); Slot->SetAlignment(Alignment); Slot->SetPosition(Offset); Slot->SetAutoSize(true);
		return Label;
	};
	auto* RosterRows = WidgetTree->ConstructWidget<UVerticalBox>();
	auto* RosterSlot = Root->AddChildToCanvas(RosterRows);
	RosterSlot->SetPosition(FVector2D(32, 28)); RosterSlot->SetAutoSize(true);
	Roster = WidgetTree->ConstructWidget<UTextBlock>();
	Roster->SetFont(SilentFog::Font(17)); Roster->SetColorAndOpacity(SilentFog::Ivory);
	Roster->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.9f)); Roster->SetShadowOffset(FVector2D(1, 1));
	RosterRows->AddChildToVerticalBox(Roster)->SetPadding(FMargin(0, 0, 0, 22));
	NamesColumn = WidgetTree->ConstructWidget<UVerticalBox>();
	RosterRows->AddChildToVerticalBox(NamesColumn);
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
	AddText(NSLOCTEXT("LobbyHUD", "Lobby", "로비"), FAnchors(1, 0), FVector2D(1, 0), FVector2D(-32, 28));
	MoneyLabel = AddText(FText::GetEmpty(), FAnchors(1, 0), FVector2D(1, 0), FVector2D(-32, 74));
	LastMoney = INDEX_NONE;
	auto Rule = [this, Root](FVector2D Position, FAnchors Anchors, FVector2D Alignment, float Width)
	{
		auto* Line = WidgetTree->ConstructWidget<UBorder>(); Line->SetBrushColor(SilentFog::Line);
		auto* Slot = Root->AddChildToCanvas(Line); Slot->SetAnchors(Anchors); Slot->SetAlignment(Alignment);
		Slot->SetPosition(Position); Slot->SetSize(FVector2D(Width, 1));
	};
	Rule(FVector2D(32, 62), FAnchors(0, 0), FVector2D::ZeroVector, 190);
	Rule(FVector2D(-32, 62), FAnchors(1, 0), FVector2D(1, 0), 110);
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

void ULobbyHUDWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	const APlayerController* Owner = GetOwningPlayer();
	if (const auto* Wallet = Owner ? Owner->GetPlayerState<AgogamesoPlayerState>() : nullptr)
		if (Wallet->GetMoney() != LastMoney)
		{
			LastMoney = Wallet->GetMoney();
			MoneyLabel->SetText(FText::Format(NSLOCTEXT("LobbyHUD", "Money", "${0}"), FText::AsNumber(LastMoney)));
		}
	TArray<FString> Names;
	if (const auto* State = GetWorld()->GetGameState())
		for (const APlayerState* Player : State->PlayerArray)
			if (Player && !Player->IsOnlyASpectator()) Names.Add(Player->GetPlayerName().Left(24));
	const auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>();
	const int32 Capacity = Sessions ? Sessions->GetRoomCapacity() : UMultiplayerSessionSubsystem::MaxRoomPlayers;
	FString Text = FString::Printf(TEXT("팀원  %d / %d\n"), Names.Num(), Capacity);
	for (const FString& Name : Names) Text += TEXT("\n•  ") + Name;
	if (Text == LastRoster) return;
	LastRoster = Text;
	Roster->SetText(FText::FromString(FString::Printf(TEXT("팀원 %d/%d"), Names.Num(), Capacity)));
	NamesColumn->ClearChildren();
	for (const FString& Name : Names)
	{
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		NamesColumn->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 0, 0, 8));
		auto* Dot = WidgetTree->ConstructWidget<UBorder>(); Dot->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.55f, 0.72f, 0.50f), 4.f));
		auto* DotSize = WidgetTree->ConstructWidget<USizeBox>(); DotSize->SetWidthOverride(6); DotSize->SetHeightOverride(6); DotSize->SetContent(Dot);
		auto* DotSlot = Row->AddChildToHorizontalBox(DotSize); DotSlot->SetVerticalAlignment(VAlign_Center); DotSlot->SetPadding(FMargin(4, 0, 12, 0));
		auto* NameLabel = WidgetTree->ConstructWidget<UTextBlock>(); NameLabel->SetText(FText::FromString(Name));
		NameLabel->SetFont(SilentFog::Font(16)); NameLabel->SetColorAndOpacity(SilentFog::Ivory);
		NameLabel->SetShadowColorAndOpacity(FLinearColor::Black); NameLabel->SetShadowOffset(FVector2D(1, 1));
		Row->AddChildToHorizontalBox(NameLabel);
	}
}
