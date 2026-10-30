#include "Multiplayer/GameSettingsWidget.h"
#include "SilentFogStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/ComboBoxString.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "GameFramework/GameUserSettings.h"
#include "Styling/CoreStyle.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Algo/MaxElement.h"
#include "Misc/ConfigCacheIni.h"
#include "Containers/Ticker.h"
#include "DynamicRHI.h"
#include "MoviePlayer.h"
#include "gogameso.h"

namespace
{
	/** Section in GameUserSettings.ini for our own screen settings. Kept from when the settings lived on the title screen */
	const TCHAR* ScreenSettingsSection = TEXT("/Script/gogameso.TitleScreenWidget");

	/** Set once the player has picked a resolution themselves */
	const TCHAR* ResolutionChosenKey = TEXT("bResolutionChosen");
}

int32 UGameSettingsWidget::GetMaxMonitorRefreshRate()
{
	FScreenResolutionArray Modes;
	int32 Best = 0;
	if (GDynamicRHI && RHIGetAvailableResolutions(Modes, false))
		for (const FScreenResolutionRHI& Mode : Modes) Best = FMath::Max(Best, int32(Mode.RefreshRate));
	return Best > 0 ? Best : 60;
}

void UGameSettingsWidget::ApplyStartupScreenSettings()
{
	// 에디터 안(PIE)에서는 에디터 창 크기를 건드리지 않습니다.
	static bool bApplied = false;
	auto* Settings = UGameUserSettings::GetGameUserSettings();
	if (GIsEditor || bApplied || !Settings)
	{
		UE_LOG(Loggogameso, Log, TEXT("[Title] Startup screen settings skipped (editor: %d, applied: %d)"), GIsEditor, bApplied);
		return;
	}
	// 로딩 화면(무비 플레이어)이 그려지는 중에 창 모드를 바꾸면 렌더러가 충돌하므로 끝난 뒤에 적용합니다.
	if (IsMoviePlayerEnabled() && GetMoviePlayer()->IsMovieCurrentlyPlaying())
	{
		static FTSTicker::FDelegateHandle Retry;
		if (!Retry.IsValid())
		{
			Retry = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
			{
				if (GetMoviePlayer()->IsMovieCurrentlyPlaying()) return true;
				Retry.Reset();
				ApplyStartupScreenSettings();
				return false;
			}), 0.1f);
		}
		return;
	}
	bApplied = true;

	bool bChosen = false;
	GConfig->GetBool(ScreenSettingsSection, ResolutionChosenKey, bChosen, GGameUserSettingsIni);
	TArray<FIntPoint> Sizes;
	if (!bChosen && UKismetSystemLibrary::GetSupportedFullscreenResolutions(Sizes) && !Sizes.IsEmpty())
	{
		Settings->SetScreenResolution(*Algo::MaxElementBy(Sizes, [](const FIntPoint& Size) { return int64(Size.X) * Size.Y; }));
	}
	// 프레임 제한은 모니터 주사율까지만 둡니다. 처음(무제한)이거나 더 높으면 주사율에 맞춥니다.
	const int32 MaxRefresh = GetMaxMonitorRefreshRate();
	if (Settings->GetFrameRateLimit() <= 0.0f || Settings->GetFrameRateLimit() > MaxRefresh) Settings->SetFrameRateLimit(float(MaxRefresh));
	// 저장된 프레임 제한·수직 동기화·그래픽 품질도 시작할 때 다시 적용합니다.
	Settings->ApplyNonResolutionSettings();
	// 명령줄의 창 크기(-ResX 등)보다 저장된 설정을 우선합니다.
	Settings->ApplyResolutionSettings(false); Settings->SaveSettings();
	UE_LOG(Loggogameso, Log, TEXT("[Title] Startup screen %dx%d mode %d (picked by player: %d), frame limit %.0f of monitor %d Hz"),
		Settings->GetScreenResolution().X, Settings->GetScreenResolution().Y, static_cast<int32>(Settings->GetFullscreenMode()), bChosen,
		Settings->GetFrameRateLimit(), MaxRefresh);
}

TSharedRef<SWidget> UGameSettingsWidget::RebuildWidget()
{
	UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>();
	// 설정은 모두 누르면 아래로 목록이 펼쳐지는 드롭다운입니다. 숲 배경 위에서도 읽히도록 어두운 바탕에 큰 글씨를 씁니다.
	auto AddDropdown = [this, Rows](const FText& Name, TArrayView<const FString> Options)
	{
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(Name);
		Label->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 18));
		Label->SetColorAndOpacity(FLinearColor(0.92f, 0.92f, 0.87f));
		Label->SetShadowOffset(FVector2D(1, 1)); Label->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.9f));
		auto* LabelSize = WidgetTree->ConstructWidget<USizeBox>();
		LabelSize->SetWidthOverride(140); LabelSize->SetContent(Label);
		Row->AddChildToHorizontalBox(LabelSize)->SetVerticalAlignment(VAlign_Center);

		auto* Box = WidgetTree->ConstructWidget<UComboBoxString>();
		FComboBoxStyle Style = Box->GetWidgetStyle();
		auto Tint = [](FSlateBrush& Brush, const FLinearColor& Color)
		{
			Brush.DrawAs = ESlateBrushDrawType::RoundedBox; Brush.TintColor = Color;
			Brush.OutlineSettings = FSlateBrushOutlineSettings(4.f, FLinearColor(0.90f, 0.88f, 0.82f, 0.35f), 1.f);
		};
		Tint(Style.ComboButtonStyle.ButtonStyle.Normal, FLinearColor(0.02f, 0.03f, 0.035f, 0.92f));
		Tint(Style.ComboButtonStyle.ButtonStyle.Hovered, FLinearColor(0.08f, 0.10f, 0.11f, 0.95f));
		Tint(Style.ComboButtonStyle.ButtonStyle.Pressed, FLinearColor(0.12f, 0.14f, 0.15f, 0.95f));
		Tint(Style.ComboButtonStyle.ButtonStyle.Disabled, FLinearColor(0.02f, 0.03f, 0.035f, 0.5f));
		Tint(Style.ComboButtonStyle.MenuBorderBrush, FLinearColor(0.02f, 0.03f, 0.035f, 0.98f));
		Style.ComboButtonStyle.MenuBorderPadding = FMargin(4);
		Style.ContentPadding = FMargin(12, 6);
		Style.MenuRowPadding = FMargin(12, 6);
		Box->SetWidgetStyle(Style);
		FTableRowStyle ItemStyle = Box->GetItemStyle();
		const FLinearColor RowColor(0.02f, 0.03f, 0.035f, 1.f), HoverColor(0.20f, 0.24f, 0.25f, 1.f), PickedColor(0.32f, 0.36f, 0.34f, 1.f);
		for (FSlateBrush* Brush : { &ItemStyle.EvenRowBackgroundBrush, &ItemStyle.OddRowBackgroundBrush })
			*Brush = FSlateColorBrush(RowColor);
		for (FSlateBrush* Brush : { &ItemStyle.EvenRowBackgroundHoveredBrush, &ItemStyle.OddRowBackgroundHoveredBrush, &ItemStyle.InactiveHoveredBrush, &ItemStyle.ActiveHoveredBrush })
			*Brush = FSlateColorBrush(HoverColor);
		for (FSlateBrush* Brush : { &ItemStyle.ActiveBrush, &ItemStyle.InactiveBrush, &ItemStyle.SelectorFocusedBrush })
			*Brush = FSlateColorBrush(PickedColor);
		ItemStyle.TextColor = ItemStyle.SelectedTextColor = FLinearColor(0.92f, 0.92f, 0.87f);
		Box->SetItemStyle(ItemStyle);
		Box->SetMaxListHeight(360);
		Box->OnGenerateWidgetEvent.BindDynamic(this, &ThisClass::MakeDropdownItem);
		for (const FString& Option : Options) Box->AddOption(Option);

		auto* BoxSize = WidgetTree->ConstructWidget<USizeBox>();
		BoxSize->SetWidthOverride(240); BoxSize->SetContent(Box);
		Row->AddChildToHorizontalBox(BoxSize);
		Rows->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 6));
		return Box;
	};
	const FString WindowModes[] = { TEXT("전체화면"), TEXT("창 전체화면"), TEXT("창 모드") };
	WindowModeBox = AddDropdown(NSLOCTEXT("Title", "WindowMode", "화면 모드"), WindowModes);
	WindowModeBox->OnSelectionChanged.AddDynamic(this, &ThisClass::HandleWindowModeSelected);
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
	TArray<FString> ResolutionNames;
	for (const FIntPoint& Size : Resolutions) ResolutionNames.Add(FString::Printf(TEXT("%d × %d"), Size.X, Size.Y));
	ResolutionBox = AddDropdown(NSLOCTEXT("Title", "Resolution", "해상도"), ResolutionNames);
	ResolutionBox->OnSelectionChanged.AddDynamic(this, &ThisClass::HandleResolutionSelected);
	// 모니터 주사율보다 높은 선택지는 빼고, 주사율 자체(75Hz 등 목록에 없는 값 포함)는 마지막에 둡니다.
	const int32 MaxRefresh = GetMaxMonitorRefreshRate();
	TArray<FString> FrameRateNames;
	for (const int32 Limit : FrameRateOptions)
		if (Limit < MaxRefresh) FrameRateNames.Add(FString::Printf(TEXT("%d FPS"), Limit));
	FrameRateNames.Add(FString::Printf(TEXT("%d FPS"), MaxRefresh));
	FrameRateBox = AddDropdown(NSLOCTEXT("Title", "FrameRate", "프레임 제한"), FrameRateNames);
	FrameRateBox->OnSelectionChanged.AddDynamic(this, &ThisClass::HandleFrameRateSelected);
	const FString Qualities[] = { TEXT("낮음"), TEXT("중간"), TEXT("높음"), TEXT("최고") };
	QualityBox = AddDropdown(NSLOCTEXT("Title", "Quality", "그래픽 품질"), Qualities);
	QualityBox->OnSelectionChanged.AddDynamic(this, &ThisClass::HandleQualitySelected);
	const FString VSyncModes[] = { TEXT("꺼짐"), TEXT("켜짐") };
	VSyncBox = AddDropdown(NSLOCTEXT("Title", "VSync", "수직 동기화"), VSyncModes);
	VSyncBox->OnSelectionChanged.AddDynamic(this, &ThisClass::HandleVSyncSelected);

	if (!bPopup)
	{
		WidgetTree->RootWidget = Rows;
		return Super::RebuildWidget();
	}

	// 게임 위에 띄울 때는 화면을 어둡게 덮고 가운데에 제목·설정·닫기 버튼이 있는 판을 둡니다.
	auto* Dim = WidgetTree->ConstructWidget<UBorder>();
	Dim->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.55f));
	Dim->SetHorizontalAlignment(HAlign_Center);
	Dim->SetVerticalAlignment(VAlign_Center);
	auto* Frame = WidgetTree->ConstructWidget<UBorder>();
	Frame->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.008f, 0.012f, 0.015f, 0.94f), 2.f, FLinearColor(0.58f, 0.61f, 0.55f, 0.45f), 1.f));
	Frame->SetPadding(FMargin(36, 28));
	Dim->SetContent(Frame);
	auto* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Frame->SetContent(Column);
	auto* Heading = WidgetTree->ConstructWidget<UTextBlock>();
	Heading->SetText(NSLOCTEXT("Title", "SettingsHeading", "설정"));
	Heading->SetFont(SilentFog::Font(24));
	Heading->SetColorAndOpacity(SilentFog::Ivory);
	Column->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0, 0, 0, 16));
	Column->AddChildToVerticalBox(Rows);
	auto* Close = WidgetTree->ConstructWidget<UButton>();
	FButtonStyle CloseStyle = Close->GetStyle();
	CloseStyle.Normal = FSlateRoundedBoxBrush(FLinearColor::Transparent, 0.f, FLinearColor(0.58f, 0.61f, 0.55f, 0.45f), 1.f);
	CloseStyle.Hovered = FSlateRoundedBoxBrush(FLinearColor(0.86f, 0.85f, 0.78f, 0.10f), 0.f, FLinearColor(0.58f, 0.61f, 0.55f, 0.6f), 1.f);
	CloseStyle.Pressed = FSlateRoundedBoxBrush(FLinearColor(0.86f, 0.85f, 0.78f, 0.18f), 0.f, FLinearColor(0.58f, 0.61f, 0.55f, 0.6f), 1.f);
	Close->SetStyle(CloseStyle);
	auto* CloseLabel = WidgetTree->ConstructWidget<UTextBlock>();
	CloseLabel->SetText(NSLOCTEXT("Title", "SettingsClose", "닫기"));
	CloseLabel->SetFont(SilentFog::Font(17));
	CloseLabel->SetColorAndOpacity(SilentFog::Ivory);
	Close->SetContent(CloseLabel);
	if (auto* LabelSlot = Cast<UButtonSlot>(CloseLabel->Slot)) LabelSlot->SetPadding(FMargin(28, 8));
	Close->OnClicked.AddDynamic(this, &ThisClass::HandleClose);
	auto* CloseSlot = Column->AddChildToVerticalBox(Close);
	CloseSlot->SetHorizontalAlignment(HAlign_Right);
	CloseSlot->SetPadding(FMargin(0, 20, 0, 0));
	WidgetTree->RootWidget = Dim;
	return Super::RebuildWidget();
}

void UGameSettingsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(bPopup);
	RefreshSettings();
}

FReply UGameSettingsWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (bPopup && (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Tab))
	{
		HandleClose();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

UWidget* UGameSettingsWidget::MakeDropdownItem(FString Item)
{
	auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
	Label->SetText(FText::FromString(Item));
	Label->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 17));
	Label->SetColorAndOpacity(FLinearColor(0.92f, 0.92f, 0.87f));
	return Label;
}

void UGameSettingsWidget::HandleClose()
{
	OnCloseRequested.Broadcast();
}

void UGameSettingsWidget::HandleQualitySelected(FString Item, ESelectInfo::Type SelectionType)
{
	// 화면을 갱신하느라 코드에서 고른 항목은 무시합니다.
	if (SelectionType == ESelectInfo::Direct) return;
	const int32 Index = QualityBox->GetSelectedIndex();
	auto* Settings = UGameUserSettings::GetGameUserSettings();
	if (!Settings || Index < 0 || Index > 3) return;
	Settings->SetOverallScalabilityLevel(Index);
	Settings->ApplyNonResolutionSettings(); Settings->SaveSettings();
	RefreshSettings();
}

void UGameSettingsWidget::HandleVSyncSelected(FString Item, ESelectInfo::Type SelectionType)
{
	if (SelectionType == ESelectInfo::Direct) return;
	if (auto* Settings = UGameUserSettings::GetGameUserSettings())
	{
		Settings->SetVSyncEnabled(VSyncBox->GetSelectedIndex() == 1);
		Settings->ApplyNonResolutionSettings(); Settings->SaveSettings();
	}
	RefreshSettings();
}

void UGameSettingsWidget::HandleFrameRateSelected(FString Item, ESelectInfo::Type SelectionType)
{
	if (SelectionType == ESelectInfo::Direct) return;
	auto* Settings = UGameUserSettings::GetGameUserSettings();
	if (!Settings) return;
	// 항목 글자("60 FPS")에서 숫자를 읽습니다.
	Settings->SetFrameRateLimit(float(FCString::Atoi(*Item)));
	Settings->ApplyNonResolutionSettings(); Settings->SaveSettings();
	RefreshSettings();
}

void UGameSettingsWidget::HandleWindowModeSelected(FString Item, ESelectInfo::Type SelectionType)
{
	if (SelectionType == ESelectInfo::Direct) return;
	if (auto* Settings = UGameUserSettings::GetGameUserSettings())
	{
		// 목록 순서가 EWindowMode 값 순서와 같습니다.
		Settings->SetFullscreenMode(EWindowMode::ConvertIntToWindowMode(WindowModeBox->GetSelectedIndex()));
		ApplyScreenSettings();
	}
}

void UGameSettingsWidget::HandleResolutionSelected(FString Item, ESelectInfo::Type SelectionType)
{
	if (SelectionType == ESelectInfo::Direct) return;
	auto* Settings = UGameUserSettings::GetGameUserSettings();
	const int32 Index = ResolutionBox->GetSelectedIndex();
	if (!Settings || !Resolutions.IsValidIndex(Index)) return;
	Settings->SetScreenResolution(Resolutions[Index]);
	// 직접 고른 뒤로는 시작할 때 가장 큰 해상도로 바꾸지 않습니다.
	GConfig->SetBool(ScreenSettingsSection, ResolutionChosenKey, true, GGameUserSettingsIni);
	ApplyScreenSettings();
}

void UGameSettingsWidget::ApplyScreenSettings()
{
	if (auto* Settings = UGameUserSettings::GetGameUserSettings())
	{
		Settings->ApplyResolutionSettings(false); Settings->SaveSettings();
	}
	RefreshSettings();
}

void UGameSettingsWidget::RefreshSettings()
{
	auto* Settings = UGameUserSettings::GetGameUserSettings();
	if (!Settings || !WindowModeBox) return;
	const EWindowMode::Type Mode = Settings->GetFullscreenMode();
	WindowModeBox->SetSelectedIndex(FMath::Clamp<int32>(Mode, 0, 2));
	// 창 전체화면은 항상 모니터 해상도를 쓰므로 해상도를 고를 수 없습니다.
	const bool bDesktopSize = Mode == EWindowMode::WindowedFullscreen;
	const FIntPoint Size = bDesktopSize ? Settings->GetDesktopResolution() : Settings->GetScreenResolution();
	const int32 SizeIndex = Resolutions.IndexOfByKey(Size);
	// 목록에 없는 크기(직접 늘린 창 등)는 목록 맨 아래에 따로 보여 줍니다.
	const FString SizeText = FString::Printf(TEXT("%d × %d"), Size.X, Size.Y);
	if (SizeIndex == INDEX_NONE && ResolutionBox->FindOptionIndex(SizeText) == INDEX_NONE) ResolutionBox->AddOption(SizeText);
	ResolutionBox->SetSelectedOption(SizeText);
	ResolutionBox->SetIsEnabled(!bDesktopSize);
	// 목록에 없는 값(설정 파일을 직접 고친 경우 등)은 목록 맨 아래에 따로 보여 줍니다.
	const int32 Limit = FMath::RoundToInt(Settings->GetFrameRateLimit());
	const FString LimitText = Limit > 0 ? FString::Printf(TEXT("%d FPS"), Limit) : FString(TEXT("무제한"));
	if (FrameRateBox->FindOptionIndex(LimitText) == INDEX_NONE) FrameRateBox->AddOption(LimitText);
	FrameRateBox->SetSelectedOption(LimitText);
	// 그래픽 항목을 따로 바꿔 네 단계 중 어디에도 맞지 않으면 목록 맨 아래에 따로 보여 줍니다.
	const int32 Quality = Settings->GetOverallScalabilityLevel();
	if (Quality >= 0 && Quality < 4) QualityBox->SetSelectedIndex(Quality);
	else
	{
		const FString Custom = TEXT("사용자 지정");
		if (QualityBox->FindOptionIndex(Custom) == INDEX_NONE) QualityBox->AddOption(Custom);
		QualityBox->SetSelectedOption(Custom);
	}
	VSyncBox->SetSelectedIndex(Settings->IsVSyncEnabled() ? 1 : 0);
}
