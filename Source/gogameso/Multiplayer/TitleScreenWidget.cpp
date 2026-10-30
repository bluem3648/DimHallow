#include "Multiplayer/TitleScreenWidget.h"
#include "Multiplayer/TitlePlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ComboBoxString.h"
#include "Components/SizeBox.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Engine/Texture2D.h"
#include "GameFramework/GameUserSettings.h"
#include "Styling/CoreStyle.h"
#include "Misc/Paths.h"
#include "Fonts/CompositeFont.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Algo/MaxElement.h"
#include "Misc/ConfigCacheIni.h"
#include "gogameso.h"

namespace
{
	/** Section in GameUserSettings.ini for our own screen settings */
	const TCHAR* ScreenSettingsSection = TEXT("/Script/gogameso.TitleScreenWidget");

	/** Set once the player has picked a resolution themselves */
	const TCHAR* ResolutionChosenKey = TEXT("bResolutionChosen");
}

void UTitleScreenWidget::ApplyStartupScreenSettings()
{
	// 에디터 안(PIE)에서는 에디터 창 크기를 건드리지 않습니다.
	static bool bApplied = false;
	auto* Settings = UGameUserSettings::GetGameUserSettings();
	if (GIsEditor || bApplied || !Settings)
	{
		UE_LOG(Loggogameso, Log, TEXT("[Title] Startup screen settings skipped (editor: %d, applied: %d)"), GIsEditor, bApplied);
		return;
	}
	bApplied = true;

	bool bChosen = false;
	GConfig->GetBool(ScreenSettingsSection, ResolutionChosenKey, bChosen, GGameUserSettingsIni);
	TArray<FIntPoint> Resolutions;
	if (!bChosen && UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions) && !Resolutions.IsEmpty())
	{
		Settings->SetScreenResolution(*Algo::MaxElementBy(Resolutions, [](const FIntPoint& Size) { return int64(Size.X) * Size.Y; }));
	}
	// 명령줄의 창 크기(-ResX 등)보다 저장된 설정을 우선합니다.
	Settings->ApplyResolutionSettings(false); Settings->SaveSettings();
	UE_LOG(Loggogameso, Log, TEXT("[Title] Startup screen %dx%d mode %d (picked by player: %d)"),
		Settings->GetScreenResolution().X, Settings->GetScreenResolution().Y, static_cast<int32>(Settings->GetFullscreenMode()), bChosen);
}

TSharedRef<SWidget> UTitleScreenWidget::RebuildWidget()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;
	if (bUseForestBackdrop)
	{
		auto* Backdrop = WidgetTree->ConstructWidget<UImage>();
		Backdrop->SetBrushFromTexture(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/SilentFog/T_TitleForest.T_TitleForest")), true);
		auto* Fit = WidgetTree->ConstructWidget<UScaleBox>();
		Fit->SetStretch(EStretch::ScaleToFill); Fit->SetClipping(EWidgetClipping::ClipToBounds); Fit->SetContent(Backdrop);
		auto* BackdropSlot = Root->AddChildToCanvas(Fit);
		BackdropSlot->SetAnchors(FAnchors(0, 0, 1, 1)); BackdropSlot->SetOffsets(FMargin(0));
	}
	UBorder* Background = WidgetTree->ConstructWidget<UBorder>();
	Background->SetBrushColor(FLinearColor(0.008f, 0.012f, 0.015f, 0.08f));
	auto* BackgroundSlot = Root->AddChildToCanvas(Background);
	BackgroundSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	BackgroundSlot->SetOffsets(FMargin(0));

	// A thin ivory accent follows the Silent Fog palette.
	UBorder* Accent = WidgetTree->ConstructWidget<UBorder>();
	Accent->SetBrushColor(FLinearColor(0.90f, 0.88f, 0.82f));
	auto* AccentSlot = Root->AddChildToCanvas(Accent);
	AccentSlot->SetAnchors(FAnchors(0.08f, 0.25f));
	AccentSlot->SetSize(FVector2D(44, 1));

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
	auto* ContentSlot = Root->AddChildToCanvas(Content);
	ContentSlot->SetAnchors(FAnchors(0.08f, 0.30f));
	ContentSlot->SetAutoSize(true);
	auto AddText = [this, Content](const FText& Text, int32 Size, FLinearColor Color, float Bottom)
	{
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(Text);
		TSharedPtr<const FCompositeFont> Typeface = MakeShared<FCompositeFont>(FName(TEXT("Regular")),
			FPaths::ProjectContentDir() / TEXT("UI/Fonts/CormorantGaramond.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		FSlateFontInfo Font(Typeface, Size);
		Label->SetFont(Font);
		Label->SetColorAndOpacity(Color);
		Content->AddChildToVerticalBox(Label)->SetPadding(FMargin(0, 0, 0, Bottom));
	};
	AddText(GameTitle, 76, FLinearColor(0.90f, 0.88f, 0.82f), 64);
	auto AddButton = [this, Content](const FText& Text)
	{
		auto* Button = WidgetTree->ConstructWidget<UButton>();
		FButtonStyle Style = Button->GetStyle();
		Style.Normal.DrawAs = ESlateBrushDrawType::Image;
		Style.Normal.TintColor = FLinearColor::Transparent;
		Style.Hovered = Style.Normal; Style.Hovered.TintColor = FLinearColor(0.90f, 0.88f, 0.82f, 0.12f);
		Style.Pressed = Style.Normal; Style.Pressed.TintColor = FLinearColor(0.90f, 0.88f, 0.82f, 0.22f);
		Button->SetStyle(Style);
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(Text);
		FSlateFontInfo Font = Label->GetFont(); Font.Size = 20; Label->SetFont(Font);
		Label->SetColorAndOpacity(FLinearColor(0.92f, 0.92f, 0.87f));
		Button->SetContent(Label);
		if (auto* ButtonSlot = Cast<UButtonSlot>(Label->Slot))
		{
			ButtonSlot->SetHorizontalAlignment(HAlign_Left);
			ButtonSlot->SetPadding(FMargin(16, 0));
		}
		auto* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(300); Size->SetHeightOverride(54); Size->SetContent(Button);
		auto* Slot = Content->AddChildToVerticalBox(Size);
		Slot->SetHorizontalAlignment(HAlign_Left); Slot->SetPadding(FMargin(0, 0, 0, 12));
		return Button;
	};
	StartButton = AddButton(NSLOCTEXT("Title", "Start", "시작하기"));
	StartButton->OnClicked.AddDynamic(this, &ThisClass::HandleStart);
	AddButton(NSLOCTEXT("Title", "Settings", "설정"))->OnClicked.AddDynamic(this, &ThisClass::HandleSettings);
	UButton* Quit = AddButton(NSLOCTEXT("Title", "Quit", "종료"));
	Quit->OnClicked.AddDynamic(this, &ThisClass::HandleQuit);
	SettingsPanel = WidgetTree->ConstructWidget<UVerticalBox>();
	Content->AddChildToVerticalBox(SettingsPanel);
	// 설정은 모두 누르면 아래로 목록이 펼쳐지는 드롭다운입니다. 숲 배경 위에서도 읽히도록 어두운 바탕에 큰 글씨를 씁니다.
	auto AddDropdown = [this](const FText& Name, TArrayView<const FString> Options)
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
		SettingsPanel->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 6));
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
	const FString Qualities[] = { TEXT("낮음"), TEXT("중간"), TEXT("높음"), TEXT("최고") };
	QualityBox = AddDropdown(NSLOCTEXT("Title", "Quality", "그래픽 품질"), Qualities);
	QualityBox->OnSelectionChanged.AddDynamic(this, &ThisClass::HandleQualitySelected);
	const FString VSyncModes[] = { TEXT("꺼짐"), TEXT("켜짐") };
	VSyncBox = AddDropdown(NSLOCTEXT("Title", "VSync", "수직 동기화"), VSyncModes);
	VSyncBox->OnSelectionChanged.AddDynamic(this, &ThisClass::HandleVSyncSelected);
	SettingsPanel->SetVisibility(ESlateVisibility::Collapsed); RefreshSettings();
	auto* Footer = WidgetTree->ConstructWidget<UTextBlock>();
	Footer->SetText(NSLOCTEXT("Title", "ForestFooter", "함께 숲으로. 최대 4인 협동"));
	FSlateFontInfo FooterFont = Footer->GetFont(); FooterFont.Size = 14; Footer->SetFont(FooterFont);
	Footer->SetColorAndOpacity(FLinearColor(0.35f, 0.42f, 0.44f));
	auto* FooterSlot = Root->AddChildToCanvas(Footer);
	FooterSlot->SetAnchors(FAnchors(0.08f, 0.92f)); FooterSlot->SetAutoSize(true);
	return Super::RebuildWidget();
}

void UTitleScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (StartButton) StartButton->SetKeyboardFocus();
}

void UTitleScreenWidget::HandleStart()
{
	if (auto* PC = Cast<ATitlePlayerController>(GetOwningPlayer())) PC->OpenLobby();
}

void UTitleScreenWidget::HandleQuit()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UTitleScreenWidget::HandleSettings()
{
	SettingsPanel->SetVisibility(SettingsPanel->GetVisibility() == ESlateVisibility::Collapsed ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	RefreshSettings();
}

UWidget* UTitleScreenWidget::MakeDropdownItem(FString Item)
{
	auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
	Label->SetText(FText::FromString(Item));
	Label->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 17));
	Label->SetColorAndOpacity(FLinearColor(0.92f, 0.92f, 0.87f));
	return Label;
}

void UTitleScreenWidget::HandleQualitySelected(FString Item, ESelectInfo::Type SelectionType)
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

void UTitleScreenWidget::HandleVSyncSelected(FString Item, ESelectInfo::Type SelectionType)
{
	if (SelectionType == ESelectInfo::Direct) return;
	if (auto* Settings = UGameUserSettings::GetGameUserSettings())
	{
		Settings->SetVSyncEnabled(VSyncBox->GetSelectedIndex() == 1);
		Settings->ApplyNonResolutionSettings(); Settings->SaveSettings();
	}
	RefreshSettings();
}

void UTitleScreenWidget::HandleWindowModeSelected(FString Item, ESelectInfo::Type SelectionType)
{
	if (SelectionType == ESelectInfo::Direct) return;
	if (auto* Settings = UGameUserSettings::GetGameUserSettings())
	{
		// 목록 순서가 EWindowMode 값 순서와 같습니다.
		Settings->SetFullscreenMode(EWindowMode::ConvertIntToWindowMode(WindowModeBox->GetSelectedIndex()));
		ApplyScreenSettings();
	}
}

void UTitleScreenWidget::HandleResolutionSelected(FString Item, ESelectInfo::Type SelectionType)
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

void UTitleScreenWidget::ApplyScreenSettings()
{
	if (auto* Settings = UGameUserSettings::GetGameUserSettings())
	{
		Settings->ApplyResolutionSettings(false); Settings->SaveSettings();
	}
	RefreshSettings();
}

void UTitleScreenWidget::RefreshSettings()
{
	if (auto* Settings = UGameUserSettings::GetGameUserSettings())
	{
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
}
