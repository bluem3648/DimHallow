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
#include "Styling/CoreStyle.h"

TSharedRef<SWidget> ULobbyHUDWidget::RebuildWidget()
{
	auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;
	auto AddText = [this, Root](const FText& Text, FAnchors Anchors, FVector2D Alignment, FVector2D Offset)
	{
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(Text); Label->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 15));
		Label->SetColorAndOpacity(FLinearColor(0.90f, 0.88f, 0.82f));
		Label->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.85f)); Label->SetShadowOffset(FVector2D(1, 1));
		auto* Slot = Root->AddChildToCanvas(Label);
		Slot->SetAnchors(Anchors); Slot->SetAlignment(Alignment); Slot->SetPosition(Offset); Slot->SetAutoSize(true);
		return Label;
	};
	Roster = AddText(FText::GetEmpty(), FAnchors(0, 0), FVector2D::ZeroVector, FVector2D(32, 32));
	Roster->RemoveFromParent();
	auto* RosterFrame = WidgetTree->ConstructWidget<UBorder>();
	RosterFrame->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.008f, 0.012f, 0.015f, 0.72f), 0.f,
		FLinearColor(0.55f, 0.59f, 0.54f, 0.38f), 1.f));
	RosterFrame->SetPadding(FMargin(22, 18)); RosterFrame->SetContent(Roster);
	auto* FrameSlot = Root->AddChildToCanvas(RosterFrame);
	FrameSlot->SetPosition(FVector2D(32, 32)); FrameSlot->SetAutoSize(true);
	AddText(NSLOCTEXT("LobbyHUD", "Hint", "TAB · 로비 메뉴\nW A S D · 이동"), FAnchors(0, 1), FVector2D(0, 1), FVector2D(32, -32));
	AddText(NSLOCTEXT("LobbyHUD", "Lobby", "로비"), FAnchors(1, 0), FVector2D(1, 0), FVector2D(-32, 32));
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

void ULobbyHUDWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	TArray<FString> Names;
	if (const auto* State = GetWorld()->GetGameState())
		for (const APlayerState* Player : State->PlayerArray)
			if (Player && !Player->IsOnlyASpectator()) Names.Add(Player->GetPlayerName().Left(24));
	FString Text = FString::Printf(TEXT("LOBBY / 팀원  %d / %d\n"), Names.Num(), UMultiplayerSessionSubsystem::MaxRoomPlayers);
	for (const FString& Name : Names) Text += TEXT("\n·  ") + Name;
	if (Text != LastRoster) { LastRoster = Text; Roster->SetText(FText::FromString(Text)); }
}
