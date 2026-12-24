#include "Match/RoundResultsWidget.h"
#include "SilentFogStyle.h"
#include "DimhallowPlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	/** "$1,200", or "+$1,200" and "-$50" when signed. */
	FString FormatMoney(int32 Amount, bool bSigned)
	{
		const FString Number = FText::AsNumber(FMath::Abs(Amount)).ToString();
		if (!bSigned) return TEXT("$") + Number;
		return (Amount < 0 ? TEXT("-$") : TEXT("+$")) + Number;
	}
}

TSharedRef<SWidget> URoundResultsWidget::RebuildWidget()
{
	// Esc 메뉴와 같은 모양: 화면을 어둡게 덮고 가운데 각진 판에 결과를 적습니다(꺾쇠·밑줄은 NativePaint).
	SectionTitles.Reset();
	auto* Dim = WidgetTree->ConstructWidget<UBorder>();
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.6f));
	Dim->SetHorizontalAlignment(HAlign_Center);
	Dim->SetVerticalAlignment(VAlign_Center);
	auto* Frame = WidgetTree->ConstructWidget<UBorder>();
	Frame->SetBrush(SilentFog::PanelBrush());
	Frame->SetPadding(FMargin(40, 28, 40, 24));
	Dim->SetContent(Frame);
	FrameWidget = Frame;
	auto* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetWidthOverride(PanelWidth);
	Frame->SetContent(Size);
	auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Size->SetContent(Column);

	HeadingText = WidgetTree->ConstructWidget<UTextBlock>();
	FSlateFontInfo HeadingFont = SilentFog::Font(30); HeadingFont.LetterSpacing = 120;
	HeadingText->SetFont(HeadingFont);
	Column->AddChildToVerticalBox(HeadingText)->SetHorizontalAlignment(HAlign_Left);
	auto* Underline = WidgetTree->ConstructWidget<USizeBox>();
	Underline->SetWidthOverride(140); Underline->SetHeightOverride(10);
	HeadingUnderline = Underline;
	auto* UnderlineSlot = Column->AddChildToVerticalBox(Underline);
	UnderlineSlot->SetHorizontalAlignment(HAlign_Left); UnderlineSlot->SetPadding(FMargin(0, 2, 0, 8));

	auto MakeList = [this, Column](const FText& Title)
	{
		AddSectionTitle(Column, Title);
		auto* List = WidgetTree->ConstructWidget<UVerticalBox>();
		Column->AddChildToVerticalBox(List)->SetHorizontalAlignment(HAlign_Fill);
		return List;
	};
	TeamList = MakeList(NSLOCTEXT("RoundResults", "Team", "팀원"));
	MoneyList = MakeList(NSLOCTEXT("RoundResults", "Money", "정산"));
	RecordList = MakeList(NSLOCTEXT("RoundResults", "Records", "기록"));

	// 확인 버튼: Esc 메뉴 버튼처럼 테두리 없이 글씨만 두고 가운데에 놓습니다.
	ConfirmButton = WidgetTree->ConstructWidget<UButton>();
	FButtonStyle Style = ConfirmButton->GetStyle();
	Style.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
	Style.Hovered = Style.Pressed = Style.Disabled = Style.Normal;
	Style.NormalPadding = Style.PressedPadding = FMargin(0);
	SilentFog::ApplyButtonSounds(Style);
	ConfirmButton->SetStyle(Style);
	ConfirmText = WidgetTree->ConstructWidget<UTextBlock>();
	ConfirmText->SetText(NSLOCTEXT("RoundResults", "Confirm", "확인"));
	FSlateFontInfo ConfirmFont = SilentFog::Font(19); ConfirmFont.LetterSpacing = 120;
	ConfirmText->SetFont(ConfirmFont);
	ConfirmText->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.85f));
	ConfirmText->SetShadowOffset(FVector2D(1, 1));
	ConfirmButton->SetContent(ConfirmText);
	if (auto* LabelSlot = Cast<UButtonSlot>(ConfirmText->Slot)) LabelSlot->SetPadding(FMargin(28, 7, 28, 7));
	ConfirmButton->OnClicked.AddDynamic(this, &ThisClass::HandleConfirm);
	auto* ConfirmSlot = Column->AddChildToVerticalBox(ConfirmButton);
	ConfirmSlot->SetHorizontalAlignment(HAlign_Center);
	ConfirmSlot->SetPadding(FMargin(0, 22, 0, 0));

	WidgetTree->RootWidget = Dim;
	if (bHasSummary) SetSummary(Current);
	return Super::RebuildWidget();
}

void URoundResultsWidget::AddSectionTitle(UVerticalBox* Column, const FText& Title)
{
	auto* Text = WidgetTree->ConstructWidget<UTextBlock>();
	Text->SetText(Title);
	FSlateFontInfo Font = SilentFog::Font(15); Font.LetterSpacing = 160;
	Text->SetFont(Font);
	Text->SetColorAndOpacity(SilentFog::Ember.CopyWithNewOpacity(0.85f));
	auto* TitleSlot = Column->AddChildToVerticalBox(Text);
	TitleSlot->SetHorizontalAlignment(HAlign_Left);
	TitleSlot->SetPadding(FMargin(0, 16, 0, 6));
	SectionTitles.Add(Text);
}

void URoundResultsWidget::AddRow(UVerticalBox* Column, const FString& Label, const FString& Value, const FLinearColor& ValueColor, bool bStrong)
{
	auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	auto* Left = WidgetTree->ConstructWidget<UTextBlock>();
	Left->SetText(FText::FromString(Label));
	Left->SetFont(SilentFog::Font(bStrong ? 18 : 16));
	Left->SetColorAndOpacity(bStrong ? SilentFog::Ivory : SilentFog::Ivory.CopyWithNewOpacity(0.78f));
	auto* LeftSlot = Row->AddChildToHorizontalBox(Left);
	LeftSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	LeftSlot->SetVerticalAlignment(VAlign_Center);
	auto* Right = WidgetTree->ConstructWidget<UTextBlock>();
	Right->SetText(FText::FromString(Value));
	Right->SetFont(SilentFog::Font(bStrong ? 18 : 16));
	Right->SetColorAndOpacity(ValueColor);
	Row->AddChildToHorizontalBox(Right)->SetVerticalAlignment(VAlign_Center);
	Column->AddChildToVerticalBox(Row)->SetPadding(FMargin(4, 3, 4, 3));
}

void URoundResultsWidget::SetSummary(const FRoundSummary& Summary)
{
	Current = Summary;
	bHasSummary = true;
	if (!HeadingText) return;
	HeadingText->SetText(Summary.bVictory ? VictoryHeading : DefeatHeading);
	HeadingText->SetColorAndOpacity(Summary.bVictory ? SilentFog::Ivory : SilentFog::RedInk);

	// 팀원: 이름 옆에 탈출 또는 쓰러짐
	TeamList->ClearChildren();
	for (const FRoundSummaryPlayer& Player : Summary.Players)
	{
		const FString Name = Player.bSelf ? Player.Name + TEXT("  (나)") : Player.Name;
		AddRow(TeamList, Name, Player.bEscaped ? TEXT("탈출") : TEXT("쓰러짐"), Player.bEscaped ? SilentFog::Ember : SilentFog::RedInk);
	}

	// 정산: 방 돈에 들어온 내역과 지금 방 돈. 판매 리프트 돈은 팔 때마다 이미 들어갔습니다.
	MoneyList->ClearChildren();
	if (Summary.bVictory)
		AddRow(MoneyList, TEXT("승리 보상"), FormatMoney(Summary.VictoryReward, true), SilentFog::Ember);
	else
		AddRow(MoneyList, TEXT("전멸해 승리 보상 없음"), FormatMoney(0, true), SilentFog::Muted);
	AddRow(MoneyList, TEXT("판매·의뢰 수입"), FormatMoney(Summary.SaleReward, true), Summary.SaleReward > 0 ? SilentFog::Ember : SilentFog::Muted);
	AddRow(MoneyList, TEXT("방 잔액"), FormatMoney(Summary.RoomMoney, false), SilentFog::Ivory, true);

	// 기록: 진행 시간, 켠 발전기, 판 물건
	RecordList->ClearChildren();
	AddRow(RecordList, TEXT("진행 시간"), FString::Printf(TEXT("%d:%02d"), Summary.DurationSeconds / 60, Summary.DurationSeconds % 60), SilentFog::Ivory);
	AddRow(RecordList, TEXT("켠 발전기"), FString::Printf(TEXT("%d / %d"), Summary.GeneratorsPowered, Summary.GeneratorsTotal), SilentFog::Ivory);
	AddRow(RecordList, TEXT("판매한 물건"), FString::Printf(TEXT("%d개 (%s)"), Summary.ItemsSold, *FormatMoney(Summary.SoldValue, false)), SilentFog::Ivory);
	if (Summary.Quota > 0)
	{
		AddRow(RecordList, TEXT("할당량"), FString::Printf(TEXT("%s / %s"), *FormatMoney(Summary.QuotaProgress, false), *FormatMoney(Summary.Quota, false)),
			Summary.QuotaProgress >= Summary.Quota ? SilentFog::Ember : SilentFog::Ivory);
		// 할당량은 여러 판에 걸쳐 모읍니다. 판을 다 쓰면 채웠을 때는 다음 할당량이, 못 채웠을 때는 방이 처음부터 시작합니다
		if (Summary.bRoomWiped)
			AddRow(RecordList, TEXT("할당량 실패"), FString::Printf(TEXT("%d판 안에 못 채움 · 방이 처음으로 돌아갑니다"), Summary.QuotaRounds), SilentFog::RedInk);
		else if (Summary.bQuotaFilled)
			AddRow(RecordList, TEXT("할당량 달성 · 다음 할당량"), FormatMoney(Summary.NextQuota, false), SilentFog::Ember);
		else
		{
			const int32 Left = Summary.QuotaRounds - Summary.QuotaRoundsPlayed;
			if (!Summary.bVictory && Summary.SaleReward > 0 && Summary.QuotaProgress < Summary.Quota)
				AddRow(RecordList, TEXT("탈출하지 못한 판의 수입"), TEXT("할당량에 안 쌓임"), SilentFog::Muted);
			const bool bFilled = Summary.QuotaProgress >= Summary.Quota;
			AddRow(RecordList, bFilled ? TEXT("할당량 달성 · 남은 판") : TEXT("할당량까지 남은 판"), FString::Printf(TEXT("%d / %d"), Left, Summary.QuotaRounds),
				bFilled ? SilentFog::Ember : Left <= 1 ? SilentFog::RedInk : SilentFog::Ivory);
		}
	}
}

void URoundResultsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);
	// a short sting as the results come up
	if (USoundBase* Sting = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/UI/UI_RoundResults.UI_RoundResults"))) UGameplayStatics::PlaySound2D(this, Sting);
}

void URoundResultsWidget::HandleConfirm()
{
	if (auto* PC = Cast<ADimhallowPlayerController>(GetOwningPlayer())) PC->CloseRoundResults();
}

FReply URoundResultsWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Tab || Key == EKeys::Enter || Key == EKeys::E || Key == EKeys::SpaceBar)
	{
		HandleConfirm();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void URoundResultsWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!ConfirmButton || !ConfirmText) return;
	const bool bOn = ConfirmButton->IsHovered() || ConfirmButton->HasKeyboardFocus();
	ConfirmHighlight = FMath::FInterpTo(ConfirmHighlight, bOn ? 1.f : 0.f, InDeltaTime, HoverAnimSpeed);
	ConfirmText->SetColorAndOpacity(FMath::Lerp(SilentFog::Ivory.CopyWithNewOpacity(0.78f), FLinearColor(0.97f, 0.95f, 0.88f, 1.f), ConfirmHighlight));
}

int32 URoundResultsWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	const int32 Top = Super::NativePaint(Args, Geometry, CullingRect, Elements, Layer, Style, bEnabled) + 1;
	const FLinearColor Tint = Style.GetColorAndOpacityTint();
	const FGeometry& Own = GetCachedGeometry();
	auto LocalRect = [&Own](const UWidget* Widget, FVector2D& OutPos, FVector2D& OutSize)
	{
		if (!Widget || !Widget->IsVisible()) return false;
		const FGeometry& G = Widget->GetCachedGeometry();
		OutPos = Own.AbsoluteToLocal(G.GetAbsolutePosition());
		OutSize = Own.AbsoluteToLocal(G.GetAbsolutePosition() + G.GetAbsoluteSize()) - OutPos;
		return OutSize.X > 0.f;
	};
	FVector2D Pos, Size;
	// 이긴 판은 양피지색, 진 판은 붉은 잉크로 꺾쇠와 밑줄을 그립니다.
	const FLinearColor Accent = (Current.bVictory ? SilentFog::Ember : SilentFog::RedInk) * Tint;
	FVector2D FramePos, FrameSize;
	const bool bFrame = LocalRect(FrameWidget, FramePos, FrameSize);
	if (bFrame)
		SilentFog::DrawCornerMarks(Elements, Top, Geometry, FramePos - FVector2D(4, 4), FrameSize + FVector2D(8, 8), 14.f, Accent);
	if (LocalRect(HeadingUnderline, Pos, Size))
		SilentFog::DrawScratchUnderline(Elements, Top, Geometry, Pos, Size.X, Accent);
	if (LocalRect(HeadingText, Pos, Size))
	{
		FSlateFontInfo CaptionFont = SilentFog::LatinFont(18); CaptionFont.LetterSpacing = 80;
		FSlateDrawElement::MakeText(Elements, Top, Geometry.ToPaintGeometry(FVector2D(200, 24),
			FSlateLayoutTransform(Pos + FVector2D(HeadingText->GetDesiredSize().X + 12, Size.Y * 0.5f - 6))),
			(Current.bVictory ? VictoryCaption : DefeatCaption).ToString(), CaptionFont, ESlateDrawEffect::None, SilentFog::Ember.CopyWithNewOpacity(0.6f) * Tint);
	}
	// 각 구역 제목 오른쪽으로 가는 선을 그어 구역을 나눕니다.
	for (const UTextBlock* Title : SectionTitles)
	{
		if (!bFrame || !LocalRect(Title, Pos, Size)) continue;
		const float Y = Pos.Y + Size.Y * 0.5f + 1;
		FSlateDrawElement::MakeLines(Elements, Top, Geometry.ToPaintGeometry(),
			TArray<FVector2D>{ FVector2D(Pos.X + Size.X + 12, Y), FVector2D(FramePos.X + FrameSize.X - 40, Y) },
			ESlateDrawEffect::None, SilentFog::Ember.CopyWithNewOpacity(0.14f) * Tint, true, 1.f);
	}
	return Top;
}
