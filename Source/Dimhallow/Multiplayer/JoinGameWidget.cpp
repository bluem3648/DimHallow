#include "Multiplayer/JoinGameWidget.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Shop/RoomBank.h"
#include "SilentFogStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Brushes/SlateColorBrush.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"

void UJoinGameRoomRow::Join()
{
	if (Owner) Owner->JoinRoom(RoomIndex, SearchRevision);
}

void UJoinGameSlotRow::Pick()
{
	if (Owner) Owner->PickSlot(SlotIndex, bContinue);
}

namespace
{
	/** Money as the shop writes it, such as $1,240 */
	FString SlotMoney(int32 Money)
	{
		return TEXT("$") + FText::AsNumber(Money).ToString();
	}

	/** When a slot was saved, in this computer's time, such as 11월 28일 14:05 */
	FString SlotDate(const FDateTime& SavedAt)
	{
		const FDateTime Local = SavedAt + (FDateTime::Now() - FDateTime::UtcNow());
		return FString::Printf(TEXT("%d월 %d일 %02d:%02d"), Local.GetMonth(), Local.GetDay(), Local.GetHour(), Local.GetMinute());
	}
}

TSharedRef<SWidget> UJoinGameWidget::RebuildWidget()
{
	ArrowButtons.Reset(); ArrowSpaces.Reset(); ArrowLabels.Reset(); ArrowHighlight.Reset();
	const FLinearColor RestingLabel = SilentFog::Ivory.CopyWithNewOpacity(0.78f);
	auto MakeText = [this](const FText& Text, int32 Size, const FLinearColor& Color, int32 LetterSpacing = 0)
	{
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(Text);
		FSlateFontInfo Font = SilentFog::Font(Size); Font.LetterSpacing = LetterSpacing;
		Label->SetFont(Font);
		Label->SetColorAndOpacity(Color);
		return Label;
	};
	auto BareStyle = [](UButton* Button)
	{
		FButtonStyle Style = Button->GetStyle();
		Style.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
		Style.Hovered = Style.Pressed = Style.Disabled = Style.Normal;
		Style.NormalPadding = Style.PressedPadding = FMargin(0);
		SilentFog::ApplyButtonSounds(Style);
		Button->SetStyle(Style);
	};
	// 글씨만 있는 버튼이고, 마우스를 올리면 앞의 빈자리가 늘어나며 손그림 화살표가 그려집니다(화살표는 NativePaint).
	auto MakeArrowButton = [this, MakeText, BareStyle, RestingLabel](const FText& Text, int32 Size, int32 LetterSpacing)
	{
		auto* Button = WidgetTree->ConstructWidget<UButton>();
		BareStyle(Button);
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		auto* Space = WidgetTree->ConstructWidget<USizeBox>();
		Space->SetWidthOverride(0);
		Row->AddChildToHorizontalBox(Space)->SetVerticalAlignment(VAlign_Center);
		UTextBlock* Label = MakeText(Text, Size, RestingLabel, LetterSpacing);
		Row->AddChildToHorizontalBox(Label)->SetVerticalAlignment(VAlign_Center);
		Button->SetContent(Row);
		if (auto* RowSlot = Cast<UButtonSlot>(Row->Slot)) { RowSlot->SetHorizontalAlignment(HAlign_Left); RowSlot->SetPadding(FMargin(8, 6)); }
		ArrowButtons.Add(Button); ArrowSpaces.Add(Space); ArrowLabels.Add(Label); ArrowHighlight.Add(0.f);
		return Button;
	};
	// 구역 이름은 작은 양피지색 글씨이고, 오른쪽으로 가는 선을 칸 끝까지 긋습니다.
	auto MakeSection = [this, MakeText](UVerticalBox* Column, const FText& Text)
	{
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Row->AddChildToHorizontalBox(MakeText(Text, 13, SilentFog::Ember, 200))->SetVerticalAlignment(VAlign_Center);
		auto* Rule = WidgetTree->ConstructWidget<UBorder>();
		Rule->SetBrushColor(SilentFog::Ember.CopyWithNewOpacity(0.15f));
		auto* RuleSize = WidgetTree->ConstructWidget<USizeBox>();
		RuleSize->SetHeightOverride(1); RuleSize->SetContent(Rule);
		auto* RuleSlot = Row->AddChildToHorizontalBox(RuleSize);
		RuleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		RuleSlot->SetVerticalAlignment(VAlign_Center);
		RuleSlot->SetPadding(FMargin(10, 0, 0, 0));
		Column->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 0, 0, 10));
	};
	// 설정 창처럼 이름은 왼쪽, 값은 오른쪽에 둡니다.
	auto AddInfoRow = [this, MakeText, RestingLabel](UVerticalBox* Column, const FText& Name, UWidget* Value)
	{
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Row->AddChildToHorizontalBox(MakeText(Name, 16, RestingLabel))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Row->AddChildToHorizontalBox(Value)->SetVerticalAlignment(VAlign_Center);
		Column->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 5));
	};

	// 설정 창과 같은 틀: 화면을 어둡게 덮고 가운데에 각진 어두운 판을 둡니다.
	auto* Dim = WidgetTree->ConstructWidget<UBorder>();
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.7f));
	Dim->SetHorizontalAlignment(HAlign_Center);
	Dim->SetVerticalAlignment(VAlign_Center);
	auto* Frame = WidgetTree->ConstructWidget<UBorder>();
	Frame->SetBrush(SilentFog::PanelBrush(0.96f));
	Frame->SetPadding(FMargin(44, 30));
	Dim->SetContent(Frame);
	FrameWidget = Frame;
	auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Frame->SetContent(Column);

	auto* HeadingRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	HeadingRow->AddChildToHorizontalBox(MakeText(HeadingLabel, 30, SilentFog::Ivory, 120))->SetVerticalAlignment(VAlign_Bottom);
	auto* Caption = WidgetTree->ConstructWidget<UTextBlock>();
	Caption->SetText(CaptionLabel);
	FSlateFontInfo CaptionFont = SilentFog::LatinFont(19); CaptionFont.LetterSpacing = 80;
	Caption->SetFont(CaptionFont);
	Caption->SetColorAndOpacity(SilentFog::Ember.CopyWithNewOpacity(0.6f));
	auto* CaptionSlot = HeadingRow->AddChildToHorizontalBox(Caption);
	CaptionSlot->SetVerticalAlignment(VAlign_Bottom); CaptionSlot->SetPadding(FMargin(12, 0, 0, 3));
	Column->AddChildToVerticalBox(HeadingRow);
	HeadingUnderline = WidgetTree->ConstructWidget<USizeBox>();
	HeadingUnderline->SetWidthOverride(150); HeadingUnderline->SetHeightOverride(10);
	auto* UnderlineSlot = Column->AddChildToVerticalBox(HeadingUnderline);
	UnderlineSlot->SetHorizontalAlignment(HAlign_Left); UnderlineSlot->SetPadding(FMargin(0, 2, 0, 18));

	auto* Columns = WidgetTree->ConstructWidget<UHorizontalBox>();
	Column->AddChildToVerticalBox(Columns);

	// 왼쪽: 새 방. 방장 이름과 정원을 보여 주고 아래에 방 만들기 버튼을 둡니다.
	auto* NewRoom = WidgetTree->ConstructWidget<UVerticalBox>();
	auto* NewRoomSize = WidgetTree->ConstructWidget<USizeBox>();
	NewRoomSize->SetWidthOverride(270); NewRoomSize->SetContent(NewRoom);
	Columns->AddChildToHorizontalBox(NewRoomSize)->SetPadding(FMargin(0, 0, 36, 0));
	MakeSection(NewRoom, NewRoomHeading);
	HostNameText = MakeText(FText::GetEmpty(), 16, SilentFog::Ivory);
	HostNameText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	auto* HostSize = WidgetTree->ConstructWidget<USizeBox>();
	HostSize->SetMaxDesiredWidth(150); HostSize->SetContent(HostNameText);
	AddInfoRow(NewRoom, NSLOCTEXT("JoinGame", "Host", "방장"), HostSize);
	// 값 양옆의 ‹ › 를 누르면 설정 창의 항목처럼 이전·다음 값으로 넘어갑니다.
	StepButtons.Reset();
	auto MakeStepper = [this, BareStyle](TObjectPtr<UTextBlock>& OutValue, FName Prev, FName Next)
	{
		auto MakeMark = [this, BareStyle](const TCHAR* Glyph, FName Handler)
		{
			auto* Mark = WidgetTree->ConstructWidget<UButton>();
			BareStyle(Mark);
			auto* Text = WidgetTree->ConstructWidget<UTextBlock>();
			Text->SetText(FText::FromString(Glyph));
			Text->SetFont(SilentFog::LatinFont(26));
			Text->SetColorAndOpacity(SilentFog::Ember);
			Mark->SetContent(Text);
			if (auto* MarkSlot = Cast<UButtonSlot>(Text->Slot))
			{
				MarkSlot->SetHorizontalAlignment(HAlign_Center); MarkSlot->SetVerticalAlignment(VAlign_Center); MarkSlot->SetPadding(FMargin(0, 0, 0, 4));
			}
			FScriptDelegate Click; Click.BindUFunction(this, Handler);
			Mark->OnClicked.Add(Click);
			StepButtons.Add(Mark);
			auto* MarkSize = WidgetTree->ConstructWidget<USizeBox>();
			MarkSize->SetWidthOverride(24); MarkSize->SetContent(Mark);
			return MarkSize;
		};
		auto* Control = WidgetTree->ConstructWidget<UHorizontalBox>();
		Control->AddChildToHorizontalBox(MakeMark(TEXT("‹"), Prev))->SetVerticalAlignment(VAlign_Center);
		OutValue = WidgetTree->ConstructWidget<UTextBlock>();
		OutValue->SetFont(SilentFog::Font(16));
		OutValue->SetColorAndOpacity(SilentFog::Ivory);
		OutValue->SetJustification(ETextJustify::Center);
		auto* ValueSize = WidgetTree->ConstructWidget<USizeBox>();
		ValueSize->SetWidthOverride(72); ValueSize->SetContent(OutValue);
		Control->AddChildToHorizontalBox(ValueSize)->SetVerticalAlignment(VAlign_Center);
		Control->AddChildToHorizontalBox(MakeMark(TEXT("›"), Next))->SetVerticalAlignment(VAlign_Center);
		return Control;
	};
	AddInfoRow(NewRoom, NSLOCTEXT("JoinGame", "MaxPlayers", "최대 인원"),
		MakeStepper(CapacityText, GET_FUNCTION_NAME_CHECKED(UJoinGameWidget, HandleCapacityDown), GET_FUNCTION_NAME_CHECKED(UJoinGameWidget, HandleCapacityUp)));
	AddInfoRow(NewRoom, NSLOCTEXT("JoinGame", "Visibility", "공개 범위"),
		MakeStepper(VisibilityText, GET_FUNCTION_NAME_CHECKED(UJoinGameWidget, HandleVisibilityPrev), GET_FUNCTION_NAME_CHECKED(UJoinGameWidget, HandleVisibilityNext)));
	VisibilityHintText = MakeText(FText::GetEmpty(), 12, SilentFog::Ivory.CopyWithNewOpacity(0.45f));
	VisibilityHintText->SetAutoWrapText(true);
	NewRoom->AddChildToVerticalBox(VisibilityHintText)->SetPadding(FMargin(0, 2, 0, 0));
	CreateButton = MakeArrowButton(NSLOCTEXT("JoinGame", "Create", "방 만들기"), 17, 60);
	CreateButton->OnClicked.AddDynamic(this, &ThisClass::HandleCreate);
	NewRoom->AddChildToVerticalBox(CreateButton)->SetPadding(FMargin(-8, 14, 0, 0));
	// 방 만들기를 누르면 그 아래에 세이브 슬롯 세 개가 펼쳐집니다. 기록이 있는 슬롯은 한 번 더 묻습니다.
	SlotPicker = WidgetTree->ConstructWidget<UVerticalBox>();
	SlotPicker->SetVisibility(ESlateVisibility::Collapsed);
	NewRoom->AddChildToVerticalBox(SlotPicker)->SetPadding(FMargin(0, 6, 0, 0));
	SlotPicker->AddChildToVerticalBox(MakeText(PickSlotLabel, 13, SilentFog::Ivory.CopyWithNewOpacity(0.55f)))->SetPadding(FMargin(0, 0, 0, 4));
	SlotPickerRows = WidgetTree->ConstructWidget<UVerticalBox>();
	SlotPicker->AddChildToVerticalBox(SlotPickerRows);
	OverwritePanel = WidgetTree->ConstructWidget<UVerticalBox>();
	OverwritePanel->SetVisibility(ESlateVisibility::Collapsed);
	SlotPicker->AddChildToVerticalBox(OverwritePanel);
	OverwriteText = MakeText(FText::GetEmpty(), 14, SilentFog::RedInk);
	OverwriteText->SetAutoWrapText(true);
	OverwritePanel->AddChildToVerticalBox(OverwriteText)->SetPadding(FMargin(0, 2, 0, 4));
	auto* OverwriteButtons = WidgetTree->ConstructWidget<UHorizontalBox>();
	OverwritePanel->AddChildToVerticalBox(OverwriteButtons)->SetPadding(FMargin(-8, 0, 0, 0));
	UButton* ConfirmButton = MakeArrowButton(OverwriteLabel, 15, 40);
	ConfirmButton->OnClicked.AddDynamic(this, &ThisClass::HandleOverwriteConfirm);
	OverwriteButtons->AddChildToHorizontalBox(ConfirmButton);
	UButton* CancelButton = MakeArrowButton(CancelLabel, 15, 40);
	CancelButton->OnClicked.AddDynamic(this, &ThisClass::HandleOverwriteCancel);
	OverwriteButtons->AddChildToHorizontalBox(CancelButton)->SetPadding(FMargin(12, 0, 0, 0));

	// 오른쪽: 검색된 방 목록. 줄을 누르면 바로 참가합니다.
	auto* Rooms = WidgetTree->ConstructWidget<UVerticalBox>();
	auto* RoomsSize = WidgetTree->ConstructWidget<USizeBox>();
	RoomsSize->SetWidthOverride(340); RoomsSize->SetContent(Rooms);
	Columns->AddChildToHorizontalBox(RoomsSize);
	MakeSection(Rooms, RoomsHeading);
	auto* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
	Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);
	RoomList = WidgetTree->ConstructWidget<UVerticalBox>();
	Scroll->AddChild(RoomList);
	auto* ScrollSize = WidgetTree->ConstructWidget<USizeBox>();
	ScrollSize->SetMaxDesiredHeight(RoomListHeight); ScrollSize->SetContent(Scroll);
	Rooms->AddChildToVerticalBox(ScrollSize);
	EmptyText = MakeText(EmptyRoomsLabel, 14, SilentFog::Ivory.CopyWithNewOpacity(0.45f));
	EmptyText->SetJustification(ETextJustify::Center);
	Rooms->AddChildToVerticalBox(EmptyText)->SetPadding(FMargin(0, 18));
	// 다시 검색은 목록 아래의 작은 글씨 버튼이며, 마우스를 올리면 글씨만 밝아집니다.
	FindButton = WidgetTree->ConstructWidget<UButton>();
	BareStyle(FindButton);
	auto* FindLabel = MakeText(NSLOCTEXT("JoinGame", "Find", "방 다시 검색"), 14, SilentFog::Ivory.CopyWithNewOpacity(0.6f));
	FindButton->SetContent(FindLabel);
	if (auto* FindSlot = Cast<UButtonSlot>(FindLabel->Slot)) { FindSlot->SetHorizontalAlignment(HAlign_Left); FindSlot->SetPadding(FMargin(8, 6)); }
	FindButton->OnClicked.AddDynamic(this, &ThisClass::HandleFind);
	Rooms->AddChildToVerticalBox(FindButton)->SetPadding(FMargin(0, 8, 0, 0));

	// 저장된 방: 기록이 있는 슬롯을 누르면 그 방을 내가 방장으로 다시 엽니다.
	auto* SavedGap = WidgetTree->ConstructWidget<USizeBox>();
	SavedGap->SetHeightOverride(16);
	Rooms->AddChildToVerticalBox(SavedGap);
	MakeSection(Rooms, SavedRoomsHeading);
	SavedRoomList = WidgetTree->ConstructWidget<UVerticalBox>();
	Rooms->AddChildToVerticalBox(SavedRoomList);
	NoSavedText = MakeText(NoSavedRoomsLabel, 14, SilentFog::Ivory.CopyWithNewOpacity(0.45f));
	Rooms->AddChildToVerticalBox(NoSavedText)->SetPadding(FMargin(10, 4));
	// 저장된 방을 누르면 바로 열지 않고, 새 방처럼 정원과 공개 범위를 고른 뒤 엽니다. 값은 새 방 설정과 같은 값입니다.
	ContinuePanel = WidgetTree->ConstructWidget<UVerticalBox>();
	ContinuePanel->SetVisibility(ESlateVisibility::Collapsed);
	Rooms->AddChildToVerticalBox(ContinuePanel);
	ContinueTitleText = MakeText(FText::GetEmpty(), 15, SilentFog::Ivory);
	ContinuePanel->AddChildToVerticalBox(ContinueTitleText)->SetPadding(FMargin(0, 0, 0, 4));
	AddInfoRow(ContinuePanel, NSLOCTEXT("JoinGame", "MaxPlayers", "최대 인원"),
		MakeStepper(ContinueCapacityText, GET_FUNCTION_NAME_CHECKED(UJoinGameWidget, HandleCapacityDown), GET_FUNCTION_NAME_CHECKED(UJoinGameWidget, HandleCapacityUp)));
	AddInfoRow(ContinuePanel, NSLOCTEXT("JoinGame", "Visibility", "공개 범위"),
		MakeStepper(ContinueVisibilityText, GET_FUNCTION_NAME_CHECKED(UJoinGameWidget, HandleVisibilityPrev), GET_FUNCTION_NAME_CHECKED(UJoinGameWidget, HandleVisibilityNext)));
	ContinueHintText = MakeText(FText::GetEmpty(), 12, SilentFog::Ivory.CopyWithNewOpacity(0.45f));
	ContinueHintText->SetAutoWrapText(true);
	ContinuePanel->AddChildToVerticalBox(ContinueHintText)->SetPadding(FMargin(0, 2, 0, 0));
	auto* ContinueButtons = WidgetTree->ConstructWidget<UHorizontalBox>();
	ContinuePanel->AddChildToVerticalBox(ContinueButtons)->SetPadding(FMargin(-8, 8, 0, 0));
	UButton* OpenButton = MakeArrowButton(OpenRoomLabel, 15, 40);
	OpenButton->OnClicked.AddDynamic(this, &ThisClass::HandleContinueConfirm);
	ContinueButtons->AddChildToHorizontalBox(OpenButton);
	UButton* BackButton = MakeArrowButton(CancelLabel, 15, 40);
	BackButton->OnClicked.AddDynamic(this, &ThisClass::HandleContinueCancel);
	ContinueButtons->AddChildToHorizontalBox(BackButton)->SetPadding(FMargin(12, 0, 0, 0));

	// 진행 상황과 실패 안내 한 줄
	StatusText = MakeText(FText::GetEmpty(), 13, SilentFog::Ivory.CopyWithNewOpacity(0.55f));
	StatusText->SetAutoWrapText(true);
	Column->AddChildToVerticalBox(StatusText)->SetPadding(FMargin(0, 20, 0, 0));

	CloseButton = MakeArrowButton(NSLOCTEXT("JoinGame", "Close", "닫기"), 18, 250);
	CloseButton->OnClicked.AddDynamic(this, &ThisClass::HandleClose);
	auto* CloseSlot = Column->AddChildToVerticalBox(CloseButton);
	CloseSlot->SetHorizontalAlignment(HAlign_Right);
	CloseSlot->SetPadding(FMargin(0, 14, 0, 0));

	WidgetTree->RootWidget = Dim;
	BuiltSearchRevision = INDEX_NONE;
	return Super::RebuildWidget();
}

void UJoinGameWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);
	Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>();
	const APlayerController* PC = GetOwningPlayer();
	HostNameText->SetText(FText::FromString(PC && PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString()));
	RefreshRoomSettings();
	RebuildSlotRows();
	// 창을 열 때마다 방을 새로 찾습니다. Steam이 없으면 상태 줄에 이유가 나옵니다.
	if (Sessions && !Sessions->IsBusy() && !Sessions->IsInRoom()) Sessions->FindRooms();
	RefreshMenu();
	GetWorld()->GetTimerManager().SetTimer(RefreshTimer, this, &ThisClass::RefreshMenu, 0.25f, true);
}

void UJoinGameWidget::NativeDestruct()
{
	if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(RefreshTimer);
	Super::NativeDestruct();
}

void UJoinGameWidget::RefreshMenu()
{
	if (!Sessions) return;
	const bool bIdle = !Sessions->IsBusy() && !Sessions->IsInRoom();
	CreateButton->SetIsEnabled(bIdle);
	FindButton->SetIsEnabled(bIdle);
	for (UButton* Step : StepButtons)
	{
		Step->SetIsEnabled(bIdle);
		Step->SetRenderOpacity(bIdle ? 1.f : 0.4f);
	}
	for (UButton* SlotButton : SlotButtons) SlotButton->SetIsEnabled(bIdle);
	const FString Status = Sessions->GetStatus();
	StatusText->SetText(FText::FromString(Status));
	bStatusIsWarning = false;
	for (const TCHAR* Word : { TEXT("않았"), TEXT("실패"), TEXT("못했"), TEXT("없습니다"), TEXT("아닙니다"), TEXT("가득"), TEXT("지연"), TEXT("사용할 수 없") })
		bStatusIsWarning |= Status.Contains(Word);
	StatusText->SetColorAndOpacity(bStatusIsWarning ? SilentFog::RedInk : SilentFog::Ivory.CopyWithNewOpacity(0.55f));
	if (BuiltSearchRevision != Sessions->GetSearchRevision()) RebuildRoomRows();
	// 다른 작업 중이거나 가득 찬 방은 누를 수 없고 흐리게 보입니다.
	for (int32 i = 0; i < RowButtons.Num(); ++i)
	{
		const bool bOpen = Sessions->GetRooms().IsValidIndex(i) && Sessions->GetRooms()[i].Players < Sessions->GetRooms()[i].Capacity;
		RowButtons[i]->SetIsEnabled(bIdle && bOpen);
		RowButtons[i]->SetRenderOpacity(bOpen ? 1.f : 0.45f);
	}
	EmptyText->SetVisibility(Sessions->GetRooms().IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UJoinGameWidget::RebuildRoomRows()
{
	BuiltSearchRevision = Sessions->GetSearchRevision();
	RoomList->ClearChildren();
	RowHandlers.Reset();
	RowButtons.Reset();
	const TArray<FMultiplayerRoomInfo>& Rooms = Sessions->GetRooms();
	for (int32 Index = 0; Index < Rooms.Num(); ++Index)
	{
		// 방 한 줄은 바탕 없이 두고, 마우스를 올리면 옅은 양피지색 바탕만 깝니다.
		auto* Button = WidgetTree->ConstructWidget<UButton>();
		FButtonStyle Style = Button->GetStyle();
		Style.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
		Style.Disabled = Style.Normal;
		Style.Hovered = FSlateColorBrush(SilentFog::Ember.CopyWithNewOpacity(0.07f));
		Style.Pressed = FSlateColorBrush(SilentFog::Ember.CopyWithNewOpacity(0.14f));
		Style.NormalPadding = Style.PressedPadding = FMargin(0);
		SilentFog::ApplyButtonSounds(Style);
		Button->SetStyle(Style);
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		auto* Host = WidgetTree->ConstructWidget<UTextBlock>();
		Host->SetText(FText::FromString(Rooms[Index].Host));
		Host->SetFont(SilentFog::Font(15));
		Host->SetColorAndOpacity(FLinearColor(0.90f, 0.88f, 0.82f));
		Host->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		Row->AddChildToHorizontalBox(Host)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		FFormatNamedArguments Args;
		Args.Add(TEXT("Count"), Rooms[Index].Players);
		Args.Add(TEXT("Capacity"), Rooms[Index].Capacity);
		auto* Capacity = WidgetTree->ConstructWidget<UTextBlock>();
		Capacity->SetText(FText::Format(CapacityFormat, Args));
		Capacity->SetFont(SilentFog::Font(14));
		Capacity->SetColorAndOpacity(SilentFog::Ember);
		Row->AddChildToHorizontalBox(Capacity)->SetPadding(FMargin(12, 0, 0, 0));
		Button->SetContent(Row);
		if (auto* RowSlot = Cast<UButtonSlot>(Row->Slot)) { RowSlot->SetHorizontalAlignment(HAlign_Fill); RowSlot->SetPadding(FMargin(10, 8)); }
		auto* Handler = NewObject<UJoinGameRoomRow>(this);
		Handler->Owner = this; Handler->RoomIndex = Index; Handler->SearchRevision = BuiltSearchRevision;
		Button->OnClicked.AddDynamic(Handler, &UJoinGameRoomRow::Join);
		RowHandlers.Add(Handler);
		RowButtons.Add(Button);
		RoomList->AddChildToVerticalBox(Button)->SetPadding(FMargin(0, 1));
	}
}

void UJoinGameWidget::JoinRoom(int32 RoomIndex, int32 SearchRevision)
{
	// 검색 후 결과 순서가 바뀌어도 오래된 줄로 다른 방에 들어가지 않습니다.
	if (Sessions && Sessions->GetSearchRevision() == SearchRevision && !Sessions->IsBusy()) Sessions->JoinRoom(RoomIndex);
	RefreshMenu();
}

void UJoinGameWidget::RefreshRoomSettings()
{
	if (!Sessions) return;
	FFormatNamedArguments Args;
	Args.Add(TEXT("Capacity"), Sessions->GetNewRoomCapacity());
	const FText Capacity = FText::Format(NSLOCTEXT("JoinGame", "MaxPlayersValue", "{Capacity}명"), Args);
	const int32 RoomVisibility = int32(Sessions->GetNewRoomVisibility());
	const FText VisibilityName = VisibilityLabels.IsValidIndex(RoomVisibility) ? VisibilityLabels[RoomVisibility] : FText::GetEmpty();
	const FText Hint = VisibilityHints.IsValidIndex(RoomVisibility) ? VisibilityHints[RoomVisibility] : FText::GetEmpty();
	// 새 방 칸과 이어하기 칸은 같은 설정을 보여 줍니다.
	for (UTextBlock* Text : { CapacityText.Get(), ContinueCapacityText.Get() }) if (Text) Text->SetText(Capacity);
	for (UTextBlock* Text : { VisibilityText.Get(), ContinueVisibilityText.Get() }) if (Text) Text->SetText(VisibilityName);
	for (UTextBlock* Text : { VisibilityHintText.Get(), ContinueHintText.Get() }) if (Text) Text->SetText(Hint);
}

void UJoinGameWidget::HandleCapacityDown()
{
	// 끝에서 누르면 반대쪽 끝으로 돌아갑니다(설정 창의 ‹ › 와 같음).
	if (!Sessions) return;
	const int32 Current = Sessions->GetNewRoomCapacity();
	Sessions->SetNewRoomCapacity(Current <= UMultiplayerSessionSubsystem::MinRoomPlayers ? UMultiplayerSessionSubsystem::MaxRoomPlayers : Current - 1);
	RefreshRoomSettings();
}

void UJoinGameWidget::HandleCapacityUp()
{
	if (!Sessions) return;
	const int32 Current = Sessions->GetNewRoomCapacity();
	Sessions->SetNewRoomCapacity(Current >= UMultiplayerSessionSubsystem::MaxRoomPlayers ? UMultiplayerSessionSubsystem::MinRoomPlayers : Current + 1);
	RefreshRoomSettings();
}

void UJoinGameWidget::HandleVisibilityPrev()
{
	if (!Sessions) return;
	constexpr int32 Count = int32(ERoomVisibility::Private) + 1;
	Sessions->SetNewRoomVisibility(ERoomVisibility((int32(Sessions->GetNewRoomVisibility()) + Count - 1) % Count));
	RefreshRoomSettings();
}

void UJoinGameWidget::HandleVisibilityNext()
{
	if (!Sessions) return;
	constexpr int32 Count = int32(ERoomVisibility::Private) + 1;
	Sessions->SetNewRoomVisibility(ERoomVisibility((int32(Sessions->GetNewRoomVisibility()) + 1) % Count));
	RefreshRoomSettings();
}

void UJoinGameWidget::RebuildSlotRows()
{
	if (!SlotPickerRows || !SavedRoomList) return;
	SlotPickerRows->ClearChildren();
	SavedRoomList->ClearChildren();
	SlotHandlers.Reset();
	SlotButtons.Reset();
	// 줄 하나는 방 목록 줄처럼 바탕 없이 두고, 마우스를 올리면 옅은 양피지색 바탕만 깝니다.
	auto AddRow = [this](UVerticalBox* List, int32 SlotIndex, bool bContinue, const FString& Detail, bool bDim)
	{
		auto* Button = WidgetTree->ConstructWidget<UButton>();
		FButtonStyle Style = Button->GetStyle();
		Style.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
		Style.Disabled = Style.Normal;
		Style.Hovered = FSlateColorBrush(SilentFog::Ember.CopyWithNewOpacity(0.07f));
		Style.Pressed = FSlateColorBrush(SilentFog::Ember.CopyWithNewOpacity(0.14f));
		Style.NormalPadding = Style.PressedPadding = FMargin(0);
		SilentFog::ApplyButtonSounds(Style);
		Button->SetStyle(Style);
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		FFormatNamedArguments Args;
		Args.Add(TEXT("Slot"), SlotIndex + 1);
		auto* Name = WidgetTree->ConstructWidget<UTextBlock>();
		Name->SetText(FText::Format(SlotNameFormat, Args));
		Name->SetFont(SilentFog::Font(15));
		Name->SetColorAndOpacity(FLinearColor(0.90f, 0.88f, 0.82f));
		Row->AddChildToHorizontalBox(Name)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		auto* Info = WidgetTree->ConstructWidget<UTextBlock>();
		Info->SetText(FText::FromString(Detail));
		Info->SetFont(SilentFog::Font(13));
		Info->SetColorAndOpacity(bDim ? SilentFog::Ivory.CopyWithNewOpacity(0.4f) : SilentFog::Ember);
		Row->AddChildToHorizontalBox(Info)->SetPadding(FMargin(12, 0, 0, 0));
		Button->SetContent(Row);
		if (auto* RowSlot = Cast<UButtonSlot>(Row->Slot)) { RowSlot->SetHorizontalAlignment(HAlign_Fill); RowSlot->SetPadding(FMargin(10, 7)); }
		auto* Handler = NewObject<UJoinGameSlotRow>(this);
		Handler->Owner = this; Handler->SlotIndex = SlotIndex; Handler->bContinue = bContinue;
		Button->OnClicked.AddDynamic(Handler, &UJoinGameSlotRow::Pick);
		SlotHandlers.Add(Handler);
		SlotButtons.Add(Button);
		List->AddChildToVerticalBox(Button)->SetPadding(FMargin(0, 1));
	};
	int32 Saved = 0;
	for (int32 SlotIndex = 0; SlotIndex < URoomSaveSubsystem::NumSlots; ++SlotIndex)
	{
		const FRoomSlotInfo Info = URoomSaveSubsystem::ReadSlotInfo(SlotIndex);
		AddRow(SlotPickerRows, SlotIndex, false, Info.bUsed ? SlotMoney(Info.Money) : EmptySlotLabel.ToString(), !Info.bUsed);
		if (!Info.bUsed) continue;
		AddRow(SavedRoomList, SlotIndex, true, SlotMoney(Info.Money) + TEXT("  ·  ") + SlotDate(Info.SavedAt), false);
		++Saved;
	}
	NoSavedText->SetVisibility(Saved == 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UJoinGameWidget::PickSlot(int32 SlotIndex, bool bContinue)
{
	if (!Sessions || Sessions->IsBusy() || Sessions->IsInRoom()) return;
	const FRoomSlotInfo Info = URoomSaveSubsystem::ReadSlotInfo(SlotIndex);
	if (bContinue)
	{
		// 저장된 방은 정원과 공개 범위를 고르고 나서 엽니다.
		if (!Info.bUsed) { RebuildSlotRows(); return; }
		PendingContinueSlot = SlotIndex;
		FFormatNamedArguments Args;
		Args.Add(TEXT("Slot"), SlotIndex + 1);
		Args.Add(TEXT("Money"), FText::AsNumber(Info.Money));
		ContinueTitleText->SetText(FText::Format(ContinueTitleFormat, Args));
		RefreshRoomSettings();
		SavedRoomList->SetVisibility(ESlateVisibility::Collapsed);
		ContinuePanel->SetVisibility(ESlateVisibility::Visible);
		return;
	}
	if (Info.bUsed)
	{
		// 기록이 있는 슬롯은 지우기 전에 한 번 더 묻습니다.
		PendingOverwriteSlot = SlotIndex;
		FFormatNamedArguments Args;
		Args.Add(TEXT("Slot"), SlotIndex + 1);
		Args.Add(TEXT("Money"), FText::AsNumber(Info.Money));
		OverwriteText->SetText(FText::Format(OverwriteQuestion, Args));
		SlotPickerRows->SetVisibility(ESlateVisibility::Collapsed);
		OverwritePanel->SetVisibility(ESlateVisibility::Visible);
		return;
	}
	CreateRoomInSlot(SlotIndex, bContinue);
}

void UJoinGameWidget::CreateRoomInSlot(int32 SlotIndex, bool bContinue)
{
	URoomSaveSubsystem* Saves = GetGameInstance() ? GetGameInstance()->GetSubsystem<URoomSaveSubsystem>() : nullptr;
	if (!Sessions || !Saves || Sessions->IsBusy() || Sessions->IsInRoom()) return;
	if (bContinue)
	{
		// 그 사이 파일이 깨졌거나 지워졌으면 목록만 새로 읽습니다.
		if (!Saves->ContinueRoom(SlotIndex)) { RebuildSlotRows(); return; }
	}
	else
	{
		Saves->StartNewRoom(SlotIndex);
	}
	PendingOverwriteSlot = INDEX_NONE;
	PendingContinueSlot = INDEX_NONE;
	SlotPicker->SetVisibility(ESlateVisibility::Collapsed);
	ContinuePanel->SetVisibility(ESlateVisibility::Collapsed);
	SavedRoomList->SetVisibility(ESlateVisibility::Visible);
	// 이어하기도 새 방과 같이 왼쪽에서 고른 정원·공개 범위로 방을 엽니다. 공개면 다른 사람의 방 검색에 나옵니다.
	Sessions->CreateRoom();
	RefreshMenu();
}

void UJoinGameWidget::HandleContinueConfirm()
{
	if (PendingContinueSlot != INDEX_NONE) CreateRoomInSlot(PendingContinueSlot, true);
}

void UJoinGameWidget::HandleContinueCancel()
{
	PendingContinueSlot = INDEX_NONE;
	ContinuePanel->SetVisibility(ESlateVisibility::Collapsed);
	SavedRoomList->SetVisibility(ESlateVisibility::Visible);
}

void UJoinGameWidget::HandleOverwriteConfirm()
{
	if (PendingOverwriteSlot != INDEX_NONE) CreateRoomInSlot(PendingOverwriteSlot, false);
}

void UJoinGameWidget::HandleOverwriteCancel()
{
	PendingOverwriteSlot = INDEX_NONE;
	OverwritePanel->SetVisibility(ESlateVisibility::Collapsed);
	SlotPickerRows->SetVisibility(ESlateVisibility::Visible);
}

void UJoinGameWidget::HandleCreate()
{
	// 방 만들기는 슬롯 고르기를 펼치거나 접습니다. 방은 슬롯을 고른 뒤에 만듭니다.
	const bool bOpen = SlotPicker->GetVisibility() != ESlateVisibility::Collapsed;
	PendingOverwriteSlot = INDEX_NONE;
	OverwritePanel->SetVisibility(ESlateVisibility::Collapsed);
	SlotPickerRows->SetVisibility(ESlateVisibility::Visible);
	if (!bOpen) RebuildSlotRows();
	SlotPicker->SetVisibility(bOpen ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	RefreshMenu();
}
void UJoinGameWidget::HandleFind() { if (Sessions) Sessions->FindRooms(); RefreshMenu(); }
void UJoinGameWidget::HandleClose() { OnCloseRequested.Broadcast(); }

FReply UJoinGameWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Tab)
	{
		HandleClose();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void UJoinGameWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	for (int32 i = 0; i < ArrowButtons.Num(); ++i)
	{
		UButton* Button = ArrowButtons[i];
		const bool bOn = Button->GetIsEnabled() && (Button->IsHovered() || Button->HasKeyboardFocus());
		const float Goal = bOn ? 1.f : 0.f;
		ArrowHighlight[i] = FMath::FInterpTo(ArrowHighlight[i], Goal, InDeltaTime, HoverAnimSpeed);
		if (FMath::Abs(ArrowHighlight[i] - Goal) < 0.002f) ArrowHighlight[i] = Goal;
		const float A = ArrowHighlight[i];
		ArrowSpaces[i]->SetWidthOverride(36.f * A);
		FLinearColor Color = FMath::Lerp(SilentFog::Ivory.CopyWithNewOpacity(0.78f), FLinearColor(0.97f, 0.95f, 0.88f, 1.f), A);
		if (!Button->GetIsEnabled()) Color.A *= 0.4f;
		ArrowLabels[i]->SetColorAndOpacity(Color);
	}
	if (FindButton)
		if (auto* Label = Cast<UTextBlock>(FindButton->GetContent()))
		{
			FLinearColor Color = SilentFog::Ivory.CopyWithNewOpacity(FindButton->IsHovered() ? 0.95f : 0.6f);
			if (!FindButton->GetIsEnabled()) Color.A *= 0.4f;
			Label->SetColorAndOpacity(Color);
		}
}

int32 UJoinGameWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
	const FLinearColor Tint = InWidgetStyle.GetColorAndOpacityTint();
	// 자식 위치는 이 위젯이 마지막으로 배치된 기하에서 잽니다(플레이어 화면에 띄운 팝업은 그리기용 기하가 어긋남).
	const FGeometry& Own = GetCachedGeometry();
	auto LocalRect = [&Own](const UWidget* Widget, FVector2D& OutPos, FVector2D& OutSize)
	{
		if (!Widget) return false;
		const FGeometry& G = Widget->GetCachedGeometry();
		OutPos = Own.AbsoluteToLocal(G.GetAbsolutePosition());
		OutSize = Own.AbsoluteToLocal(G.GetAbsolutePosition() + G.GetAbsoluteSize()) - OutPos;
		return OutSize.X > 0.f;
	};
	FVector2D Pos, Size;
	if (LocalRect(FrameWidget, Pos, Size))
		SilentFog::DrawCornerMarks(OutDrawElements, Layer, AllottedGeometry, Pos - FVector2D(4, 4), Size + FVector2D(8, 8), 16.f, SilentFog::Ember * Tint);
	if (LocalRect(HeadingUnderline, Pos, Size))
		SilentFog::DrawScratchUnderline(OutDrawElements, Layer, AllottedGeometry, Pos, Size.X, SilentFog::Ember * Tint);
	for (int32 i = 0; i < ArrowSpaces.Num(); ++i)
	{
		const float A = ArrowHighlight.IsValidIndex(i) ? ArrowHighlight[i] : 0.f;
		if (A <= 0.01f || !LocalRect(ArrowSpaces[i], Pos, Size)) continue;
		FLinearColor Color = SilentFog::Ember * Tint; Color.A *= A;
		const FVector2D Row = ArrowSpaces[i]->GetParent() ? ArrowSpaces[i]->GetParent()->GetCachedGeometry().GetLocalSize() : Size;
		SilentFog::DrawScratchArrow(OutDrawElements, Layer, AllottedGeometry, Pos + FVector2D(0, (Row.Y - 14) * 0.5f - 5.f), 1.f, Color, A);
	}
	return Layer;
}
