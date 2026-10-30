#include "Multiplayer/TitleScreenWidget.h"
#include "Multiplayer/TitlePlayerController.h"
#include "Multiplayer/GameSettingsWidget.h"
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
#include "Misc/Paths.h"
#include "Fonts/CompositeFont.h"
#include "Kismet/KismetSystemLibrary.h"
#include "gogameso.h"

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
	// 제목은 로고 이미지로 보여 줍니다. 이미지가 없으면 글자로 대신합니다.
	if (UTexture2D* Logo = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/SilentFog/T_TitleLogo.T_TitleLogo")))
	{
		auto* LogoImage = WidgetTree->ConstructWidget<UImage>();
		LogoImage->SetBrushFromTexture(Logo, true);
		// 크기 상자로 감싸야 화면에서 정한 크기 그대로 그려집니다.
		auto* LogoSize = WidgetTree->ConstructWidget<USizeBox>();
		LogoSize->SetWidthOverride(LogoWidth);
		LogoSize->SetHeightOverride(LogoWidth * Logo->GetSizeY() / FMath::Max(Logo->GetSizeX(), 1));
		LogoSize->SetContent(LogoImage);
		auto* LogoSlot = Content->AddChildToVerticalBox(LogoSize);
		LogoSlot->SetHorizontalAlignment(HAlign_Left);
		LogoSlot->SetPadding(FMargin(0, 0, 0, 40));
	}
	else
	{
		AddText(GameTitle, 76, FLinearColor(0.90f, 0.88f, 0.82f), 64);
	}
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
	if (!SettingsPopup)
	{
		SettingsPopup = CreateWidget<UGameSettingsWidget>(GetOwningPlayer(), UGameSettingsWidget::StaticClass());
		if (!SettingsPopup) return;
		SettingsPopup->bPopup = true;
		SettingsPopup->OnCloseRequested.AddUObject(this, &ThisClass::CloseSettings);
	}
	if (!SettingsPopup->IsInViewport()) SettingsPopup->AddToPlayerScreen(200);
	SettingsPopup->RefreshSettings();
	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(SettingsPopup->TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
	}
}

void UTitleScreenWidget::CloseSettings()
{
	if (!SettingsPopup || !SettingsPopup->IsInViewport()) return;
	SettingsPopup->RemoveFromParent();
	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeUIOnly Mode;
		if (StartButton) Mode.SetWidgetToFocus(StartButton->TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
	}
}

void UTitleScreenWidget::NativeDestruct()
{
	// 맵을 떠날 때 설정 창이 남지 않게 합니다.
	if (SettingsPopup) SettingsPopup->RemoveFromParent();
	Super::NativeDestruct();
}
