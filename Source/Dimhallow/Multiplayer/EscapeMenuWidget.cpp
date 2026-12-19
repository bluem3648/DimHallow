#include "Multiplayer/EscapeMenuWidget.h"
#include "SilentFogStyle.h"
#include "DimhallowPlayerController.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Multiplayer/LoadingScreenSubsystem.h"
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
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

TSharedRef<SWidget> UEscapeMenuWidget::RebuildWidget()
{
	// 설정 팝업과 같은 모양: 화면을 어둡게 덮고 가운데에 각진 어두운 판을 둡니다(꺾쇠는 NativePaint에서 그림).
	auto* Dim = WidgetTree->ConstructWidget<UBorder>();
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.55f));
	Dim->SetHorizontalAlignment(HAlign_Center);
	Dim->SetVerticalAlignment(VAlign_Center);
	auto* Frame = WidgetTree->ConstructWidget<UBorder>();
	Frame->SetBrush(SilentFog::PanelBrush());
	Frame->SetPadding(FMargin(40, 28, 40, 24));
	Dim->SetContent(Frame);
	FrameWidget = Frame;
	auto* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetWidthOverride(MenuWidth);
	Frame->SetContent(Size);
	auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Size->SetContent(Column);

	// 제목: 한글 "메뉴" 옆에 영문 부제(NativePaint), 아래에 손으로 그은 밑줄.
	HeadingText = WidgetTree->ConstructWidget<UTextBlock>();
	HeadingText->SetText(Heading);
	FSlateFontInfo HeadingFont = SilentFog::Font(28); HeadingFont.LetterSpacing = 120;
	HeadingText->SetFont(HeadingFont);
	HeadingText->SetColorAndOpacity(SilentFog::Ivory);
	Column->AddChildToVerticalBox(HeadingText)->SetHorizontalAlignment(HAlign_Left);
	auto* Underline = WidgetTree->ConstructWidget<USizeBox>();
	Underline->SetWidthOverride(120); Underline->SetHeightOverride(10);
	HeadingUnderline = Underline;
	auto* UnderlineSlot = Column->AddChildToVerticalBox(Underline);
	UnderlineSlot->SetHorizontalAlignment(HAlign_Left); UnderlineSlot->SetPadding(FMargin(0, 2, 0, 16));

	UTextBlock* Unused = nullptr;
	ResumeButton = MakeMenuButton(Column, ResumeLabel, Unused);
	ResumeButton->OnClicked.AddDynamic(this, &ThisClass::HandleResume);
	SettingsButton = MakeMenuButton(Column, SettingsLabel, Unused);
	SettingsButton->OnClicked.AddDynamic(this, &ThisClass::HandleSettings);
	UTextBlock* Leave = nullptr;
	LeaveButton = MakeMenuButton(Column, ToTitleLabel, Leave);
	LeaveText = Leave;
	LeaveButton->OnClicked.AddDynamic(this, &ThisClass::HandleLeave);
#if !UE_BUILD_SHIPPING
	// [개발용 - 나중에 삭제] 예전처럼 판을 없던 일로 되돌리고 대기실로 갑니다(돈·아이템 유지, 실패로 안 셈)
	DevLeaveKeepButton = MakeMenuButton(Column, NSLOCTEXT("EscapeMenu", "DevLeaveKeep", "(개발용) 유지하고 대기실로"), Unused);
	DevLeaveKeepButton->OnClicked.AddDynamic(this, &ThisClass::HandleDevLeaveKeep);
#endif

	WidgetTree->RootWidget = Dim;
	return Super::RebuildWidget();
}

UButton* UEscapeMenuWidget::MakeMenuButton(UVerticalBox* Column, const FText& Label, UTextBlock*& OutLabel)
{
	// 테두리 없이 글씨만 두고, 마우스를 올리면 글씨가 오른쪽으로 비켜나며 손그림 화살표가 그려집니다.
	auto* Button = WidgetTree->ConstructWidget<UButton>();
	FButtonStyle Style = Button->GetStyle();
	Style.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
	Style.Hovered = Style.Pressed = Style.Disabled = Style.Normal;
	Style.NormalPadding = Style.PressedPadding = FMargin(0);
	SilentFog::ApplyButtonSounds(Style);
	Button->SetStyle(Style);
	OutLabel = WidgetTree->ConstructWidget<UTextBlock>();
	OutLabel->SetText(Label);
	FSlateFontInfo LabelFont = SilentFog::Font(19); LabelFont.LetterSpacing = 60;
	OutLabel->SetFont(LabelFont);
	OutLabel->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.85f));
	OutLabel->SetShadowOffset(FVector2D(1, 1));
	Button->SetContent(OutLabel);
	if (auto* LabelSlot = Cast<UButtonSlot>(OutLabel->Slot))
	{
		LabelSlot->SetHorizontalAlignment(HAlign_Left);
		LabelSlot->SetPadding(FMargin(12, 7, 12, 7));
	}
	Column->AddChildToVerticalBox(Button)->SetHorizontalAlignment(HAlign_Fill);
	Buttons.Add(Button);
	Highlight.Add(0.f);
	return Button;
}

void UEscapeMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(true);
	Sessions = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>() : nullptr;
	RefreshMenu();
}

bool UEscapeMenuWidget::IsLeavingRoom() const
{
	return Sessions && Sessions->IsInRoom();
}

void UEscapeMenuWidget::RefreshMenu()
{
	if (!LeaveText) return;
	if (!Sessions) Sessions = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>() : nullptr;
	// Tab 메뉴의 나가기와 같은 규칙: 로비의 방 밖이면 타이틀로, 게임 중 방장은 모두를 대기실로, 그 밖에는 방을 나갑니다.
	const bool bInRoom = Sessions && Sessions->IsInRoom();
	const bool bLobby = !Sessions || Sessions->IsLobbyWorld();
	const bool bHost = Sessions && Sessions->IsHost();
	LeaveText->SetText(!bInRoom ? ToTitleLabel : bHost ? (bLobby ? HostCloseRoomLabel : HostReturnLabel) : (bLobby ? GuestLeaveLabel : GuestGiveUpLabel));
	LeaveButton->SetIsEnabled(!Sessions || !Sessions->IsBusy());
	if (DevLeaveKeepButton)
	{
		DevLeaveKeepButton->SetVisibility(bInRoom && bHost && !bLobby ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		DevLeaveKeepButton->SetIsEnabled(Sessions && !Sessions->IsBusy());
	}
}

void UEscapeMenuWidget::HandleDevLeaveKeep()
{
	auto* PC = Cast<ADimhallowPlayerController>(GetOwningPlayer());
	if (!Sessions || Sessions->IsBusy() || !Sessions->IsHost() || Sessions->IsLobbyWorld()) return;
	if (Sessions->ReturnPartyToLobby(true) && PC) PC->ToggleEscapeMenu();
	RefreshMenu();
}

void UEscapeMenuWidget::HandleResume()
{
	if (auto* PC = Cast<ADimhallowPlayerController>(GetOwningPlayer())) PC->ToggleEscapeMenu();
}

void UEscapeMenuWidget::HandleSettings()
{
	if (auto* PC = Cast<ADimhallowPlayerController>(GetOwningPlayer())) PC->OpenSettings();
}

void UEscapeMenuWidget::HandleLeave()
{
	auto* PC = Cast<ADimhallowPlayerController>(GetOwningPlayer());
	if (!Sessions || Sessions->IsBusy()) return;
	if (!Sessions->IsInRoom())
	{
		// 방에 들어가지 않은 채 로비나 게임 맵을 연 경우에는 바로 타이틀로 돌아갑니다.
		if (ULoadingScreenSubsystem* Loading = GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>())
			Loading->ShowMessage(FText::FromString(TEXT("타이틀로 돌아가는 중")));
		UGameplayStatics::OpenLevel(this, FName(UMultiplayerSessionSubsystem::TitleMap));
		return;
	}
	if (Sessions->IsHost() && !Sessions->IsLobbyWorld())
	{
		// 게임 중 방장은 방을 없애지 않고 모두를 대기실로 데려갑니다.
		if (Sessions->ReturnPartyToLobby() && PC) PC->ToggleEscapeMenu();
		RefreshMenu();
		return;
	}
	Sessions->LeaveRoom();
	RefreshMenu();
}

FReply UEscapeMenuWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Tab)
	{
		HandleResume();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

FLinearColor UEscapeMenuWidget::GetRestingLabelColor(const UButton* Button) const
{
	// 방을 나가거나 끝내는 버튼은 붉은 잉크로 둡니다. 타이틀로 가기만 하는 경우는 평범한 색입니다.
	if (Button == LeaveButton && IsLeavingRoom()) return SilentFog::RedInk;
	return SilentFog::Ivory.CopyWithNewOpacity(0.78f);
}

void UEscapeMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	for (int32 i = 0; i < Buttons.Num(); ++i)
	{
		UButton* Button = Buttons[i];
		if (!Button) continue;
		const bool bOn = Button->GetIsEnabled() && (Button->IsHovered() || Button->HasKeyboardFocus());
		float& H = Highlight[i];
		H = FMath::FInterpTo(H, bOn ? 1.f : 0.f, InDeltaTime, HoverAnimSpeed);
		if (FMath::Abs(H - (bOn ? 1.f : 0.f)) < 0.002f) H = bOn ? 1.f : 0.f;
		auto* Label = Cast<UTextBlock>(Button->GetContent());
		if (!Label) continue;
		// 붉은 버튼은 올려도 아주 밝아지지 않게 해 경고색을 유지합니다.
		const bool bRed = Button == LeaveButton && IsLeavingRoom();
		FLinearColor Color = FMath::Lerp(GetRestingLabelColor(Button), FLinearColor(0.97f, 0.95f, 0.88f, 1.f), bRed ? H * 0.4f : H);
		if (!Button->GetIsEnabled()) Color.A *= 0.4f;
		Label->SetColorAndOpacity(Color);
		if (auto* LabelSlot = Cast<UButtonSlot>(Label->Slot)) LabelSlot->SetPadding(FMargin(12 + 34.f * H, 7, 12, 7));
	}
}

int32 UEscapeMenuWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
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
	FVector2D Pos, Size;
	if (LocalRect(FrameWidget, Pos, Size))
		SilentFog::DrawCornerMarks(Elements, Top, Geometry, Pos - FVector2D(4, 4), Size + FVector2D(8, 8), 14.f, SilentFog::Ember * Tint);
	if (LocalRect(HeadingUnderline, Pos, Size))
		SilentFog::DrawScratchUnderline(Elements, Top, Geometry, Pos, Size.X, SilentFog::Ember * Tint);
	if (LocalRect(HeadingText, Pos, Size))
	{
		FSlateFontInfo CaptionFont = SilentFog::LatinFont(17); CaptionFont.LetterSpacing = 80;
		FSlateDrawElement::MakeText(Elements, Top, Geometry.ToPaintGeometry(FVector2D(200, 24),
			FSlateLayoutTransform(Pos + FVector2D(HeadingText->GetDesiredSize().X + 12, Size.Y * 0.5f - 6))),
			Caption.ToString(), CaptionFont, ESlateDrawEffect::None, SilentFog::Ember.CopyWithNewOpacity(0.6f) * Tint);
	}
	// 버튼 줄 위의 가는 구분선과, 마우스를 올린 버튼의 손그림 화살표
	if (Buttons.Num() > 0 && LocalRect(Buttons[0], Pos, Size))
		FSlateDrawElement::MakeLines(Elements, Top, Geometry.ToPaintGeometry(), TArray<FVector2D>{ FVector2D(Pos.X + 4, Pos.Y - 6), FVector2D(Pos.X + Size.X - 4, Pos.Y - 6) },
			ESlateDrawEffect::None, SilentFog::Ember.CopyWithNewOpacity(0.12f) * Tint, true, 1.f);
	for (int32 i = 0; i < Buttons.Num(); ++i)
	{
		const float A = Highlight.IsValidIndex(i) ? Highlight[i] : 0.f;
		if (A <= 0.01f || !LocalRect(Buttons[i], Pos, Size)) continue;
		FLinearColor Color = SilentFog::Ember * Tint; Color.A *= A;
		SilentFog::DrawScratchArrow(Elements, Top, Geometry, Pos + FVector2D(10, (Size.Y - 14 * 0.9f) * 0.5f - 2.f), 0.9f, Color, A);
	}
	return Top;
}
