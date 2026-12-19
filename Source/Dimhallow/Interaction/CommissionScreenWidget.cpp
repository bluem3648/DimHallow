#include "Interaction/CommissionScreenWidget.h"
#include "Interaction/CommissionTerminal.h"
#include "DimhallowPlayerController.h"
#include "Match/RoundState.h"
#include "SilentFogStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"

namespace
{
	/** Bright phosphor green of the old screen */
	const FLinearColor CrtGreen(0.42f, 1.0f, 0.52f);
	/** Dim phosphor for secondary lines */
	const FLinearColor CrtGreenDim(0.16f, 0.45f, 0.22f);
	/** CrtAmber for rewards and the commission in progress */
	const FLinearColor CrtAmber(1.0f, 0.68f, 0.2f);
	/** Screen glass behind the text */
	const FLinearColor CrtGlass(0.006f, 0.018f, 0.01f);
	/** Size the screen is laid out at; the world copy and the full screen copy are scaled from it */
	const FVector2D CrtDesignSize(1024.0f, 768.0f);

	FText CrtMoney(int32 Amount)
	{
		return FText::Format(NSLOCTEXT("Commission", "Money", "${0}"), FText::AsNumber(Amount));
	}

	FText CrtStateText(ESubMissionState State)
	{
		switch (State)
		{
		case ESubMissionState::Active: return NSLOCTEXT("Commission", "StateActive", "진행 중");
		case ESubMissionState::Done: return NSLOCTEXT("Commission", "StateDone", "완료");
		case ESubMissionState::Abandoned: return NSLOCTEXT("Commission", "StateAbandoned", "포기함");
		default: return FText::GetEmpty();
		}
	}
}

void UCommissionRowHandler::HandleClicked()
{
	if (UCommissionScreenWidget* Owner = Screen.Get()) Owner->ClickRow(Index);
}

void UCommissionScreenWidget::Setup(ACommissionTerminal* InTerminal, bool bInInteractive)
{
	Terminal = InTerminal;
	bInteractive = bInInteractive;
	SetIsFocusable(bInteractive);
}

const ARoundState* UCommissionScreenWidget::GetRound() const
{
	return ARoundState::Find(GetWorld());
}

TSharedRef<SWidget> UCommissionScreenWidget::RebuildWidget()
{
	// 화면 크기는 1024×768로 잡고, 월드 모니터와 전체 화면 둘 다 그 비율 그대로 늘리거나 줄입니다
	UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>();
	Backdrop->SetBrush(FSlateColorBrush(bInteractive ? FLinearColor(0, 0, 0, 0.82f) : FLinearColor::Black));
	Backdrop->SetPadding(FMargin(bInteractive ? 40.0f : 0.0f));
	WidgetTree->RootWidget = Backdrop;

	UScaleBox* Fit = WidgetTree->ConstructWidget<UScaleBox>();
	Fit->SetStretch(EStretch::ScaleToFit);
	Backdrop->SetContent(Fit);
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>();
	Design->SetWidthOverride(CrtDesignSize.X);
	Design->SetHeightOverride(CrtDesignSize.Y);
	Fit->SetContent(Design);

	UBorder* Screen = WidgetTree->ConstructWidget<UBorder>();
	Screen->SetBrush(FSlateRoundedBoxBrush(CrtGlass, 18.0f, CrtGreenDim.CopyWithNewOpacity(0.6f), bInteractive ? 3.0f : 0.0f));
	Screen->SetPadding(FMargin(34.0f, 26.0f));
	Design->SetContent(Screen);

	UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>();
	Screen->SetContent(Rows);
	auto MakeText = [this](int32 Size, const FLinearColor& Color)
	{
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
		Text->SetFont(SilentFog::Font(Size));
		Text->SetColorAndOpacity(Color);
		return Text;
	};

	// 머리줄: 제목과 진행 중인 의뢰
	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
	Rows->AddChildToVerticalBox(Header);
	UTextBlock* Title = MakeText(40, CrtGreen);
	Title->SetText(NSLOCTEXT("Commission", "Title", "의뢰"));
	Header->AddChildToHorizontalBox(Title)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	ActiveText = MakeText(24, CrtAmber);
	Header->AddChildToHorizontalBox(ActiveText)->SetVerticalAlignment(VAlign_Center);

	UBorder* Rule = WidgetTree->ConstructWidget<UBorder>();
	Rule->SetBrush(FSlateColorBrush(CrtGreenDim));
	Rule->SetPadding(FMargin(0.0f, 1.0f));
	Rows->AddChildToVerticalBox(Rule)->SetPadding(FMargin(0, 10, 0, 16));

	// 본문: 왼쪽 의뢰 목록, 오른쪽 고른 의뢰 설명
	UHorizontalBox* Body = WidgetTree->ConstructWidget<UHorizontalBox>();
	Rows->AddChildToVerticalBox(Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	List = WidgetTree->ConstructWidget<UScrollBox>();
	List->SetScrollBarVisibility(ESlateVisibility::Collapsed);
	UHorizontalBoxSlot* ListSlot = Body->AddChildToHorizontalBox(List);
	{ FSlateChildSize Size(ESlateSizeRule::Fill); Size.Value = 0.46f; ListSlot->SetSize(Size); }
	ListSlot->SetPadding(FMargin(0, 0, 24, 0));

	UVerticalBox* Details = WidgetTree->ConstructWidget<UVerticalBox>();
	{ FSlateChildSize Size(ESlateSizeRule::Fill); Size.Value = 0.54f; Body->AddChildToHorizontalBox(Details)->SetSize(Size); }
	NameText = MakeText(34, CrtGreen);
	NameText->SetAutoWrapText(true);
	Details->AddChildToVerticalBox(NameText)->SetPadding(FMargin(0, 0, 0, 6));
	StatusText = MakeText(24, CrtAmber);
	Details->AddChildToVerticalBox(StatusText);
	DescriptionText = MakeText(22, CrtGreenDim);
	DescriptionText->SetAutoWrapText(true);
	Details->AddChildToVerticalBox(DescriptionText)->SetPadding(FMargin(0, 14, 0, 0));
	ProgressText = MakeText(28, CrtGreen);
	Details->AddChildToVerticalBox(ProgressText)->SetPadding(FMargin(0, 18, 0, 0));
	Details->AddChildToVerticalBox(WidgetTree->ConstructWidget<USizeBox>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	ActionButton = WidgetTree->ConstructWidget<UButton>();
	FButtonStyle ActionStyle;
	ActionStyle.Normal = FSlateRoundedBoxBrush(FLinearColor(0.03f, 0.12f, 0.05f), 4.0f, CrtGreen, 2.0f);
	ActionStyle.Hovered = FSlateRoundedBoxBrush(FLinearColor(0.08f, 0.3f, 0.12f), 4.0f, CrtGreen, 2.0f);
	ActionStyle.Pressed = FSlateRoundedBoxBrush(FLinearColor(0.12f, 0.45f, 0.18f), 4.0f, CrtGreen, 2.0f);
	ActionStyle.Disabled = FSlateRoundedBoxBrush(FLinearColor(0.02f, 0.05f, 0.03f), 4.0f, CrtGreenDim, 1.0f);
	ActionStyle.NormalPadding = ActionStyle.PressedPadding = FMargin(16, 8);
	SilentFog::ApplyButtonSounds(ActionStyle);
	ActionButton->SetStyle(ActionStyle);
	ActionButton->OnClicked.AddDynamic(this, &UCommissionScreenWidget::HandleAction);
	ActionText = MakeText(26, CrtGreen);
	ActionText->SetJustification(ETextJustify::Center);
	ActionButton->SetContent(ActionText);
	Details->AddChildToVerticalBox(ActionButton);

	HintText = MakeText(20, CrtGreenDim);
	Rows->AddChildToVerticalBox(HintText)->SetPadding(FMargin(0, 14, 0, 0));

	// 월드에 그려진 화면은 보기만 합니다. 조작은 들여다볼 때 뜨는 전체 화면에서만 받습니다
	if (!bInteractive) Backdrop->SetVisibility(ESlateVisibility::HitTestInvisible);

	Refresh();
	return Super::RebuildWidget();
}

FString UCommissionScreenWidget::MakeSignature() const
{
	const ARoundState* Round = GetRound();
	if (!Round) return FString();
	FString Signature = FString::Printf(TEXT("%d|%d|%d"), Round->ActiveSubMission, ARoundState::IsPlaying(GetWorld()) ? 1 : 0, Round->SubMissions.Num());
	for (const FSubMissionStatus& Status : Round->SubMissions)
		Signature += FString::Printf(TEXT("|%s:%d/%d:%d"), *Status.Title, Status.Progress, Status.Target, static_cast<int32>(Status.State));
	return Signature;
}

void UCommissionScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// 판 상태는 복제로 조금씩 늦게 도착하므로, 보여 줄 내용이 바뀌었을 때만 다시 그립니다
	if (MakeSignature() != DrawnSignature) Refresh();
}

FReply UCommissionScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (bInteractive && (InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::E))
	{
		if (ACommissionTerminal* Owner = Terminal.Get()) Owner->EndLocalUse();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UCommissionScreenWidget::Refresh()
{
	if (!List) return;
	DrawnSignature = MakeSignature();
	const ARoundState* Round = GetRound();
	const TArray<FSubMissionStatus> Missions = Round ? Round->SubMissions : TArray<FSubMissionStatus>();
	const int32 Active = Round ? Round->ActiveSubMission : INDEX_NONE;
	ActiveText->SetText(Missions.IsValidIndex(Active)
		? FText::Format(NSLOCTEXT("Commission", "Running", "진행 중  {0}  {1}/{2}"), FText::FromString(Missions[Active].Title), FText::AsNumber(Missions[Active].Progress), FText::AsNumber(Missions[Active].Target))
		: NSLOCTEXT("Commission", "NoneRunning", "진행 중인 의뢰 없음"));

	if (!Missions.IsValidIndex(ShownIndex)) ShownIndex = Missions.IsValidIndex(Active) ? Active : (Missions.Num() > 0 ? 0 : INDEX_NONE);
	List->ClearChildren();
	RowHandlers.Reset();
	for (int32 Index = 0; Index < Missions.Num(); ++Index)
	{
		const FSubMissionStatus& Mission = Missions[Index];
		const bool bShown = Index == ShownIndex;
		const bool bOpen = Mission.State == ESubMissionState::Offered || Mission.State == ESubMissionState::Active;

		UButton* Row = WidgetTree->ConstructWidget<UButton>();
		FButtonStyle Style;
		const FLinearColor Fill = bShown ? FLinearColor(0.06f, 0.22f, 0.09f) : FLinearColor::Transparent;
		Style.Normal = FSlateRoundedBoxBrush(Fill, 3.0f);
		Style.Hovered = FSlateRoundedBoxBrush(FLinearColor(0.05f, 0.16f, 0.07f), 3.0f, CrtGreenDim, 1.0f);
		Style.Pressed = FSlateRoundedBoxBrush(FLinearColor(0.08f, 0.28f, 0.12f), 3.0f, CrtGreen, 1.0f);
		Style.Disabled = Style.Normal;
		Style.NormalPadding = Style.PressedPadding = FMargin(12, 10);
		SilentFog::ApplyButtonSounds(Style);
		Row->SetStyle(Style);
		UCommissionRowHandler* Handler = NewObject<UCommissionRowHandler>(this);
		Handler->Screen = this;
		Handler->Index = Index;
		Row->OnClicked.AddDynamic(Handler, &UCommissionRowHandler::HandleClicked);
		RowHandlers.Add(Handler);

		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
		Row->SetContent(Line);
		UTextBlock* Marker = WidgetTree->ConstructWidget<UTextBlock>();
		Marker->SetFont(SilentFog::Font(24));
		Marker->SetColorAndOpacity(CrtAmber);
		Marker->SetText(FText::FromString(Index == Active ? TEXT("> ") : TEXT("   ")));
		Line->AddChildToHorizontalBox(Marker);
		UTextBlock* Name = WidgetTree->ConstructWidget<UTextBlock>();
		Name->SetFont(SilentFog::Font(24));
		Name->SetColorAndOpacity(bOpen ? CrtGreen : CrtGreenDim);
		Name->SetText(FText::FromString(Mission.Title));
		Line->AddChildToHorizontalBox(Name)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		UTextBlock* Tag = WidgetTree->ConstructWidget<UTextBlock>();
		Tag->SetFont(SilentFog::Font(20));
		Tag->SetColorAndOpacity(Mission.State == ESubMissionState::Offered ? CrtAmber : CrtGreenDim);
		Tag->SetText(Mission.State == ESubMissionState::Offered ? CrtMoney(Mission.Reward) : CrtStateText(Mission.State));
		Line->AddChildToHorizontalBox(Tag)->SetVerticalAlignment(VAlign_Center);
		List->AddChild(Row);
	}
	if (Missions.Num() == 0)
	{
		UTextBlock* Empty = WidgetTree->ConstructWidget<UTextBlock>();
		Empty->SetFont(SilentFog::Font(22));
		Empty->SetColorAndOpacity(CrtGreenDim);
		Empty->SetText(NSLOCTEXT("Commission", "Empty", "들어온 의뢰가 없습니다"));
		List->AddChild(Empty);
	}
	RefreshDetails();
}

void UCommissionScreenWidget::RefreshDetails()
{
	const ARoundState* Round = GetRound();
	const bool bPlaying = ARoundState::IsPlaying(GetWorld());
	const FSubMissionStatus* Shown = Round && Round->SubMissions.IsValidIndex(ShownIndex) ? &Round->SubMissions[ShownIndex] : nullptr;
	const bool bAnyActive = Round && Round->ActiveSubMission != INDEX_NONE;

	NameText->SetText(Shown ? FText::FromString(Shown->Title) : FText::GetEmpty());
	DescriptionText->SetText(Shown ? FText::FromString(Shown->Description) : FText::GetEmpty());
	if (Shown)
	{
		const FText State = CrtStateText(Shown->State);
		StatusText->SetText(State.IsEmpty()
			? FText::Format(NSLOCTEXT("Commission", "Reward", "보상 {0} (방 금고에 바로, 할당량에도 셈)"), CrtMoney(Shown->Reward))
			: FText::Format(NSLOCTEXT("Commission", "RewardState", "보상 {0} · {1}"), CrtMoney(Shown->Reward), State));
		ProgressText->SetText(Shown->State == ESubMissionState::Offered ? FText::GetEmpty()
			: FText::Format(NSLOCTEXT("Commission", "Progress", "진행 {0} / {1}"), FText::AsNumber(Shown->Progress), FText::AsNumber(Shown->Target)));
	}
	else
	{
		StatusText->SetText(FText::GetEmpty());
		ProgressText->SetText(FText::GetEmpty());
	}

	// 버튼: 받을 수 있는 의뢰는 수주, 진행 중인 의뢰는 포기(두 번 눌러야 합니다)
	if (Shown && Shown->State == ESubMissionState::Active)
	{
		ActionText->SetText(bConfirmAbandon ? NSLOCTEXT("Commission", "ConfirmAbandon", "한 번 더 눌러 포기 (다시 받을 수 없음)") : NSLOCTEXT("Commission", "Abandon", "의뢰 포기하기"));
		ActionButton->SetIsEnabled(bInteractive && bPlaying);
	}
	else if (Shown && Shown->State == ESubMissionState::Offered)
	{
		ActionText->SetText(bAnyActive ? NSLOCTEXT("Commission", "Busy", "진행 중인 의뢰를 먼저 끝내세요") : NSLOCTEXT("Commission", "Accept", "이 의뢰 수주하기"));
		ActionButton->SetIsEnabled(bInteractive && bPlaying && !bAnyActive);
	}
	else
	{
		ActionText->SetText(Shown ? CrtStateText(Shown->State) : FText::GetEmpty());
		ActionButton->SetIsEnabled(false);
	}
	ActionButton->SetVisibility(bInteractive && Shown ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	if (!bPlaying) HintText->SetText(NSLOCTEXT("Commission", "HintClosed", "판이 진행 중일 때만 의뢰를 받을 수 있습니다"));
	else if (!bInteractive) HintText->SetText(NSLOCTEXT("Commission", "HintWorld", "의뢰는 한 번에 하나씩 받을 수 있습니다"));
	else HintText->SetText(NSLOCTEXT("Commission", "HintUse", "클릭: 고르기      ESC · E: 나가기"));
}

void UCommissionScreenWidget::ClickRow(int32 Index)
{
	if (!bInteractive) return;
	if (Index != ShownIndex) bConfirmAbandon = false;
	ShownIndex = Index;
	Refresh();
}

void UCommissionScreenWidget::HandleAction()
{
	const ARoundState* Round = GetRound();
	auto* PC = Cast<ADimhallowPlayerController>(GetOwningPlayer());
	if (!Round || !PC || !Round->SubMissions.IsValidIndex(ShownIndex) || !ARoundState::IsPlaying(GetWorld())) return;
	const ESubMissionState State = Round->SubMissions[ShownIndex].State;
	if (State == ESubMissionState::Active)
	{
		// 다시 받을 수 없는 일이라 한 번 더 눌러야 포기합니다
		if (!bConfirmAbandon) { bConfirmAbandon = true; RefreshDetails(); return; }
		bConfirmAbandon = false;
		PC->ServerAbandonSubMission();
	}
	else if (State == ESubMissionState::Offered && Round->ActiveSubMission == INDEX_NONE) PC->ServerAcceptSubMission(ShownIndex);
	RefreshDetails();
}
