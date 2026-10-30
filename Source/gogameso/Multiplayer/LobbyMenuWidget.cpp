#include "LobbyMenuWidget.h"
#include "RoomEntryWidget.h"
#include "PlayerEntryWidget.h"
#include "MultiplayerSessionSubsystem.h"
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
	if (auto* Frame = Cast<UBorder>(GetWidgetFromName(TEXT("MenuBackground"))))
		Frame->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.008f, 0.012f, 0.015f, 0.93f), 0.f,
			FLinearColor(0.58f, 0.61f, 0.55f, 0.45f), 1.f));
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
			PanelSlot->SetPosition(FVector2D(-32.f, 56.f));
			PanelSlot->SetSize(FVector2D(420.f, bInRoom ? 440.f : 610.f));
		}
	InviteFriendsButton->SetVisibility(bInRoom ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	StartGameButton->SetVisibility(bInRoom ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	LeaveRoomButton->SetVisibility(bInRoom || !Sessions->IsLobbyWorld() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	// Once joined, keep only room actions in the compact panel.
	for (const FName Name : { FName(TEXT("BrowseButtons")), FName(TEXT("RoomsHeading")), FName(TEXT("RoomsSize")) })
		if (UWidget* Widget = GetWidgetFromName(Name)) Widget->SetVisibility(bInRoom ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	PlayerList->SetVisibility(ESlateVisibility::Collapsed);
	PlayerCountText->SetVisibility(ESlateVisibility::Collapsed);
    TitleText->SetText(bInRoom ? (Sessions->IsHost() ? HostTitle : GuestTitle) : MenuTitle);
    StatusText->SetText(FText::FromString(Sessions->GetStatus()));
    CreateRoomButton->SetIsEnabled(bIdle && !bInRoom);
    FindRoomsButton->SetIsEnabled(bIdle && !bInRoom);
    InviteFriendsButton->SetIsEnabled(bIdle && bInRoom && Sessions->IsLobbyWorld());
    StartGameButton->SetIsEnabled(Sessions->CanStartGame());
    // 방에 들어가기 전 로비에서는 같은 버튼으로 타이틀 화면에 돌아갑니다.
    const bool bReturnToTitle = !bInRoom && Sessions->IsLobbyWorld();
    LeaveRoomButton->SetIsEnabled(bIdle);
    LeaveRoomText->SetText(bReturnToTitle ? ReturnToTitleLabel : (Sessions->IsHost() ? HostLeaveLabel : GuestLeaveLabel));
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
        UGameplayStatics::OpenLevel(this, FName(UMultiplayerSessionSubsystem::TitleMap));
        return;
    }
    Sessions->LeaveRoom();
    RefreshMenu();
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
