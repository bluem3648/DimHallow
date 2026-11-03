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
	FSlateFontInfo TitleFont = SilentFog::Font(21); TitleFont.LetterSpacing = 60;
	TitleText->SetFont(TitleFont);
	TitleText->SetColorAndOpacity(FLinearColor(0.92f, 0.90f, 0.84f));
	StatusText->SetFont(SilentFog::Font(13));
	StatusText->SetColorAndOpacity(SilentFog::Ivory.CopyWithNewOpacity(0.55f));
	// 구역 이름은 작은 양피지색 글씨로, 옆에 가는 선을 긋습니다(선은 NativePaint).
	if (auto* RoomsHeading = Cast<UTextBlock>(GetWidgetFromName(TEXT("RoomsHeading"))))
	{
		FSlateFontInfo HeadingFont = SilentFog::Font(13); HeadingFont.LetterSpacing = 200;
		RoomsHeading->SetFont(HeadingFont);
		RoomsHeading->SetColorAndOpacity(SilentFog::Ember);
	}
	EmptyRoomsText->SetText(EmptyRoomsLabel);
	EmptyRoomsText->SetFont(SilentFog::Font(14));
	EmptyRoomsText->SetColorAndOpacity(SilentFog::Ivory.CopyWithNewOpacity(0.45f));
	EmptyRoomsText->SetJustification(ETextJustify::Center);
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
	// 버튼은 바탕 없이 글씨만 둡니다. 아래 메뉴는 마우스를 올리면 손그림 화살표가, 방 검색 버튼은 글씨만 밝아집니다.
	ArrowButtons.Reset(); ArrowHighlight.Reset(); PlainButtons.Reset(); PlainHighlight.Reset();
	for (auto* Button : { CreateRoomButton.Get(), FindRoomsButton.Get(), InviteFriendsButton.Get(), StartGameButton.Get(), SettingsButton.Get(), LeaveRoomButton.Get(), CloseMenuButton.Get() })
	{
		if (!Button) continue;
		FButtonStyle Style = Button->GetStyle();
		Style.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
		Style.Hovered = Style.Pressed = Style.Disabled = Style.Normal;
		SilentFog::ApplyButtonSounds(Style);
		Button->SetStyle(Style);
		if (auto* Label = Cast<UTextBlock>(Button->GetContent()))
		{
			Label->SetFont(SilentFog::Font(16));
			Label->SetAutoWrapText(false);
			if (auto* LabelSlot = Cast<UButtonSlot>(Label->Slot)) LabelSlot->SetPadding(FMargin(12, 6));
		}
		if (auto* ActionSlot = Cast<UVerticalBoxSlot>(Button->Slot)) ActionSlot->SetPadding(FMargin(0, 0, 0, 1));
		const bool bSearchAction = Button == CreateRoomButton || Button == FindRoomsButton;
		(bSearchAction ? PlainButtons : ArrowButtons).Add(Button);
		(bSearchAction ? PlainHighlight : ArrowHighlight).Add(0.f);
	}

	if (auto* Frame = Cast<UBorder>(GetWidgetFromName(TEXT("MenuBackground"))))
	{
		Frame->SetBrush(SilentFog::PanelBrush(0.94f));
		// 플레이어 음성 판은 블루프린트를 고치지 않도록 코드에서 메뉴 판 왼쪽에 붙입니다.
		if (!VoicePanel)
			if (auto* Canvas = Cast<UCanvasPanel>(Frame->GetParent()))
			{
				VoicePanel = WidgetTree->ConstructWidget<UBorder>();
				VoicePanel->SetBrush(SilentFog::PanelBrush(0.94f));
				VoicePanel->SetPadding(FMargin(20, 16));
				auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
				VoicePanel->SetContent(Column);
				auto* Heading = WidgetTree->ConstructWidget<UTextBlock>();
				Heading->SetText(VoiceHeading);
				FSlateFontInfo VoiceHeadingFont = SilentFog::Font(13); VoiceHeadingFont.LetterSpacing = 200;
				Heading->SetFont(VoiceHeadingFont);
				Heading->SetColorAndOpacity(SilentFog::Ember);
				Column->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0, 0, 0, 8));
				VoiceRows = WidgetTree->ConstructWidget<UVerticalBox>();
				Column->AddChildToVerticalBox(VoiceRows);
				VoiceEmptyText = WidgetTree->ConstructWidget<UTextBlock>();
				VoiceEmptyText->SetText(VoiceEmptyLabel);
				VoiceEmptyText->SetFont(SilentFog::Font(14));
				VoiceEmptyText->SetColorAndOpacity(SilentFog::Ivory.CopyWithNewOpacity(0.45f));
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
    TitleText->SetText(bInRoom ? RoomTitle : SearchTitle);
    const FString Status = Sessions->GetStatus();
    StatusText->SetText(FText::FromString(Status));
    // 실패·거절 안내는 붉은 잉크로 쓰고 왼쪽에 세로 획을 긋습니다.
    bStatusIsWarning = false;
    for (const TCHAR* Word : { TEXT("않았"), TEXT("실패"), TEXT("못했"), TEXT("없습니다"), TEXT("아닙니다"), TEXT("가득"), TEXT("지연"), TEXT("사용할 수 없")})
        bStatusIsWarning |= Status.Contains(Word);
    StatusText->SetColorAndOpacity(bStatusIsWarning ? SilentFog::RedInk : SilentFog::Ivory.CopyWithNewOpacity(0.55f));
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

FLinearColor ULobbyMenuWidget::GetRestingLabelColor(const UButton* Button) const
{
    // 방을 나가거나 끝내는 버튼은 붉은 잉크로 둡니다. 로비에서 타이틀로 가는 경우는 평범한 색입니다.
    if (Button == LeaveRoomButton && Sessions && Sessions->IsInRoom()) return SilentFog::RedInk;
    return SilentFog::Ivory.CopyWithNewOpacity(0.78f);
}

void ULobbyMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    auto Update = [this, InDeltaTime](UButton* Button, float& Highlight, float ArrowRoom)
    {
        if (!Button) return;
        const bool bOn = Button->IsVisible() && Button->GetIsEnabled() && (Button->IsHovered() || Button->HasKeyboardFocus());
        Highlight = FMath::FInterpTo(Highlight, bOn ? 1.f : 0.f, InDeltaTime, HoverAnimSpeed);
        if (FMath::Abs(Highlight - (bOn ? 1.f : 0.f)) < 0.002f) Highlight = bOn ? 1.f : 0.f;
        auto* Label = Cast<UTextBlock>(Button->GetContent());
        if (!Label) return;
        FLinearColor Color = FMath::Lerp(GetRestingLabelColor(Button), FLinearColor(0.97f, 0.95f, 0.88f, 1.f), Button == LeaveRoomButton && Sessions && Sessions->IsInRoom() ? Highlight * 0.4f : Highlight);
        if (!Button->GetIsEnabled()) Color.A *= 0.4f;
        Label->SetColorAndOpacity(Color);
        // 화살표가 나오는 버튼은 글씨를 오른쪽으로 밀어 자리를 만듭니다.
        if (ArrowRoom > 0.f)
            if (auto* LabelSlot = Cast<UButtonSlot>(Label->Slot)) LabelSlot->SetPadding(FMargin(12 + ArrowRoom * Highlight, 6, 12, 6));
    };
    for (int32 i = 0; i < ArrowButtons.Num(); ++i) Update(ArrowButtons[i], ArrowHighlight[i], 34.f);
    for (int32 i = 0; i < PlainButtons.Num(); ++i) Update(PlainButtons[i], PlainHighlight[i], 0.f);
}

int32 ULobbyMenuWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry,
    const FSlateRect& CullingRect, FSlateWindowElementList& Elements, int32 Layer,
    const FWidgetStyle& Style, bool bEnabled) const
{
    const int32 Top = Super::NativePaint(Args, Geometry, CullingRect, Elements, Layer, Style, bEnabled) + 1;
    const FLinearColor Tint = Style.GetColorAndOpacityTint();
    // 자식 위치는 이 위젯이 마지막으로 배치된 기하에서 잽니다.
    const FGeometry& Own = GetCachedGeometry();
    auto LocalRect = [&Own](const UWidget* Widget, FVector2D& OutPos, FVector2D& OutSize)
    {
        if (!Widget || !Widget->IsVisible()) return false;
        const FGeometry& G = Widget->GetCachedGeometry();
        OutPos = Own.AbsoluteToLocal(G.GetAbsolutePosition());
        OutSize = Own.AbsoluteToLocal(G.GetAbsolutePosition() + G.GetAbsoluteSize()) - OutPos;
        return OutSize.X > 0.f;
    };
    auto Line = [&](FVector2D From, FVector2D To, const FLinearColor& Color, float Thickness)
    {
        FSlateDrawElement::MakeLines(Elements, Top, Geometry.ToPaintGeometry(), TArray<FVector2D>{ From, To }, ESlateDrawEffect::None, Color * Tint, true, Thickness);
    };
    FVector2D Pos, Size;

    // 판 네 모서리의 꺾쇠
    FVector2D PanelPos, PanelSize;
    const bool bPanel = LocalRect(GetWidgetFromName(TEXT("MenuBackground")), PanelPos, PanelSize);
    if (bPanel) SilentFog::DrawCornerMarks(Elements, Top, Geometry, PanelPos - FVector2D(4, 4), PanelSize + FVector2D(8, 8), 12.f, SilentFog::Ember * Tint);
    if (LocalRect(VoicePanel, Pos, Size)) SilentFog::DrawCornerMarks(Elements, Top, Geometry, Pos - FVector2D(4, 4), Size + FVector2D(8, 8), 12.f, SilentFog::Ember * Tint);

    // 제목 아래 긁힌 밑줄과 오른쪽 영문 부제
    if (LocalRect(TitleText, Pos, Size))
    {
        const float TextWidth = TitleText->GetDesiredSize().X;
        SilentFog::DrawScratchUnderline(Elements, Top, Geometry, Pos + FVector2D(0, Size.Y + 1), 120.f, SilentFog::Ember * Tint);
        const FSlateFontInfo CaptionFont = SilentFog::LatinFont(15);
        FSlateDrawElement::MakeText(Elements, Top, Geometry.ToPaintGeometry(FVector2D(200, 24), FSlateLayoutTransform(Pos + FVector2D(TextWidth + 10, Size.Y * 0.5f - 7))),
            (Sessions && Sessions->IsInRoom() ? RoomCaption : SearchCaption).ToString(), CaptionFont, ESlateDrawEffect::None, SilentFog::Ember.CopyWithNewOpacity(0.6f) * Tint);
    }

    // 실패 안내 옆의 붉은 세로 획
    if (bStatusIsWarning && LocalRect(StatusText, Pos, Size))
        Line(Pos + FVector2D(-8, 2), Pos + FVector2D(-8, Size.Y - 2), SilentFog::RedInk, 1.f);

    // "참가 가능한 방" 옆의 가는 선
    const UWidget* RoomsHeading = GetWidgetFromName(TEXT("RoomsHeading"));
    if (bPanel && LocalRect(RoomsHeading, Pos, Size))
    {
        const float Start = Pos.X + RoomsHeading->GetDesiredSize().X + 10.f;
        const float End = PanelPos.X + PanelSize.X - 22.f;
        if (End > Start) Line(FVector2D(Start, Pos.Y + Size.Y * 0.5f), FVector2D(End, Pos.Y + Size.Y * 0.5f), SilentFog::Ember.CopyWithNewOpacity(0.15f), 1.f);
    }

    // 아래 메뉴 위의 구분선, 그리고 마우스를 올린 메뉴의 손그림 화살표
    bool bDivider = false;
    for (int32 i = 0; i < ArrowButtons.Num(); ++i)
    {
        if (!LocalRect(ArrowButtons[i], Pos, Size)) continue;
        if (!bDivider)
        {
            Line(FVector2D(Pos.X + 4, Pos.Y - 4), FVector2D(Pos.X + Size.X - 4, Pos.Y - 4), SilentFog::Ember.CopyWithNewOpacity(0.12f), 1.f);
            bDivider = true;
        }
        const float A = ArrowHighlight.IsValidIndex(i) ? ArrowHighlight[i] : 0.f;
        if (A <= 0.01f) continue;
        FLinearColor Color = SilentFog::Ember * Tint; Color.A *= A;
        SilentFog::DrawScratchArrow(Elements, Top, Geometry, Pos + FVector2D(10, (Size.Y - 14 * 0.9f) * 0.5f - 2.f), 0.9f, Color, A);
    }
    return Top;
}
