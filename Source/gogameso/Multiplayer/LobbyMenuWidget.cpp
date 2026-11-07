#include "LobbyMenuWidget.h"
#include "Rendering/DrawElements.h"
#include "SilentFogStyle.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/ButtonSlot.h"
#include "RoomEntryWidget.h"
#include "PlayerEntryWidget.h"
#include "PlayerVoiceRowWidget.h"
#include "Components/CanvasPanel.h"
#include "MultiplayerSessionSubsystem.h"
#include "LoadingScreenSubsystem.h"
#include "gogamesoPlayerController.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/PanelWidget.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

void ULobbyMenuWidget::NativeConstruct()
{
    Super::NativeConstruct();
	SilentFog::ApplyTypography(WidgetTree);
	TitleText->SetFont(SilentFog::Font(18));
	StatusText->SetFont(SilentFog::Font(14));
	StatusText->SetColorAndOpacity(SilentFog::Muted);
	if (UWidget* Hint = GetWidgetFromName(TEXT("MenuHint"))) Hint->SetVisibility(ESlateVisibility::Collapsed);
	// 설정 버튼은 블루프린트를 고치지 않도록 코드에서 나가기 버튼 바로 위에 끼워 넣습니다.
	if (!SettingsButton)
		if (auto* Actions = Cast<UVerticalBox>(LeaveRoomButton->GetParent()))
		{
			SettingsButton = WidgetTree->ConstructWidget<UButton>();
			auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
			Label->SetText(SettingsLabel);
			Label->SetColorAndOpacity(SilentFog::Ivory);
			SettingsButton->SetContent(Label);
			// 글자 정렬은 나가기 버튼과 같게 맞춥니다.
			if (auto* LeaveLabelSlot = Cast<UButtonSlot>(LeaveRoomText->Slot))
				if (auto* LabelSlot = Cast<UButtonSlot>(Label->Slot))
				{
					LabelSlot->SetHorizontalAlignment(LeaveLabelSlot->GetHorizontalAlignment());
					LabelSlot->SetVerticalAlignment(LeaveLabelSlot->GetVerticalAlignment());
				}
			// 실행 중에 중간에 끼워 넣으면 화면에서는 맨 뒤에 붙으므로, 나가기 버튼부터 뒤의 버튼을 빼서 다시 붙입니다.
			struct FActionSlot { UWidget* Widget; FMargin Padding; EHorizontalAlignment HAlign; EVerticalAlignment VAlign; FSlateChildSize Size; };
			TArray<FActionSlot> Tail;
			for (int32 Index = Actions->GetChildIndex(LeaveRoomButton); Index < Actions->GetChildrenCount(); ++Index)
				if (auto* ChildSlot = Cast<UVerticalBoxSlot>(Actions->GetChildAt(Index)->Slot))
					Tail.Add({ ChildSlot->Content, ChildSlot->GetPadding(), ChildSlot->GetHorizontalAlignment(), ChildSlot->GetVerticalAlignment(), ChildSlot->GetSize() });
			for (const FActionSlot& Item : Tail) Actions->RemoveChild(Item.Widget);
			auto* SettingsSlot = Actions->AddChildToVerticalBox(SettingsButton);
			if (!Tail.IsEmpty())
			{
				SettingsSlot->SetHorizontalAlignment(Tail[0].HAlign);
				SettingsSlot->SetVerticalAlignment(Tail[0].VAlign);
			}
			for (const FActionSlot& Item : Tail)
			{
				auto* ItemSlot = Actions->AddChildToVerticalBox(Item.Widget);
				ItemSlot->SetPadding(Item.Padding);
				ItemSlot->SetHorizontalAlignment(Item.HAlign);
				ItemSlot->SetVerticalAlignment(Item.VAlign);
				ItemSlot->SetSize(Item.Size);
			}
			SettingsButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleSettings);
		}
	for (auto* Button : { CreateRoomButton.Get(), FindRoomsButton.Get(), InviteFriendsButton.Get(), StartGameButton.Get(), SettingsButton.Get(), LeaveRoomButton.Get(), CloseMenuButton.Get() })
	{
		if (!Button) continue;
		FButtonStyle Style = Button->GetStyle();
		Style.Normal = FSlateRoundedBoxBrush(FLinearColor::Transparent, 0.f);
		Style.Hovered = FSlateRoundedBoxBrush(FLinearColor(0.86f, 0.85f, 0.78f, 0.10f), 0.f);
		Style.Pressed = FSlateRoundedBoxBrush(FLinearColor(0.86f, 0.85f, 0.78f, 0.18f), 0.f);
		Button->SetStyle(Style);
		if (auto* Label = Cast<UTextBlock>(Button->GetContent()))
		{
			Label->SetFont(SilentFog::Font(17));
			Label->SetAutoWrapText(false);
			if (auto* LabelSlot = Cast<UButtonSlot>(Label->Slot)) LabelSlot->SetPadding(FMargin(12, 8));
		}
		if (auto* ActionSlot = Cast<UVerticalBoxSlot>(Button->Slot)) ActionSlot->SetPadding(FMargin(0, 0, 0, 3));
	}

	if (auto* Frame = Cast<UBorder>(GetWidgetFromName(TEXT("MenuBackground"))))
	{
		Frame->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.008f, 0.012f, 0.015f, 0.78f), 2.f,
			FLinearColor(0.58f, 0.61f, 0.55f, 0.45f), 1.f));
		// 플레이어 음성 판은 블루프린트를 고치지 않도록 코드에서 메뉴 판 왼쪽에 붙입니다.
		if (!VoicePanel)
			if (auto* Canvas = Cast<UCanvasPanel>(Frame->GetParent()))
			{
				VoicePanel = WidgetTree->ConstructWidget<UBorder>();
				VoicePanel->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.008f, 0.012f, 0.015f, 0.78f), 2.f,
					FLinearColor(0.58f, 0.61f, 0.55f, 0.45f), 1.f));
				VoicePanel->SetPadding(FMargin(18, 14));
				auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
				VoicePanel->SetContent(Column);
				auto* Heading = WidgetTree->ConstructWidget<UTextBlock>();
				Heading->SetText(VoiceHeading);
				Heading->SetFont(SilentFog::Font(15));
				Heading->SetColorAndOpacity(SilentFog::Muted);
				Column->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0, 0, 0, 6));
				VoiceRows = WidgetTree->ConstructWidget<UVerticalBox>();
				Column->AddChildToVerticalBox(VoiceRows);
				VoiceEmptyText = WidgetTree->ConstructWidget<UTextBlock>();
				VoiceEmptyText->SetText(VoiceEmptyLabel);
				VoiceEmptyText->SetFont(SilentFog::Font(14));
				VoiceEmptyText->SetColorAndOpacity(SilentFog::Muted);
				Column->AddChildToVerticalBox(VoiceEmptyText)->SetPadding(FMargin(0, 4));
				// 방 안의 메뉴 판(폭 290)과 같은 높이에서 12만큼 띄워 왼쪽에 둡니다.
				auto* VoiceSlot = Canvas->AddChildToCanvas(VoicePanel);
				VoiceSlot->SetAnchors(FAnchors(1.f, 0.f));
				VoiceSlot->SetAlignment(FVector2D(1.f, 0.f));
				VoiceSlot->SetPosition(FVector2D(-32.f - 290.f - 12.f, 120.f));
				VoiceSlot->SetAutoSize(true);
				VoicePanel->SetVisibility(ESlateVisibility::Collapsed);
			}
	}
    SetIsFocusable(true);
    Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>();
    CreateRoomButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleCreate);
    FindRoomsButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleFind);
    InviteFriendsButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleInvite);
    StartGameButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleStart);
    LeaveRoomButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleLeave);
    CloseMenuButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClose);
    // UI 표시 데이터만 갱신합니다. 실제 온라인 처리와 권한 검사는 기존 서브시스템이 담당합니다.
    RefreshMenu();
    GetWorld()->GetTimerManager().SetTimer(RefreshTimer, this, &ThisClass::RefreshMenu, 0.25f, true);
}
void ULobbyMenuWidget::NativeDestruct()
{
    if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(RefreshTimer);
    RoomEntries.Reset();
    LastSearchRevision = INDEX_NONE;
    LastPlayersSignature.Empty();
    LastVoiceSignature.Empty();
    Super::NativeDestruct();
}
void ULobbyMenuWidget::RefreshMenu()
{
    if (!Sessions || !IsVisible()) return;
    const bool bInRoom = Sessions->IsInRoom();
    const bool bIdle = !Sessions->IsBusy();
	if (UWidget* Panel = GetWidgetFromName(TEXT("MenuBackground")))
		if (auto* PanelSlot = Cast<UCanvasPanelSlot>(Panel->Slot))
		{
			PanelSlot->SetAnchors(FAnchors(1.f, 0.f));
			PanelSlot->SetAlignment(FVector2D(1.f, 0.f));
			PanelSlot->SetPosition(FVector2D(-32.f, 120.f));
			// 설정 버튼 한 줄(45)만큼 높습니다.
			PanelSlot->SetSize(FVector2D(bInRoom ? 290.f : 390.f, bInRoom ? 305.f : (Sessions->GetRooms().IsEmpty() ? 485.f : 615.f)));
		}
	InviteFriendsButton->SetVisibility(bInRoom ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	StartGameButton->SetVisibility(bInRoom ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	LeaveRoomButton->SetVisibility(ESlateVisibility::Visible);
	// Once joined, keep only room actions in the compact panel.
	for (const FName Name : { FName(TEXT("BrowseButtons")), FName(TEXT("RoomsHeading")), FName(TEXT("RoomsSize")) })
		if (UWidget* Widget = GetWidgetFromName(Name)) Widget->SetVisibility(bInRoom ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	if (UWidget* Results = GetWidgetFromName(TEXT("RoomsSize"))) Results->SetVisibility(!bInRoom && !Sessions->GetRooms().IsEmpty() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	CloseMenuButton->SetVisibility(bInRoom ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	PlayerList->SetVisibility(ESlateVisibility::Collapsed);
	PlayerCountText->SetVisibility(ESlateVisibility::Collapsed);
    TitleText->SetText(FText::FromString(bInRoom ? TEXT("TAB · 로비 메뉴") : TEXT("함께할 팀 찾기")));
    StatusText->SetText(FText::FromString(Sessions->GetStatus()));
    CreateRoomButton->SetIsEnabled(bIdle && !bInRoom);
    FindRoomsButton->SetIsEnabled(bIdle && !bInRoom);
    InviteFriendsButton->SetIsEnabled(bIdle && bInRoom && Sessions->IsLobbyWorld());
    StartGameButton->SetIsEnabled(Sessions->CanStartGame());
    // 방에 들어가기 전 로비에서는 같은 버튼으로 타이틀 화면에 돌아갑니다.
    const bool bReturnToTitle = !bInRoom && Sessions->IsLobbyWorld();
    // 게임 중 방장은 방을 없애지 않고 모두를 방(로비)으로 데려갑니다.
    const bool bReturnToRoom = bInRoom && Sessions->IsHost() && !Sessions->IsLobbyWorld();
    LeaveRoomButton->SetIsEnabled(bIdle);
    LeaveRoomText->SetText(bReturnToTitle ? ReturnToTitleLabel : bReturnToRoom ? ReturnToRoomLabel : (Sessions->IsHost() ? HostLeaveLabel : GuestLeaveLabel));
    EmptyRoomsText->SetVisibility(!bInRoom && Sessions->GetRooms().IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

    if (LastSearchRevision != Sessions->GetSearchRevision())
    {
        LastSearchRevision = Sessions->GetSearchRevision();
        RoomList->ClearChildren();
        RoomEntries.Reset();
        if (RoomEntryClass)
            for (int32 Index = 0; Index < Sessions->GetRooms().Num(); ++Index)
            {
                auto* Row = CreateWidget<URoomEntryWidget>(GetOwningPlayer(), RoomEntryClass);
                if (!Row) continue;
                RoomList->AddChild(Row);
                Row->Setup(Sessions, Index, LastSearchRevision);
                RoomEntries.Add(Row);
            }
    }
    for (URoomEntryWidget* Row : RoomEntries) if (Row) Row->RefreshAvailability();

    TArray<APlayerState*> Players;
    FString Signature;
    if (bInRoom)
        if (const AGameStateBase* State = GetWorld()->GetGameState())
            for (APlayerState* Player : State->PlayerArray)
            {
                if (!Player || Player->IsOnlyASpectator()) continue;
                Players.Add(Player);
                Signature += FString::Printf(TEXT("%s|%s|%s;"), *Player->GetPathName(), *Player->GetPlayerName(), *Player->GetUniqueId().ToString());
            }
    const FString HostId = Sessions->GetHostPlayerId();
    Signature += HostId;
    FFormatNamedArguments Args;
    Args.Add(TEXT("Count"), Players.Num());
    Args.Add(TEXT("Capacity"), UMultiplayerSessionSubsystem::MaxRoomPlayers);
    PlayerCountText->SetText(FText::Format(PlayerCountFormat, Args));
    if (Signature != LastPlayersSignature)
    {
        LastPlayersSignature = Signature;
        PlayerList->ClearChildren();
        if (PlayerEntryClass)
            for (APlayerState* Player : Players)
            {
                auto* Row = CreateWidget<UPlayerEntryWidget>(GetOwningPlayer(), PlayerEntryClass);
                if (!Row) continue;
                PlayerList->AddChild(Row);
                Row->Setup(Player->GetPlayerName(), Player->GetUniqueId().IsValid() && Player->GetUniqueId().ToString() == HostId,
                    GetOwningPlayer() && Player == GetOwningPlayer()->PlayerState);
            }
    }

    // 방에 있는 다른 플레이어마다 음성 볼륨 막대를 둡니다. 방장과 참가자 모두 자기 화면에서만 적용됩니다.
    if (VoicePanel)
    {
        VoicePanel->SetVisibility(bInRoom ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
        TArray<APlayerState*> Others;
        FString VoiceSignature;
        for (APlayerState* Player : Players)
        {
            if (GetOwningPlayer() && Player == GetOwningPlayer()->PlayerState) continue;
            Others.Add(Player);
            VoiceSignature += Player->GetPathName() + TEXT(";");
        }
        if (VoiceSignature != LastVoiceSignature)
        {
            LastVoiceSignature = VoiceSignature;
            VoiceRows->ClearChildren();
            for (APlayerState* Player : Others)
            {
                auto* Row = CreateWidget<UPlayerVoiceRowWidget>(GetOwningPlayer(), UPlayerVoiceRowWidget::StaticClass());
                if (!Row) continue;
                Row->Setup(Player);
                VoiceRows->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 4));
            }
        }
        VoiceEmptyText->SetVisibility(Others.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}
void ULobbyMenuWidget::HandleCreate() { if (Sessions) Sessions->CreateRoom(); RefreshMenu(); }
void ULobbyMenuWidget::HandleFind() { if (Sessions) Sessions->FindRooms(); RefreshMenu(); }
void ULobbyMenuWidget::HandleInvite() { if (Sessions) Sessions->InviteFriends(); RefreshMenu(); }
void ULobbyMenuWidget::HandleStart() { if (Sessions) Sessions->StartGame(); RefreshMenu(); }
void ULobbyMenuWidget::HandleLeave()
{
    if (!Sessions) return;
    if (!Sessions->IsInRoom() && Sessions->IsLobbyWorld() && !Sessions->IsBusy())
    {
        if (ULoadingScreenSubsystem* Loading = GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>())
            Loading->ShowMessage(FText::FromString(TEXT("타이틀로 돌아가는 중")));
        UGameplayStatics::OpenLevel(this, FName(UMultiplayerSessionSubsystem::TitleMap));
        return;
    }
    if (Sessions->IsInRoom() && Sessions->IsHost() && !Sessions->IsLobbyWorld())
    {
        if (Sessions->ReturnPartyToLobby()) HandleClose();
        RefreshMenu();
        return;
    }
    Sessions->LeaveRoom();
    RefreshMenu();
}
void ULobbyMenuWidget::HandleSettings()
{
    if (auto* PC = Cast<AgogamesoPlayerController>(GetOwningPlayer())) PC->OpenSettings();
}
void ULobbyMenuWidget::HandleClose()
{
    if (auto* PC = Cast<AgogamesoPlayerController>(GetOwningPlayer())) PC->ToggleMultiplayerMenu();
}
FReply ULobbyMenuWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    // 버튼에 포커스가 있어도 Tab은 메뉴를 닫습니다.
    if (Event.GetKey() == EKeys::Tab) { HandleClose(); return FReply::Handled(); }
    return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

int32 ULobbyMenuWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry,
    const FSlateRect& CullingRect, FSlateWindowElementList& Elements, int32 Layer,
    const FWidgetStyle& Style, bool bEnabled) const
{
    int32 Top = Super::NativePaint(Args, Geometry, CullingRect, Elements, Layer, Style, bEnabled);
    for (const auto* Button : { CreateRoomButton.Get(), FindRoomsButton.Get(), InviteFriendsButton.Get(), StartGameButton.Get(), SettingsButton.Get(), LeaveRoomButton.Get(), CloseMenuButton.Get() })
    {
        if (!Button || !Button->IsVisible() || !Button->GetIsEnabled() || !(Button->IsHovered() || Button->HasKeyboardFocus())) continue;
        const FGeometry& ButtonGeometry = Button->GetPaintSpaceGeometry();
        TArray<FVector2D> Points = {
            Geometry.AbsoluteToLocal(ButtonGeometry.LocalToAbsolute(FVector2D(2, 6))),
            Geometry.AbsoluteToLocal(ButtonGeometry.LocalToAbsolute(FVector2D(2, ButtonGeometry.GetLocalSize().Y - 6))) };
        FSlateDrawElement::MakeLines(Elements, ++Top, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, SilentFog::Ivory, true, 2);
    }
    return Top;
}
