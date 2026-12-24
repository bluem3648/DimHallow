#include "Multiplayer/LobbyMapScreenWidget.h"
#include "Multiplayer/LobbyMapMonitor.h"
#include "Multiplayer/LoadingScreenSubsystem.h"
#include "Multiplayer/MultiplayerMapSettings.h"
#include "Shop/RoomBank.h"
#include "SilentFogStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Fonts/CompositeFont.h"
#include "Styling/CoreStyle.h"
#include "Rendering/DrawElements.h"

namespace
{
	// 색은 시안(sRGB 16진수)과 똑같이 보이도록 FColor로 적고 선형 색으로 바꿉니다
	/** Bright phosphor green of the old screen, #5DFF7A */
	const FLinearColor Phosphor(FColor(0x5D, 0xFF, 0x7A));
	/** Dim phosphor for secondary lines, #2A8A3C */
	const FLinearColor PhosphorDim(FColor(0x2A, 0x8A, 0x3C));
	/** Amber for prices and status, #FFB238 */
	const FLinearColor Amber(FColor(0xFF, 0xB2, 0x38));
	/** Screen glass behind the text, #020A04 */
	const FLinearColor Glass(FColor(0x02, 0x0A, 0x04));
	/** Dark text on the bright selection bar, #021006 */
	const FLinearColor Ink(FColor(0x02, 0x10, 0x06));
	/** Fill of the action button, #0B3A16 */
	const FLinearColor ButtonFill(FColor(0x0B, 0x3A, 0x16));
	/** Fill of the action button under the mouse, #13561F */
	const FLinearColor ButtonHover(FColor(0x13, 0x56, 0x1F));
	/** Fill of a list row under the mouse, #082C10 */
	const FLinearColor RowHover(FColor(0x08, 0x2C, 0x10));
	/** Index the list uses for the temporary map debug mode row, below the default map */
	constexpr int32 DebugRowIndex = 1000;
	/** Size the screen is laid out at; the world copy and the full screen copy are scaled from it */
	const FVector2D DesignSize(1024.0f, 768.0f);

	/**
	 *  Galmuri 11 pixel font at a pixel height. Its strokes line up with whole pixels at multiples of 11 px.
	 *  Falls back to the game font when the file is missing
	 */
	FSlateFontInfo PixelFont(int32 Pixels, bool bBold = false)
	{
		static TSharedPtr<const FCompositeFont> Regular, Bold;
		TSharedPtr<const FCompositeFont>& Typeface = bBold ? Bold : Regular;
		if (!Typeface)
		{
			const FString File = FPaths::ProjectContentDir() / (bBold ? TEXT("UI/Fonts/Galmuri11-Bold.ttf") : TEXT("UI/Fonts/Galmuri11.ttf"));
			if (!FPaths::FileExists(File)) return SilentFog::Font(Pixels * 3 / 4);
			Typeface = MakeShared<FCompositeFont>(FName(TEXT("Regular")), File, EFontHinting::None, EFontLoadingPolicy::LazyLoad);
		}
		// Slate 글꼴 크기는 포인트라서 픽셀 높이의 3/4을 넣어야 그 높이로 그려집니다
		return FSlateFontInfo(Typeface, Pixels * 0.75f);
	}

	/** Square box with an optional outline, the blocky look of the old screen */
	FSlateRoundedBoxBrush Block(const FLinearColor& Fill, const FLinearColor& Outline = FLinearColor::Transparent, float Width = 0.0f)
	{
		return FSlateRoundedBoxBrush(Fill, 0.0f, Outline, Width);
	}

	/** Name, description and picture of a map, from the loading screen list. Falls back to the map's file name */
	const FLoadingScreenMapInfo* FindLoadingInfo(const FString& PackageName)
	{
		return GetDefault<ULoadingScreenSettings>()->Maps.FindByPredicate([&PackageName](const FLoadingScreenMapInfo& Info)
		{
			return Info.Map.ToSoftObjectPath().GetLongPackageName() == PackageName;
		});
	}

	FText GetMapName(const FString& PackageName)
	{
		const FLoadingScreenMapInfo* Info = FindLoadingInfo(PackageName);
		return Info && !Info->DisplayName.IsEmpty() ? Info->DisplayName : FText::FromString(FPackageName::GetShortName(PackageName));
	}

	FText Money(int32 Amount)
	{
		return FText::Format(NSLOCTEXT("LobbyMap", "Money", "${0}"), FText::AsNumber(Amount));
	}
}

void ULobbyMapRowHandler::HandleClicked()
{
	if (ULobbyMapScreenWidget* Owner = Screen.Get()) Owner->ClickRow(Index);
}

void ULobbyMapScreenWidget::Setup(ALobbyMapMonitor* InMonitor, bool bInInteractive)
{
	Monitor = InMonitor;
	bInteractive = bInInteractive;
	SetIsFocusable(bInteractive);
}

TSharedRef<SWidget> ULobbyMapScreenWidget::RebuildWidget()
{
	// 화면 크기는 1024×768로 잡고, 월드 모니터와 전체 화면 둘 다 그 비율 그대로 늘리거나 줄입니다
	UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>();
	Backdrop->SetBrush(FSlateColorBrush(bInteractive ? FLinearColor(0, 0, 0, 0.82f) : FLinearColor::Black));
	Backdrop->SetPadding(FMargin(bInteractive ? 40.0f : 0.0f));
	WidgetTree->RootWidget = Backdrop;

	UScaleBox* Fit = WidgetTree->ConstructWidget<UScaleBox>();
	Fit->SetStretch(EStretch::ScaleToFit);
	Backdrop->SetContent(Fit);
	DesignBox = WidgetTree->ConstructWidget<USizeBox>();
	DesignBox->SetWidthOverride(DesignSize.X);
	DesignBox->SetHeightOverride(DesignSize.Y);
	Fit->SetContent(DesignBox);

	// 오래된 녹색 단말기 화면: 모서리만 둥근 검은 유리, 안쪽은 전부 각진 픽셀 상자입니다
	UBorder* Screen = WidgetTree->ConstructWidget<UBorder>();
	Screen->SetBrush(FSlateRoundedBoxBrush(Glass, 28.0f, FLinearColor::Black, 6.0f));
	Screen->SetPadding(FMargin(28.0f, 20.0f, 28.0f, 20.0f));
	DesignBox->SetContent(Screen);

	UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>();
	Screen->SetContent(Rows);
	auto MakeText = [this](int32 Pixels, const FLinearColor& Color)
	{
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
		Text->SetFont(PixelFont(Pixels));
		Text->SetColorAndOpacity(Color);
		return Text;
	};

	// 머리줄: > 행선지_선택 과 깜박이는 네모 커서, 오른쪽에 방 금고
	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>();
	Rows->AddChildToVerticalBox(Header);
	UTextBlock* Title = MakeText(33, Phosphor);
	Title->SetText(NSLOCTEXT("LobbyMap", "Title", "> 행선지_선택"));
	Header->AddChildToHorizontalBox(Title)->SetVerticalAlignment(VAlign_Center);
	USizeBox* CursorSize = WidgetTree->ConstructWidget<USizeBox>();
	CursorSize->SetWidthOverride(12.0f);
	CursorSize->SetHeightOverride(22.0f);
	CursorText = WidgetTree->ConstructWidget<UBorder>();
	CursorText->SetBrush(FSlateColorBrush(Phosphor));
	CursorSize->SetContent(CursorText);
	Header->AddChildToHorizontalBox(CursorSize)->SetVerticalAlignment(VAlign_Center);
	Header->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USizeBox>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	MoneyText = MakeText(22, Amber);
	Header->AddChildToHorizontalBox(MoneyText)->SetVerticalAlignment(VAlign_Center);

	UTextBlock* System = MakeText(22, PhosphorDim);
	System->SetText(NSLOCTEXT("LobbyMap", "System", "DIMHALLOW TRANSIT SYS v0.3 · LINK OK"));
	Rows->AddChildToVerticalBox(System)->SetPadding(FMargin(0, 4, 0, 0));

	// 점선 구분선: 짧은 대시를 일정한 간격으로 늘어놓습니다
	UHorizontalBox* Rule = WidgetTree->ConstructWidget<UHorizontalBox>();
	Rule->SetClipping(EWidgetClipping::ClipToBounds);
	for (int32 Dash = 0; Dash < 120; ++Dash)
	{
		USizeBox* DashSize = WidgetTree->ConstructWidget<USizeBox>();
		DashSize->SetWidthOverride(6.0f);
		DashSize->SetHeightOverride(2.0f);
		UBorder* DashFill = WidgetTree->ConstructWidget<UBorder>();
		DashFill->SetBrush(FSlateColorBrush(PhosphorDim));
		DashSize->SetContent(DashFill);
		Rule->AddChildToHorizontalBox(DashSize)->SetPadding(FMargin(0, 0, 4, 0));
	}
	Rows->AddChildToVerticalBox(Rule)->SetPadding(FMargin(0, 12, 0, 16));

	// 본문: 왼쪽 맵 목록, 오른쪽 고른 맵 설명
	UHorizontalBox* Body = WidgetTree->ConstructWidget<UHorizontalBox>();
	Rows->AddChildToVerticalBox(Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	USizeBox* ListSize = WidgetTree->ConstructWidget<USizeBox>();
	ListSize->SetWidthOverride(380.0f);
	Body->AddChildToHorizontalBox(ListSize)->SetPadding(FMargin(0, 0, 24, 0));
	UVerticalBox* LeftColumn = WidgetTree->ConstructWidget<UVerticalBox>();
	ListSize->SetContent(LeftColumn);
	List = WidgetTree->ConstructWidget<UScrollBox>();
	List->SetScrollBarVisibility(ESlateVisibility::Collapsed);
	LeftColumn->AddChildToVerticalBox(List)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	// 맵 목록 아래 방 설정: 죽인 괴물로 돈을 버는 방식을 전리품과 시체 끌기 중 하나만 고릅니다. 방장만 누를 수 있고 모두에게 같은 값이 보입니다
	UTextBlock* OptionsTitle = MakeText(22, PhosphorDim);
	OptionsTitle->SetText(NSLOCTEXT("LobbyMap", "Options", "> 판 설정: 잡은 괴물"));
	LeftColumn->AddChildToVerticalBox(OptionsTitle)->SetPadding(FMargin(0, 12, 0, 4));
	FButtonStyle OptionStyle;
	OptionStyle.Normal = Block(FLinearColor::Transparent, PhosphorDim, 2.0f);
	OptionStyle.Hovered = Block(RowHover, Phosphor, 2.0f);
	OptionStyle.Pressed = Block(Phosphor, Phosphor, 2.0f);
	OptionStyle.Disabled = OptionStyle.Normal;
	OptionStyle.NormalPadding = OptionStyle.PressedPadding = FMargin(8, 4);
	SilentFog::ApplyButtonSounds(OptionStyle);
	const auto AddOption = [&](TObjectPtr<UButton>& Button, TObjectPtr<UTextBlock>& Text, const FMargin& OptionPadding)
	{
		Button = WidgetTree->ConstructWidget<UButton>();
		Button->SetStyle(OptionStyle);
		Text = MakeText(22, Phosphor);
		Button->SetContent(Text);
		if (UButtonSlot* OptionSlot = Cast<UButtonSlot>(Text->Slot)) OptionSlot->SetHorizontalAlignment(HAlign_Left);
		LeftColumn->AddChildToVerticalBox(Button)->SetPadding(OptionPadding);
	};
	AddOption(MonsterDropButton, MonsterDropText, FMargin(0));
	MonsterDropButton->OnClicked.AddDynamic(this, &ULobbyMapScreenWidget::HandlePickMonsterDrops);
	AddOption(CorpseDragButton, CorpseDragText, FMargin(0, 4, 0, 0));
	CorpseDragButton->OnClicked.AddDynamic(this, &ULobbyMapScreenWidget::HandlePickCorpseDrag);
	// 시체를 끌 때만 쓰는 설정이라 그 아래에 들여 둡니다
	AddOption(CorpseLiftButton, CorpseLiftText, FMargin(24, 4, 0, 0));
	CorpseLiftButton->OnClicked.AddDynamic(this, &ULobbyMapScreenWidget::HandleCorpseLiftToggle);

	UVerticalBox* Details = WidgetTree->ConstructWidget<UVerticalBox>();
	Body->AddChildToHorizontalBox(Details)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	USizeBox* PictureBox = WidgetTree->ConstructWidget<USizeBox>();
	PictureBox->SetHeightOverride(300.0f);
	Details->AddChildToVerticalBox(PictureBox);
	UBorder* PictureFrame = WidgetTree->ConstructWidget<UBorder>();
	PictureFrame->SetBrush(Block(Glass, PhosphorDim, 2.0f));
	PictureFrame->SetPadding(FMargin(2.0f));
	PictureBox->SetContent(PictureFrame);
	Picture = WidgetTree->ConstructWidget<UImage>();
	// 오래된 화면처럼 그림도 녹색 한 가지 색으로 물듭니다
	Picture->SetColorAndOpacity(Phosphor);
	PictureFrame->SetContent(Picture);
	NameText = MakeText(33, Phosphor);
	Details->AddChildToVerticalBox(NameText)->SetPadding(FMargin(0, 16, 0, 4));
	StatusText = MakeText(22, Amber);
	Details->AddChildToVerticalBox(StatusText);
	DescriptionText = MakeText(22, PhosphorDim);
	DescriptionText->SetAutoWrapText(true);
	DescriptionText->SetLineHeightPercentage(1.25f);
	Details->AddChildToVerticalBox(DescriptionText)->SetPadding(FMargin(0, 8, 0, 0));
	Details->AddChildToVerticalBox(WidgetTree->ConstructWidget<USizeBox>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	ActionButton = WidgetTree->ConstructWidget<UButton>();
	FButtonStyle ActionStyle;
	ActionStyle.Normal = Block(ButtonFill, Phosphor, 2.0f);
	ActionStyle.Hovered = Block(ButtonHover, Phosphor, 2.0f);
	ActionStyle.Pressed = Block(Phosphor, Phosphor, 2.0f);
	ActionStyle.Disabled = Block(Glass, PhosphorDim, 2.0f);
	ActionStyle.NormalPadding = ActionStyle.PressedPadding = FMargin(16, 8);
	SilentFog::ApplyButtonSounds(ActionStyle);
	ActionButton->SetStyle(ActionStyle);
	ActionButton->OnClicked.AddDynamic(this, &ULobbyMapScreenWidget::HandleAction);
	ActionText = MakeText(22, Phosphor);
	ActionText->SetJustification(ETextJustify::Center);
	ActionButton->SetContent(ActionText);
	Details->AddChildToVerticalBox(ActionButton)->SetPadding(FMargin(0, 0, 0, 16));

	HintText = MakeText(22, PhosphorDim);
	Rows->AddChildToVerticalBox(HintText);

	// 월드에 그려진 화면은 보기만 합니다. 조작은 들여다볼 때 뜨는 전체 화면에서만 받습니다
	if (!bInteractive) Backdrop->SetVisibility(ESlateVisibility::HitTestInvisible);

	Refresh();
	return Super::RebuildWidget();
}

int32 ULobbyMapScreenWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (!DesignBox) return Layer;
	// 화면 사각형은 배치 규칙(여백을 뺀 영역에 비율을 지켜 맞추고 가운데 정렬)으로 직접 구합니다.
	// 캐시된 위치는 바탕화면 기준이라 창 모드에서 창 위치만큼 어긋납니다
	const float Pad = bInteractive ? 40.0f : 0.0f;
	const FVector2D Avail = AllottedGeometry.GetLocalSize() - FVector2D(Pad * 2.0f);
	const float Unit = FMath::Min(Avail.X / DesignSize.X, Avail.Y / DesignSize.Y);
	if (Unit <= 0.0f) return Layer;
	const FVector2D Size = DesignSize * Unit;
	const FVector2D TopLeft = FVector2D(Pad) + (Avail - Size) * 0.5f;
	const float Fade = InWidgetStyle.GetColorAndOpacityTint().A;
	auto Rect = [&](const FVector2D& Offset, const FVector2D& Extent)
	{
		return AllottedGeometry.ToPaintGeometry(FVector2f(Extent), FSlateLayoutTransform(FVector2f(TopLeft + Offset)));
	};

	// 브라운관 주사선: 화면 기준 4픽셀마다 2픽셀 두께의 어두운 줄
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FLinearColor Line(0.0f, 0.0f, 0.0f, 0.35f * Fade);
	for (float Y = 2.0f; Y < DesignSize.Y; Y += 4.0f)
		FSlateDrawElement::MakeBox(OutDrawElements, Layer + 1, Rect(FVector2D(0.0f, Y * Unit), FVector2D(Size.X, 2.0f * Unit)), White, ESlateDrawEffect::None, Line);

	// 가장자리로 갈수록 어두워지는 화면 테두리
	const FLinearColor Edge(0.0f, 0.0f, 0.0f, 0.6f * Fade), Clear(0.0f, 0.0f, 0.0f, 0.0f);
	const float SideW = 150.0f * Unit, TopH = 110.0f * Unit;
	FSlateDrawElement::MakeGradient(OutDrawElements, Layer + 2, Rect(FVector2D::ZeroVector, FVector2D(SideW, Size.Y)),
		{ FSlateGradientStop(FVector2f(0.0f), Edge), FSlateGradientStop(FVector2f(SideW, 0.0f), Clear) }, Orient_Vertical);
	FSlateDrawElement::MakeGradient(OutDrawElements, Layer + 2, Rect(FVector2D(Size.X - SideW, 0.0f), FVector2D(SideW, Size.Y)),
		{ FSlateGradientStop(FVector2f(0.0f), Clear), FSlateGradientStop(FVector2f(SideW, 0.0f), Edge) }, Orient_Vertical);
	FSlateDrawElement::MakeGradient(OutDrawElements, Layer + 2, Rect(FVector2D::ZeroVector, FVector2D(Size.X, TopH)),
		{ FSlateGradientStop(FVector2f(0.0f), Edge), FSlateGradientStop(FVector2f(0.0f, TopH), Clear) }, Orient_Horizontal);
	FSlateDrawElement::MakeGradient(OutDrawElements, Layer + 2, Rect(FVector2D(0.0f, Size.Y - TopH), FVector2D(Size.X, TopH)),
		{ FSlateGradientStop(FVector2f(0.0f), Clear), FSlateGradientStop(FVector2f(0.0f, TopH), Edge) }, Orient_Horizontal);
	return Layer + 2;
}

void ULobbyMapScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// 방 금고는 클라이언트에 조금 늦게 도착할 수 있어서, 도착하면 그때 붙습니다
	if (!Bank.IsValid())
		if (ARoomBank* Found = ARoomBank::Find(this))
		{
			Bank = Found;
			BankHandle = Found->OnBankChanged.AddUObject(this, &ULobbyMapScreenWidget::Refresh);
			Refresh();
		}
	if (bDrawnLocked != IsLocked()) Refresh();
	// 제목 뒤 커서는 0.5초마다 깜박입니다
	BlinkTime += InDeltaTime;
	if (CursorText) CursorText->SetRenderOpacity(FMath::Fmod(BlinkTime, 1.0f) < 0.5f ? 1.0f : 0.0f);
}

void ULobbyMapScreenWidget::NativeDestruct()
{
	if (ARoomBank* Found = Bank.Get()) Found->OnBankChanged.Remove(BankHandle);
	Bank.Reset();
	Super::NativeDestruct();
}

FReply ULobbyMapScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (bInteractive && (InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::E))
	{
		HandleLeave();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

bool ULobbyMapScreenWidget::IsLocalHost() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

bool ULobbyMapScreenWidget::IsLocked() const
{
	const ALobbyMapMonitor* Owner = Monitor.Get();
	return Owner && Owner->IsLocked();
}

void ULobbyMapScreenWidget::Refresh()
{
	if (!List) return;
	const ARoomBank* Room = Bank.Get();
	const TArray<FSelectableMapInfo>& Maps = GetDefault<UMultiplayerMapSettings>()->SelectableMaps;
	const FString Picked = Room ? Room->GetSelectedMap() : GetDefault<UMultiplayerMapSettings>()->GetDefaultMapPackage();
	bDrawnLocked = IsLocked();
	MoneyText->SetText(Room ? FText::Format(NSLOCTEXT("LobbyMap", "Vault", "방 금고  {0}"), Money(Room->GetMoney())) : FText::GetEmpty());

	List->ClearChildren();
	RowHandlers.Reset();
	const bool bDebugPicked = Room && Room->IsDebugMapMode();
	const FString DefaultMap = GetDefault<UMultiplayerMapSettings>()->GetDefaultMapPackage();
	for (int32 Index = 0; Index < Maps.Num(); ++Index)
	{
		const FString Package = Maps[Index].GetPackageName();
		const bool bPicked = Package == Picked && !bDebugPicked;
		const bool bUnlocked = Room ? Room->IsMapUnlocked(Package) : Maps[Index].UnlockPrice <= 0;
		const bool bShown = Index == ShownIndex || (ShownIndex == INDEX_NONE && bPicked);

		UButton* Row = WidgetTree->ConstructWidget<UButton>();
		FButtonStyle Style;
		// 보고 있는 줄은 터미널의 반전 막대처럼 밝은 녹색으로 칠하고 글자를 어둡게 씁니다
		Style.Normal = Block(bShown ? Phosphor : FLinearColor::Transparent);
		Style.Hovered = bShown ? Style.Normal : Block(RowHover);
		Style.Pressed = Block(Phosphor);
		Style.Disabled = Style.Normal;
		Style.NormalPadding = Style.PressedPadding = FMargin(8, 4);
		SilentFog::ApplyButtonSounds(Style);
		Row->SetStyle(Style);
		ULobbyMapRowHandler* Handler = NewObject<ULobbyMapRowHandler>(this);
		Handler->Screen = this;
		Handler->Index = Index;
		Row->OnClicked.AddDynamic(Handler, &ULobbyMapRowHandler::HandleClicked);
		RowHandlers.Add(Handler);

		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
		Row->SetContent(Line);
		// 버튼 안 내용은 기본이 가운데 정렬이라, 줄 전체를 채워야 가격이 오른쪽 끝에 붙습니다
		if (UButtonSlot* LineSlot = Cast<UButtonSlot>(Line->Slot)) LineSlot->SetHorizontalAlignment(HAlign_Fill);
		UTextBlock* Marker = WidgetTree->ConstructWidget<UTextBlock>();
		Marker->SetFont(PixelFont(22));
		Marker->SetColorAndOpacity(bShown ? Ink : Phosphor);
		Marker->SetText(FText::FromString(bPicked ? TEXT("> ") : TEXT("  ")));
		Line->AddChildToHorizontalBox(Marker);
		UTextBlock* Name = WidgetTree->ConstructWidget<UTextBlock>();
		Name->SetFont(PixelFont(22));
		Name->SetColorAndOpacity(bShown ? Ink : bUnlocked ? Phosphor : PhosphorDim);
		Name->SetText(bUnlocked ? GetMapName(Package).ToUpper() : FText::FromString(TEXT("??????????")));
		Line->AddChildToHorizontalBox(Name)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		UTextBlock* State = WidgetTree->ConstructWidget<UTextBlock>();
		State->SetFont(PixelFont(22));
		State->SetColorAndOpacity(bShown ? Ink : bUnlocked ? PhosphorDim : Amber);
		State->SetText(!bUnlocked ? Money(Maps[Index].UnlockPrice) : bPicked ? FText::FromString(TEXT("★")) : FText::GetEmpty());
		Line->AddChildToHorizontalBox(State)->SetVerticalAlignment(VAlign_Center);
		List->AddChild(Row);
#if !UE_BUILD_SHIPPING
		if (Package == DefaultMap) AddDebugRow(bDebugPicked);
#endif
	}
	RefreshDetails();
}

void ULobbyMapScreenWidget::RefreshDetails()
{
	const ARoomBank* Room = Bank.Get();
	// 판 설정은 디버그 모드 행선지에도 그대로 쓰이므로 어느 줄을 보든 먼저 맞춥니다
	const bool bCanSet = bInteractive && IsLocalHost() && !IsLocked();
	const bool bMonsterDrops = !Room || Room->AreMonsterDropsOn();
	MonsterDropText->SetText(bMonsterDrops ? NSLOCTEXT("LobbyMap", "MonsterDropsOn", "(*) 전리품 줍기 + 수레·우클릭 들기") : NSLOCTEXT("LobbyMap", "MonsterDropsOff", "( ) 전리품 줍기 + 수레·우클릭 들기"));
	MonsterDropText->SetColorAndOpacity(bMonsterDrops ? Phosphor : PhosphorDim);
	MonsterDropButton->SetIsEnabled(bCanSet);
	CorpseDragText->SetText(bMonsterDrops ? NSLOCTEXT("LobbyMap", "CorpseDragOff", "( ) 시체 끌기") : NSLOCTEXT("LobbyMap", "CorpseDragOn", "(*) 시체 끌기"));
	CorpseDragText->SetColorAndOpacity(bMonsterDrops ? PhosphorDim : Phosphor);
	CorpseDragButton->SetIsEnabled(bCanSet);
	// 전리품을 고르면 숲에 판매기를 세우지 않으므로 꺼진 것으로 보이고 누를 수 없습니다. 저장된 값은 남아서 시체 끌기로 돌아오면 다시 나옵니다
	const bool bCorpseLifts = Room && !bMonsterDrops && Room->AreCorpseLiftModulesOn();
	CorpseLiftText->SetText(bCorpseLifts ? NSLOCTEXT("LobbyMap", "CorpseLiftsOn", "[x] 숲 곳곳 시체 판매기 2곳") : NSLOCTEXT("LobbyMap", "CorpseLiftsOff", "[ ] 숲 곳곳 시체 판매기 2곳"));
	CorpseLiftText->SetColorAndOpacity(bCorpseLifts ? Phosphor : PhosphorDim);
	CorpseLiftButton->SetIsEnabled(bCanSet && !bMonsterDrops);
	if (ShownIndex == DebugRowIndex || (ShownIndex == INDEX_NONE && Room && Room->IsDebugMapMode())) { RefreshDebugDetails(); return; }
	const TArray<FSelectableMapInfo>& Maps = GetDefault<UMultiplayerMapSettings>()->SelectableMaps;
	const FString Picked = Room ? Room->GetSelectedMap() : GetDefault<UMultiplayerMapSettings>()->GetDefaultMapPackage();
	int32 Index = ShownIndex;
	if (!Maps.IsValidIndex(Index)) Index = Maps.IndexOfByPredicate([&Picked](const FSelectableMapInfo& Info) { return Info.GetPackageName() == Picked; });
	const FSelectableMapInfo* Shown = Maps.IsValidIndex(Index) ? &Maps[Index] : nullptr;
	const FString Package = Shown ? Shown->GetPackageName() : Picked;
	const FLoadingScreenMapInfo* Info = FindLoadingInfo(Package);
	const bool bUnlocked = Room ? Room->IsMapUnlocked(Package) : (!Shown || Shown->UnlockPrice <= 0);
	const bool bPicked = Package == Picked && !(Room && Room->IsDebugMapMode());
	const int32 Price = Shown ? Shown->UnlockPrice : 0;

	NameText->SetText(GetMapName(Package).ToUpper());
	DescriptionText->SetText(Info ? Info->Description : FText::GetEmpty());
	UTexture2D* Texture = Info ? Info->Image.LoadSynchronous() : nullptr;
	Picture->SetBrushFromTexture(Texture);
	Picture->SetVisibility(Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);

	if (bPicked) StatusText->SetText(NSLOCTEXT("LobbyMap", "StatusPicked", "[ 현재 행선지 ]"));
	else if (!bUnlocked) StatusText->SetText(FText::Format(NSLOCTEXT("LobbyMap", "StatusLocked", "[ 잠김 · 해금 {0} ]"), Money(Price)));
	else if (Price <= 0) StatusText->SetText(NSLOCTEXT("LobbyMap", "StatusFree", "[ 기본 맵 ]"));
	else StatusText->SetText(NSLOCTEXT("LobbyMap", "StatusUnlocked", "[ 해금됨 ]"));

	// 버튼: 잠긴 맵은 해금(두 번 눌러야 돈이 나갑니다), 열린 맵은 행선지로 정하기
	const bool bHost = IsLocalHost();
	const bool bLocked = IsLocked();
	if (!bUnlocked)
	{
		const bool bAfford = Room && Room->CanAfford(Price);
		ActionText->SetText(!bAfford ? FText::Format(NSLOCTEXT("LobbyMap", "CannotAfford", "[ 돈이 모자랍니다 {0} ]"), Money(Price))
			: bConfirmUnlock ? FText::Format(NSLOCTEXT("LobbyMap", "ConfirmUnlock", "[ 한 번 더 눌러 해금 {0} ]"), Money(Price))
			: FText::Format(NSLOCTEXT("LobbyMap", "Unlock", "[ 해금하기 {0} ]"), Money(Price)));
		ActionButton->SetIsEnabled(bInteractive && bHost && !bLocked && bAfford);
	}
	else
	{
		ActionText->SetText(bPicked ? NSLOCTEXT("LobbyMap", "Picked", "[ 이 맵으로 출발합니다 ]") : NSLOCTEXT("LobbyMap", "Pick", "[ 이 맵으로 정하기 ]"));
		// 이미 고른 맵은 누를 일이 없지만, 흐리게 하지 않고 안내판처럼 밝게 둔 채 클릭만 받지 않습니다
		ActionButton->SetIsEnabled(bInteractive && bHost && !bLocked);
	}
	const bool bShowOnly = bUnlocked && bPicked;
	ActionButton->SetVisibility(!bInteractive ? ESlateVisibility::Collapsed : bShowOnly ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Visible);

	if (bLocked) HintText->SetText(NSLOCTEXT("LobbyMap", "HintLocked", "출발했습니다"));
	else if (!bInteractive) HintText->SetText(NSLOCTEXT("LobbyMap", "HintWorld", "방장이 행선지를 고릅니다"));
	else if (bHost) HintText->SetText(NSLOCTEXT("LobbyMap", "HintHost", "클릭: 고르기    ESC·E: 나가기"));
	else HintText->SetText(NSLOCTEXT("LobbyMap", "HintGuest", "행선지는 방장만 바꿀 수 있습니다    ESC·E: 나가기"));
}

void ULobbyMapScreenWidget::ClickRow(int32 Index)
{
	if (bInteractive && Index == DebugRowIndex)
	{
		ShownIndex = Index;
		bConfirmUnlock = false;
		if (ARoomBank* Room = Bank.Get(); Room && IsLocalHost() && !IsLocked()) Room->SetDebugMapMode(true);
		Refresh();
		return;
	}
	const TArray<FSelectableMapInfo>& Maps = GetDefault<UMultiplayerMapSettings>()->SelectableMaps;
	if (!bInteractive || !Maps.IsValidIndex(Index)) return;
	if (Index != ShownIndex) bConfirmUnlock = false;
	ShownIndex = Index;
	// 방장은 열린 맵을 누르면 바로 행선지로 정합니다. 잠긴 맵은 설명만 보여 주고, 해금은 버튼으로 합니다
	ARoomBank* Room = Bank.Get();
	if (Room && IsLocalHost() && !IsLocked() && Room->IsMapUnlocked(Maps[Index].GetPackageName()))
		Room->TrySelectMap(Maps[Index].GetPackageName());
	Refresh();
}

void ULobbyMapScreenWidget::HandleAction()
{
	ARoomBank* Room = Bank.Get();
	if (ShownIndex == DebugRowIndex)
	{
		if (Room && IsLocalHost() && !IsLocked()) Room->SetDebugMapMode(true);
		Refresh();
		return;
	}
	const TArray<FSelectableMapInfo>& Maps = GetDefault<UMultiplayerMapSettings>()->SelectableMaps;
	const FString Picked = Room ? Room->GetSelectedMap() : FString();
	const int32 Index = Maps.IsValidIndex(ShownIndex) ? ShownIndex
		: Maps.IndexOfByPredicate([&Picked](const FSelectableMapInfo& Info) { return Info.GetPackageName() == Picked; });
	if (!Room || !Maps.IsValidIndex(Index) || !IsLocalHost() || IsLocked()) return;
	const FString Package = Maps[Index].GetPackageName();
	if (!Room->IsMapUnlocked(Package))
	{
		// 돈이 나가는 일이라 한 번 더 눌러야 해금합니다
		if (!bConfirmUnlock) { bConfirmUnlock = true; RefreshDetails(); return; }
		bConfirmUnlock = false;
		if (Room->TryUnlockMap(Package)) Room->TrySelectMap(Package);
	}
	else Room->TrySelectMap(Package);
	Refresh();
}

void ULobbyMapScreenWidget::HandleCorpseLiftToggle()
{
	ARoomBank* Room = Bank.Get();
	if (!Room || !bInteractive || !IsLocalHost() || IsLocked()) return;
	Room->SetCorpseLiftModules(!Room->AreCorpseLiftModulesOn());
	Refresh();
}

void ULobbyMapScreenWidget::HandlePickMonsterDrops()
{
	SetMonsterDrops(true);
}

void ULobbyMapScreenWidget::HandlePickCorpseDrag()
{
	SetMonsterDrops(false);
}

void ULobbyMapScreenWidget::SetMonsterDrops(bool bOn)
{
	ARoomBank* Room = Bank.Get();
	if (!Room || !bInteractive || !IsLocalHost() || IsLocked()) return;
	Room->SetMonsterDrops(bOn);
	Refresh();
}

void ULobbyMapScreenWidget::HandleLeave()
{
	if (ALobbyMapMonitor* Owner = Monitor.Get()) Owner->EndLocalUse();
}

void ULobbyMapScreenWidget::AddDebugRow(bool bPicked)
{
	// 임시 맵 테스트용 줄입니다. 기본 맵 바로 아래에 호박색으로 둡니다
	const bool bShown = ShownIndex == DebugRowIndex || (ShownIndex == INDEX_NONE && bPicked);
	UButton* Row = WidgetTree->ConstructWidget<UButton>();
	FButtonStyle Style;
	Style.Normal = Block(bShown ? Amber : FLinearColor::Transparent);
	Style.Hovered = bShown ? Style.Normal : Block(RowHover);
	Style.Pressed = Block(Amber);
	Style.Disabled = Style.Normal;
	Style.NormalPadding = Style.PressedPadding = FMargin(8, 4);
	SilentFog::ApplyButtonSounds(Style);
	Row->SetStyle(Style);
	ULobbyMapRowHandler* Handler = NewObject<ULobbyMapRowHandler>(this);
	Handler->Screen = this;
	Handler->Index = DebugRowIndex;
	Row->OnClicked.AddDynamic(Handler, &ULobbyMapRowHandler::HandleClicked);
	RowHandlers.Add(Handler);

	UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
	Row->SetContent(Line);
	if (UButtonSlot* LineSlot = Cast<UButtonSlot>(Line->Slot)) LineSlot->SetHorizontalAlignment(HAlign_Fill);
	auto AddText = [&](const FString& String, bool bFill)
	{
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
		Text->SetFont(PixelFont(22));
		Text->SetColorAndOpacity(bShown ? Ink : Amber);
		Text->SetText(FText::FromString(String));
		UHorizontalBoxSlot* TextSlot = Line->AddChildToHorizontalBox(Text);
		if (bFill) TextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	};
	AddText(bPicked ? TEXT("> ") : TEXT("  "), false);
	AddText(TEXT("[DEBUG] 맵 테스트"), true);
	AddText(bPicked ? TEXT("★") : TEXT(""), false);
	List->AddChild(Row);
}

void ULobbyMapScreenWidget::RefreshDebugDetails()
{
	const ARoomBank* Room = Bank.Get();
	const bool bPicked = Room && Room->IsDebugMapMode();
	const FString DefaultMap = GetDefault<UMultiplayerMapSettings>()->GetDefaultMapPackage();

	NameText->SetText(NSLOCTEXT("LobbyMap", "DebugName", "MAP DEBUG MODE"));
	StatusText->SetText(bPicked ? NSLOCTEXT("LobbyMap", "DebugPicked", "[ 현재 행선지 · 테스트용 ]") : NSLOCTEXT("LobbyMap", "DebugStatus", "[ 테스트용 · 개발 빌드 전용 ]"));
	DescriptionText->SetText(FText::Format(NSLOCTEXT("LobbyMap", "DebugDescription",
		"{0} 맵을 디버그 게임 모드로 엽니다. 슬롯마다 이름표와 들어간 모듈이 위에 뜹니다.\n"
		"콘솔(~) 명령: MapDebug.List · Modules 슬롯 · Set 슬롯 모듈 · Seed 시드 · Monsters 0 · Battery 1 · Go 슬롯 · Help"),
		GetMapName(DefaultMap)));
	Picture->SetVisibility(ESlateVisibility::Hidden);

	const bool bLocked = IsLocked();
	ActionText->SetText(bPicked ? NSLOCTEXT("LobbyMap", "DebugGo", "[ 디버그 모드로 출발합니다 ]") : NSLOCTEXT("LobbyMap", "DebugPick", "[ 디버그 모드로 정하기 ]"));
	ActionButton->SetIsEnabled(bInteractive && IsLocalHost() && !bLocked);
	ActionButton->SetVisibility(!bInteractive ? ESlateVisibility::Collapsed : bPicked ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Visible);

	if (bLocked) HintText->SetText(NSLOCTEXT("LobbyMap", "HintLocked", "출발했습니다"));
	else if (!bInteractive) HintText->SetText(NSLOCTEXT("LobbyMap", "HintWorld", "방장이 행선지를 고릅니다"));
	else if (IsLocalHost()) HintText->SetText(NSLOCTEXT("LobbyMap", "HintHost", "클릭: 고르기    ESC·E: 나가기"));
	else HintText->SetText(NSLOCTEXT("LobbyMap", "HintGuest", "행선지는 방장만 바꿀 수 있습니다    ESC·E: 나가기"));
}
