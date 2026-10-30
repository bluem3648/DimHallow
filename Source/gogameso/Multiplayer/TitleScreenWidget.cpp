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
#include "Components/SizeBox.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Engine/Texture2D.h"
#include "GameFramework/GameUserSettings.h"
#include "Styling/CoreStyle.h"
#include "Misc/Paths.h"
#include "Fonts/CompositeFont.h"
#include "Kismet/KismetSystemLibrary.h"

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
	auto AddSetting = [this](UTextBlock*& Label)
	{
		auto* Button = WidgetTree->ConstructWidget<UButton>();
		Button->SetBackgroundColor(FLinearColor(0.02f, 0.03f, 0.035f, 0.8f));
		Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 16));
		Button->SetContent(Label); SettingsPanel->AddChildToVerticalBox(Button)->SetPadding(FMargin(0, 4));
		return Button;
	};
	UTextBlock* Quality = nullptr; UTextBlock* VSync = nullptr;
	AddSetting(Quality)->OnClicked.AddDynamic(this, &ThisClass::HandleQuality);
	AddSetting(VSync)->OnClicked.AddDynamic(this, &ThisClass::HandleVSync);
	QualityLabel = Quality; VSyncLabel = VSync;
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

void UTitleScreenWidget::HandleQuality()
{
	if (auto* Settings = UGameUserSettings::GetGameUserSettings())
	{
		Settings->SetOverallScalabilityLevel((Settings->GetOverallScalabilityLevel() + 1) % 4);
		Settings->ApplyNonResolutionSettings(); Settings->SaveSettings();
	}
	RefreshSettings();
}

void UTitleScreenWidget::HandleVSync()
{
	if (auto* Settings = UGameUserSettings::GetGameUserSettings())
	{
		Settings->SetVSyncEnabled(!Settings->IsVSyncEnabled());
		Settings->ApplyNonResolutionSettings(); Settings->SaveSettings();
	}
	RefreshSettings();
}

void UTitleScreenWidget::RefreshSettings()
{
	if (auto* Settings = UGameUserSettings::GetGameUserSettings())
	{
		const TCHAR* Names[] = { TEXT("낮음"), TEXT("중간"), TEXT("높음"), TEXT("최고") };
		const int32 Quality = Settings->GetOverallScalabilityLevel();
		QualityLabel->SetText(FText::FromString(FString::Printf(TEXT("그래픽 품질 · %s"), Quality >= 0 && Quality < 4 ? Names[Quality] : TEXT("사용자 지정"))));
		VSyncLabel->SetText(FText::FromString(Settings->IsVSyncEnabled() ? TEXT("수직 동기화 · 켜짐") : TEXT("수직 동기화 · 꺼짐")));
	}
}
