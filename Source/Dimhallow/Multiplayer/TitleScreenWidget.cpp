#include "Multiplayer/TitleScreenWidget.h"
#include "Multiplayer/TitlePlayerController.h"
#include "Multiplayer/GameSettingsWidget.h"
#include "Multiplayer/JoinGameWidget.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "SilentFogStyle.h"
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
#include "Components/SizeBox.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Engine/Texture2D.h"
#include "Misc/Paths.h"
#include "Fonts/CompositeFont.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Dimhallow.h"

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
	MenuButtons.Reset(); MenuArrows.Reset(); MenuLabels.Reset(); MenuHighlight.Reset();
	auto AddButton = [this, Content](const FText& Text)
	{
		auto* Button = WidgetTree->ConstructWidget<UButton>();
		// 마우스를 올려도 네모 배경이 생기지 않게 모든 상태를 투명하게 둡니다. 강조는 화살표가 맡습니다.
		FButtonStyle Style = Button->GetStyle();
		Style.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
		Style.Hovered = Style.Normal; Style.Pressed = Style.Normal; Style.Disabled = Style.Normal;
		Style.NormalPadding = FMargin(0); Style.PressedPadding = FMargin(0);
		SilentFog::ApplyButtonSounds(Style);
		Button->SetStyle(Style);

		// 화살표 자리: 너비가 0에서 늘어나며 글자를 오른쪽으로 밀어내고, 화살표 자체는 NativePaint에서 그립니다.
		auto* Arrow = WidgetTree->ConstructWidget<USizeBox>();
		Arrow->SetWidthOverride(0);

		auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(Text);
		Label->SetFont(SilentFog::Font(20));
		Label->SetColorAndOpacity(FLinearColor(0.92f, 0.92f, 0.87f, 0.72f));

		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Row->AddChildToHorizontalBox(Arrow)->SetVerticalAlignment(VAlign_Center);
		Row->AddChildToHorizontalBox(Label)->SetVerticalAlignment(VAlign_Center);
		Button->SetContent(Row);
		if (auto* ButtonSlot = Cast<UButtonSlot>(Row->Slot))
		{
			ButtonSlot->SetHorizontalAlignment(HAlign_Left);
			ButtonSlot->SetPadding(FMargin(16, 0));
		}
		MenuButtons.Add(Button); MenuArrows.Add(Arrow); MenuLabels.Add(Label); MenuHighlight.Add(0.f);
		auto* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(300); Size->SetHeightOverride(54); Size->SetContent(Button);
		auto* Slot = Content->AddChildToVerticalBox(Size);
		Slot->SetHorizontalAlignment(HAlign_Left); Slot->SetPadding(FMargin(0, 0, 0, 12));
		return Button;
	};
	StartButton = AddButton(NSLOCTEXT("Title", "Start", "게임 참가하기"));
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
	// 방을 나왔거나 접속에 실패해 타이틀로 돌아왔으면 이유가 보이도록 참가 창을 바로 엽니다.
	if (UMultiplayerSessionSubsystem* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>())
		if (Sessions->ConsumeReturnNotice()) HandleStart();
}

void UTitleScreenWidget::FocusPrimary()
{
	if (StartButton) StartButton->SetKeyboardFocus();
}

void UTitleScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// 마우스가 올라간 버튼을 강조하고, 없으면 키보드로 선택된 버튼을 강조합니다.
	int32 Target = MenuButtons.IndexOfByPredicate([](const UButton* B) { return B && B->IsHovered(); });
	if (Target == INDEX_NONE)
	{
		Target = MenuButtons.IndexOfByPredicate([](const UButton* B) { return B && B->HasKeyboardFocus(); });
	}
	for (int32 i = 0; i < MenuButtons.Num(); ++i)
	{
		const float Goal = i == Target ? 1.f : 0.f;
		const float Prev = MenuHighlight[i];
		const float Next = FMath::FInterpTo(Prev, Goal, InDeltaTime, ArrowAnimSpeed);
		MenuHighlight[i] = FMath::Abs(Next - Goal) < 0.002f ? Goal : Next;
		if (MenuHighlight[i] == Prev) continue;
		const float A = MenuHighlight[i];
		MenuArrows[i]->SetWidthOverride(ArrowWidth * A);
		MenuLabels[i]->SetColorAndOpacity(FLinearColor(0.92f, 0.92f, 0.87f, FMath::Lerp(0.72f, 1.f, A)));
	}
}

int32 UTitleScreenWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	for (int32 i = 0; i < MenuArrows.Num(); ++i)
	{
		const float A = MenuHighlight.IsValidIndex(i) ? MenuHighlight[i] : 0.f;
		if (A <= 0.01f || !MenuArrows[i]) continue;
		const FGeometry& ArrowGeo = MenuArrows[i]->GetCachedGeometry();
		const FVector2D Origin = AllottedGeometry.AbsoluteToLocal(ArrowGeo.GetAbsolutePosition())
			+ FVector2D(0, (ArrowGeo.GetLocalSize().Y - 14 * ArrowScale) * 0.5);
		FLinearColor Color = ArrowColor * InWidgetStyle.GetColorAndOpacityTint(); Color.A *= A;
		SilentFog::DrawScratchArrow(OutDrawElements, Layer + 1, AllottedGeometry, Origin, ArrowScale, Color, A);
	}
	return Layer + 1;
}

void UTitleScreenWidget::HandleStart()
{
	if (!JoinPopup)
	{
		JoinPopup = CreateWidget<UJoinGameWidget>(GetOwningPlayer(), UJoinGameWidget::StaticClass());
		if (!JoinPopup) return;
		JoinPopup->OnCloseRequested.AddUObject(this, &ThisClass::CloseJoinGame);
	}
	if (!JoinPopup->IsInViewport()) JoinPopup->AddToPlayerScreen(200);
	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(JoinPopup->TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
	}
}

void UTitleScreenWidget::CloseJoinGame()
{
	if (!JoinPopup || !JoinPopup->IsInViewport()) return;
	JoinPopup->RemoveFromParent();
	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeUIOnly Mode;
		if (StartButton) Mode.SetWidgetToFocus(StartButton->TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
	}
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
	if (JoinPopup) JoinPopup->RemoveFromParent();
	Super::NativeDestruct();
}
