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
#include "Components/Slider.h"
#include "Components/ProgressBar.h"
#include "Components/Image.h"
#include "Interfaces/VoiceCapture.h"
#include "VoiceModule.h"
#include "Net/VoiceConfig.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "Components/EditableText.h"
#include "Components/InputKeySelector.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Engine/GameInstance.h"
#include "Multiplayer/PlayerOptions.h"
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
	/**
	 *  What a key already does in the game, or empty when it is free.
	 *  Checks the keys bound in code and the input mapping assets the game controllers use
	 */
	FString FindGameKeyUse(const FKey& Key)
	{
		// 캐릭터와 컨트롤러 코드에서 직접 연결한 키입니다.
		static const TPair<FKey, const TCHAR*> CodeKeys[] = {
			{ EKeys::SpaceBar, TEXT("점프") },
			{ EKeys::E, TEXT("상호작용") },
			{ EKeys::One, TEXT("아이템 슬롯 1") },
			{ EKeys::Two, TEXT("아이템 슬롯 2") },
			{ EKeys::MouseScrollUp, TEXT("아이템 전환") },
			{ EKeys::MouseScrollDown, TEXT("아이템 전환") },
			{ EKeys::G, TEXT("아이템 버리기") },
			{ EKeys::LeftMouseButton, TEXT("아이템 사용") },
			{ EKeys::R, TEXT("재장전") },
			{ EKeys::Tab, TEXT("메뉴") },
			{ EKeys::Escape, TEXT("메뉴 닫기") },
		};
		for (const auto& Pair : CodeKeys)
			if (Pair.Key == Key) return Pair.Value;

		// 입력 매핑 에셋의 키는 액션 이름으로 용도를 찾습니다.
		static const TPair<FName, const TCHAR*> ActionUses[] = {
			{ TEXT("IA_Move"), TEXT("이동") },
			{ TEXT("IA_Look"), TEXT("시점 회전") },
			{ TEXT("IA_MouseLook"), TEXT("시점 회전") },
			{ TEXT("IA_Jump"), TEXT("점프") },
			{ TEXT("IA_Sprint"), TEXT("달리기") },
			{ TEXT("IA_Flashlight"), TEXT("손전등") },
		};
		static const TCHAR* Contexts[] = {
			TEXT("/Game/Input/IMC_Default.IMC_Default"),
			TEXT("/Game/Input/IMC_MouseLook.IMC_MouseLook"),
			TEXT("/Game/Variant_Horror/Input/IMC_Horror.IMC_Horror"),
		};
		for (const TCHAR* Path : Contexts)
		{
			const UInputMappingContext* Context = LoadObject<UInputMappingContext>(nullptr, Path);
			if (!Context) continue;
			for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
			{
				if (Mapping.Key != Key || !Mapping.Action) continue;
				const FName ActionName = Mapping.Action->GetFName();
				for (const auto& Use : ActionUses)
					if (Use.Key == ActionName) return Use.Value;
				return ActionName.ToString().Replace(TEXT("IA_"), TEXT(""));
			}
		}
		return FString();
	}

	/** Section in GameUserSettings.ini for our own screen settings. Kept from when the settings lived on the title screen */
	const TCHAR* ScreenSettingsSection = TEXT("/Script/gogameso.TitleScreenWidget");

	/** Set once the player has picked a resolution themselves */
	const TCHAR* ResolutionChosenKey = TEXT("bResolutionChosen");
}

FString UGameSettingsWidget::FindKeyUse(const FKey& Key)
{
	return FindGameKeyUse(Key);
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
	// 화면 설정은 왼쪽, 소리·조작 설정은 오른쪽 열에 두어 작은 창에서도 한 화면에 들어오게 합니다.
	auto* Rows = WidgetTree->ConstructWidget<UHorizontalBox>();
	auto* ScreenColumn = WidgetTree->ConstructWidget<UVerticalBox>();
	auto* SoundColumn = WidgetTree->ConstructWidget<UVerticalBox>();
	Rows->AddChildToHorizontalBox(ScreenColumn);
	Rows->AddChildToHorizontalBox(SoundColumn)->SetPadding(FMargin(48, 0, 0, 0));

	auto AddHeading = [this](UVerticalBox* Column, const FText& Name)
	{
		auto* Heading = WidgetTree->ConstructWidget<UTextBlock>();
		Heading->SetText(Name);
		Heading->SetFont(SilentFog::Font(15));
		Heading->SetColorAndOpacity(SilentFog::Muted);
		Column->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0, Column->GetChildrenCount() > 0 ? 14 : 0, 0, 2));
	};
	// 각 행은 왼쪽에 이름을 두고 오른쪽에 드롭다운이나 막대를 둡니다.
	auto AddRow = [this](UVerticalBox* Column, const FText& Name)
	{
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(Name);
		Label->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 18));
		Label->SetColorAndOpacity(FLinearColor(0.92f, 0.92f, 0.87f));
		Label->SetShadowOffset(FVector2D(1, 1)); Label->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.9f));
		auto* LabelSize = WidgetTree->ConstructWidget<USizeBox>();
		LabelSize->SetWidthOverride(150); LabelSize->SetContent(Label);
		Row->AddChildToHorizontalBox(LabelSize)->SetVerticalAlignment(VAlign_Center);
		Column->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 6));
		return Row;
	};
	// 설정은 모두 누르면 아래로 목록이 펼쳐지는 드롭다운입니다. 숲 배경 위에서도 읽히도록 어두운 바탕에 큰 글씨를 씁니다.
	auto AddDropdown = [this, AddRow](UVerticalBox* Column, const FText& Name, TArrayView<const FString> Options)
	{
		auto* Row = AddRow(Column, Name);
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
		BoxSize->SetWidthOverride(230); BoxSize->SetContent(Box);
		Row->AddChildToHorizontalBox(BoxSize);
		return Box;
	};
	// 볼륨과 감도는 좌우로 끄는 막대이고, 막대 오른쪽에 현재 값을 보여 줍니다.
	auto MakeValueText = [this](TObjectPtr<UTextBlock>& OutValueText) -> UWidget*
	{
		OutValueText = WidgetTree->ConstructWidget<UTextBlock>();
		OutValueText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 17));
		OutValueText->SetColorAndOpacity(FLinearColor(0.92f, 0.92f, 0.87f));
		OutValueText->SetJustification(ETextJustify::Right);
		return OutValueText;
	};
	// 직접 입력할 수 있는 값은 드롭다운과 같은 테두리 칸에 둡니다. Enter를 누르거나 칸을 벗어나면 적용됩니다.
	auto MakeValueInput = [this](TObjectPtr<UEditableText>& OutValueInput) -> UWidget*
	{
		OutValueInput = WidgetTree->ConstructWidget<UEditableText>();
		FEditableTextStyle InputStyle = OutValueInput->WidgetStyle;
		InputStyle.SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 17));
		InputStyle.SetColorAndOpacity(FLinearColor(0.92f, 0.92f, 0.87f));
		OutValueInput->SetWidgetStyle(InputStyle);
		OutValueInput->SetJustification(ETextJustify::Right);
		OutValueInput->SetSelectAllTextWhenFocused(true);
		auto* Field = WidgetTree->ConstructWidget<UBorder>();
		Field->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.02f, 0.03f, 0.035f, 0.92f), 4.f, FLinearColor(0.90f, 0.88f, 0.82f, 0.35f), 1.f));
		Field->SetPadding(FMargin(6, 2));
		Field->SetContent(OutValueInput);
		return Field;
	};
	auto AddSlider = [this, AddRow](UVerticalBox* Column, const FText& Name, float Min, float Max, float Step, UWidget* ValueWidget)
	{
		auto* Row = AddRow(Column, Name);
		auto* Slider = WidgetTree->ConstructWidget<USlider>();
		Slider->SetMinValue(Min);
		Slider->SetMaxValue(Max);
		Slider->SetStepSize(Step);
		Slider->SetSliderBarColor(FLinearColor(0.90f, 0.88f, 0.82f, 0.35f));
		Slider->SetSliderHandleColor(FLinearColor(0.92f, 0.92f, 0.87f));
		Slider->OnMouseCaptureEnd.AddDynamic(this, &ThisClass::HandleSliderReleased);
		Slider->OnControllerCaptureEnd.AddDynamic(this, &ThisClass::HandleSliderReleased);
		auto* SliderSize = WidgetTree->ConstructWidget<USizeBox>();
		SliderSize->SetWidthOverride(170); SliderSize->SetContent(Slider);
		Row->AddChildToHorizontalBox(SliderSize)->SetVerticalAlignment(VAlign_Center);

		auto* ValueSize = WidgetTree->ConstructWidget<USizeBox>();
		ValueSize->SetWidthOverride(60); ValueSize->SetContent(ValueWidget);
		Row->AddChildToHorizontalBox(ValueSize)->SetVerticalAlignment(VAlign_Center);
		return Slider;
	};

	AddHeading(ScreenColumn, NSLOCTEXT("Title", "ScreenHeading", "화면"));
	const FString WindowModes[] = { TEXT("전체화면"), TEXT("창 전체화면"), TEXT("창 모드") };
	WindowModeBox = AddDropdown(ScreenColumn, NSLOCTEXT("Title", "WindowMode", "화면 모드"), WindowModes);
	WindowModeBox->OnSelectionChanged.AddDynamic(this, &ThisClass::HandleWindowModeSelected);
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
	TArray<FString> ResolutionNames;
	for (const FIntPoint& Size : Resolutions) ResolutionNames.Add(FString::Printf(TEXT("%d × %d"), Size.X, Size.Y));
	ResolutionBox = AddDropdown(ScreenColumn, NSLOCTEXT("Title", "Resolution", "해상도"), ResolutionNames);
	ResolutionBox->OnSelectionChanged.AddDynamic(this, &ThisClass::HandleResolutionSelected);
	// 모니터 주사율보다 높은 선택지는 빼고, 주사율 자체(75Hz 등 목록에 없는 값 포함)는 마지막에 둡니다.
	const int32 MaxRefresh = GetMaxMonitorRefreshRate();
	TArray<FString> FrameRateNames;
	for (const int32 Limit : FrameRateOptions)
		if (Limit < MaxRefresh) FrameRateNames.Add(FString::Printf(TEXT("%d FPS"), Limit));
	FrameRateNames.Add(FString::Printf(TEXT("%d FPS"), MaxRefresh));
	FrameRateBox = AddDropdown(ScreenColumn, NSLOCTEXT("Title", "FrameRate", "프레임 제한"), FrameRateNames);
	FrameRateBox->OnSelectionChanged.AddDynamic(this, &ThisClass::HandleFrameRateSelected);
	const FString Qualities[] = { TEXT("낮음"), TEXT("중간"), TEXT("높음"), TEXT("최고") };
	QualityBox = AddDropdown(ScreenColumn, NSLOCTEXT("Title", "Quality", "그래픽 품질"), Qualities);
	QualityBox->OnSelectionChanged.AddDynamic(this, &ThisClass::HandleQualitySelected);
	const FString VSyncModes[] = { TEXT("꺼짐"), TEXT("켜짐") };
	VSyncBox = AddDropdown(ScreenColumn, NSLOCTEXT("Title", "VSync", "수직 동기화"), VSyncModes);
	VSyncBox->OnSelectionChanged.AddDynamic(this, &ThisClass::HandleVSyncSelected);
	BrightnessSlider = AddSlider(ScreenColumn, NSLOCTEXT("Title", "Brightness", "밝기"),
		UPlayerOptions::MinBrightness, UPlayerOptions::MaxBrightness, 0.01f, MakeValueText(BrightnessText));
	BrightnessSlider->OnValueChanged.AddDynamic(this, &ThisClass::HandleBrightnessChanged);
	FieldOfViewSlider = AddSlider(ScreenColumn, NSLOCTEXT("Title", "FieldOfView", "시야각"),
		UPlayerOptions::MinFieldOfView, UPlayerOptions::MaxFieldOfView, 1.f, MakeValueText(FieldOfViewText));
	FieldOfViewSlider->OnValueChanged.AddDynamic(this, &ThisClass::HandleFieldOfViewChanged);

	// 장치 목록은 창을 열 때마다 다시 읽어 새로 연결한 장치도 보이게 합니다.
	AddHeading(SoundColumn, NSLOCTEXT("Title", "SoundHeading", "소리"));
	MicrophoneBox = AddDropdown(SoundColumn, NSLOCTEXT("Title", "Microphone", "마이크 장치"), TArrayView<const FString>());
	MicrophoneBox->OnSelectionChanged.AddDynamic(this, &ThisClass::HandleMicrophoneSelected);
	MicrophoneVolumeSlider = AddSlider(SoundColumn, NSLOCTEXT("Title", "MicrophoneVolume", "마이크 볼륨"),
		UPlayerOptions::MinMicrophoneGain, UPlayerOptions::MaxMicrophoneGain, 0.01f, MakeValueText(MicrophoneVolumeText));
	MicrophoneVolumeSlider->OnValueChanged.AddDynamic(this, &ThisClass::HandleMicrophoneVolumeChanged);
	{
		// 말해 보면 막대가 차오릅니다. 오른쪽 버튼으로 녹음해서 다시 들어 볼 수 있습니다.
		auto* Row = AddRow(SoundColumn, NSLOCTEXT("Title", "MicrophoneTest", "마이크 테스트"));
		MicrophoneTestBar = WidgetTree->ConstructWidget<UProgressBar>();
		FProgressBarStyle BarStyle;
		BarStyle.BackgroundImage = FSlateRoundedBoxBrush(FLinearColor(0.f, 0.f, 0.f, 0.45f), 4.f, FLinearColor(0.90f, 0.88f, 0.82f, 0.35f), 1.f);
		BarStyle.FillImage = FSlateRoundedBoxBrush(FLinearColor::White, 4.f);
		MicrophoneTestBar->SetWidgetStyle(BarStyle);
		MicrophoneTestBar->SetBorderPadding(FVector2D::ZeroVector);
		MicrophoneTestBar->SetFillColorAndOpacity(FLinearColor(0.92f, 0.92f, 0.87f));
		MicrophoneTestBar->SetPercent(0.f);
		auto* BarSize = WidgetTree->ConstructWidget<USizeBox>();
		BarSize->SetWidthOverride(170); BarSize->SetHeightOverride(10); BarSize->SetContent(MicrophoneTestBar);
		auto* BarSlot = Row->AddChildToHorizontalBox(BarSize);
		BarSlot->SetVerticalAlignment(VAlign_Center); BarSlot->SetPadding(FMargin(10, 0, 0, 0));

		// 녹음 버튼: 대기 중에는 원, 녹음 중에는 빨간 네모(녹음 종료), 다시 듣는 중에는 흰 네모(재생 중지)입니다.
		MicrophoneTestButton = WidgetTree->ConstructWidget<UButton>();
		FButtonStyle TestStyle = MicrophoneTestButton->GetStyle();
		auto Fill = [](const FLinearColor& Color) { return FSlateRoundedBoxBrush(Color, 4.f, FLinearColor(0.90f, 0.88f, 0.82f, 0.35f), 1.f); };
		TestStyle.SetNormal(Fill(FLinearColor(0.02f, 0.03f, 0.035f, 0.92f)));
		TestStyle.SetHovered(Fill(FLinearColor(0.08f, 0.10f, 0.11f, 0.95f)));
		TestStyle.SetPressed(Fill(FLinearColor(0.12f, 0.14f, 0.15f, 0.95f)));
		// 기본 안쪽 여백이 폭 40 버튼을 깎아 아이콘이 찌그러지므로 여백을 없앱니다.
		TestStyle.SetNormalPadding(FMargin(0)); TestStyle.SetPressedPadding(FMargin(0));
		MicrophoneTestButton->SetStyle(TestStyle);
		MicrophoneTestIcon = WidgetTree->ConstructWidget<UImage>();
		auto* IconSize = WidgetTree->ConstructWidget<USizeBox>();
		IconSize->SetWidthOverride(12); IconSize->SetHeightOverride(12); IconSize->SetContent(MicrophoneTestIcon);
		MicrophoneTestButton->SetContent(IconSize);
		if (auto* IconSlot = Cast<UButtonSlot>(IconSize->Slot))
		{
			IconSlot->SetHorizontalAlignment(HAlign_Center); IconSlot->SetVerticalAlignment(VAlign_Center); IconSlot->SetPadding(FMargin(0));
		}
		MicrophoneTestButton->OnClicked.AddDynamic(this, &ThisClass::HandleMicrophoneTestClicked);
		auto* ButtonSize = WidgetTree->ConstructWidget<USizeBox>();
		ButtonSize->SetWidthOverride(40); ButtonSize->SetHeightOverride(28); ButtonSize->SetContent(MicrophoneTestButton);
		auto* ButtonSlot = Row->AddChildToHorizontalBox(ButtonSize);
		ButtonSlot->SetVerticalAlignment(VAlign_Center); ButtonSlot->SetPadding(FMargin(10, 0, 0, 0));
		RefreshMicrophoneTestButton();
	}
	const FString TalkModes[] = { TEXT("열린 마이크"), TEXT("눌러서 말하기") };
	TalkModeBox = AddDropdown(SoundColumn, NSLOCTEXT("Title", "TalkMode", "말하기 방식"), TalkModes);
	TalkModeBox->OnSelectionChanged.AddDynamic(this, &ThisClass::HandleTalkModeSelected);
	{
		// 누르면 "키를 누르세요"로 바뀌고, 다음에 누른 키나 마우스 버튼이 말하기 키가 됩니다. Esc는 취소입니다.
		auto* Row = AddRow(SoundColumn, NSLOCTEXT("Title", "PushToTalkKey", "말하기 키"));
		PushToTalkKeySelector = WidgetTree->ConstructWidget<UInputKeySelector>();
		FButtonStyle KeyStyle = PushToTalkKeySelector->GetButtonStyle();
		auto Fill = [](const FLinearColor& Color) { return FSlateRoundedBoxBrush(Color, 4.f, FLinearColor(0.90f, 0.88f, 0.82f, 0.35f), 1.f); };
		KeyStyle.SetNormal(Fill(FLinearColor(0.02f, 0.03f, 0.035f, 0.92f)));
		KeyStyle.SetHovered(Fill(FLinearColor(0.08f, 0.10f, 0.11f, 0.95f)));
		KeyStyle.SetPressed(Fill(FLinearColor(0.12f, 0.14f, 0.15f, 0.95f)));
		KeyStyle.SetDisabled(Fill(FLinearColor(0.02f, 0.03f, 0.035f, 0.5f)));
		PushToTalkKeySelector->SetButtonStyle(KeyStyle);
		FTextBlockStyle KeyText = PushToTalkKeySelector->GetTextStyle();
		KeyText.SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 17));
		KeyText.SetColorAndOpacity(FLinearColor(0.92f, 0.92f, 0.87f));
		PushToTalkKeySelector->SetTextStyle(KeyText);
		PushToTalkKeySelector->SetMargin(FMargin(12, 6));
		PushToTalkKeySelector->SetAllowModifierKeys(false);
		PushToTalkKeySelector->SetAllowGamepadKeys(true);
		PushToTalkKeySelector->SetKeySelectionText(NSLOCTEXT("Title", "PressKey", "키를 누르세요"));
		PushToTalkKeySelector->SetNoKeySpecifiedText(NSLOCTEXT("Title", "NoKey", "없음"));
		PushToTalkKeySelector->SetEscapeKeys({ EKeys::Escape });
		PushToTalkKeySelector->OnKeySelected.AddDynamic(this, &ThisClass::HandlePushToTalkKeySelected);
		auto* KeySize = WidgetTree->ConstructWidget<USizeBox>();
		KeySize->SetWidthOverride(230); KeySize->SetContent(PushToTalkKeySelector);
		Row->AddChildToHorizontalBox(KeySize);

		// 이미 쓰는 키를 고르면 키 칸 아래에 잠시 알려 줍니다. 자리는 미리 잡아 두어 줄이 밀리지 않게 합니다.
		KeyNoticeText = WidgetTree->ConstructWidget<UTextBlock>();
		KeyNoticeText->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 14));
		KeyNoticeText->SetColorAndOpacity(FLinearColor(0.92f, 0.45f, 0.38f));
		KeyNoticeText->SetJustification(ETextJustify::Right);
		KeyNoticeText->SetText(NSLOCTEXT("Title", "KeyInUse", "이미 기능이 있는 키입니다."));
		KeyNoticeText->SetVisibility(ESlateVisibility::Hidden);
		// 행 폭(380)을 넘지 않게 묶어 두어 문구 때문에 설정 창이 넓어지지 않게 합니다.
		auto* NoticeSize = WidgetTree->ConstructWidget<USizeBox>();
		NoticeSize->SetWidthOverride(380); NoticeSize->SetContent(KeyNoticeText);
		SoundColumn->AddChildToVerticalBox(NoticeSize)->SetPadding(FMargin(0, 0, 0, 2));
	}
	SpeakerBox = AddDropdown(SoundColumn, NSLOCTEXT("Title", "Speaker", "스피커 장치"), TArrayView<const FString>());
	SpeakerBox->OnSelectionChanged.AddDynamic(this, &ThisClass::HandleSpeakerSelected);
	VolumeSlider = AddSlider(SoundColumn, NSLOCTEXT("Title", "Volume", "볼륨"),
		UPlayerOptions::MinVolume, UPlayerOptions::MaxVolume, 0.01f, MakeValueText(VolumeText));
	VolumeSlider->OnValueChanged.AddDynamic(this, &ThisClass::HandleVolumeChanged);

	// 소리 항목이 늘어 조작은 왼쪽 열 아래에 둡니다.
	AddHeading(ScreenColumn, NSLOCTEXT("Title", "ControlHeading", "조작"));
	AimSensitivitySlider = AddSlider(ScreenColumn, NSLOCTEXT("Title", "AimSensitivity", "조준 감도"),
		UPlayerOptions::MinAimSensitivity, UPlayerOptions::MaxAimSensitivity, 0.05f, MakeValueInput(AimSensitivityInput));
	AimSensitivitySlider->OnValueChanged.AddDynamic(this, &ThisClass::HandleAimSensitivityChanged);
	AimSensitivityInput->OnTextCommitted.AddDynamic(this, &ThisClass::HandleAimSensitivityTyped);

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

	// 창을 열 때마다 장치 목록을 새로 읽습니다. 첫 항목은 시스템 기본 장치입니다.
	MicrophoneBox->ClearOptions();
	MicrophoneBox->AddOption(TEXT("시스템 기본 장치"));
	for (const FString& Device : UPlayerOptionsSubsystem::GetMicrophoneDevices()) MicrophoneBox->AddOption(Device);

	// 스피커 목록은 오디오 스레드에서 받아 오므로 도착하면 채웁니다.
	SpeakerBox->ClearOptions();
	SpeakerBox->AddOption(TEXT("시스템 기본 장치"));
	SpeakerDeviceIds = { FString() };
	FOnAudioOutputDevicesObtained OnListed;
	OnListed.BindDynamic(this, &ThisClass::HandleSpeakersListed);
	UAudioMixerBlueprintLibrary::GetAvailableAudioOutputDevices(this, OnListed);

	RefreshSettings();
}

void UGameSettingsWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	UpdateMicrophoneTest(DeltaTime);
	if (KeyNoticeTime > 0.f)
	{
		KeyNoticeTime -= DeltaTime;
		if (KeyNoticeTime <= 0.f) KeyNoticeText->SetVisibility(ESlateVisibility::Hidden);
	}
}

void UGameSettingsWidget::UpdateMicrophoneTest(float DeltaTime)
{
	float Level = 0.f;
	// 녹음 버튼을 누른 동안에는 소리를 모아야 하므로, 음성 채팅이 녹음 중이어도 따로 녹음합니다.
	if (MicrophoneTestState != EMicrophoneTestState::Recording && UPlayerOptionsSubsystem::IsMicrophoneRecording(this))
	{
		// 음성 채팅이 이미 녹음 중이면 그 마이크를 그대로 읽습니다.
		StopMicrophoneTest();
		Level = UPlayerOptionsSubsystem::GetMicrophoneLevel(this);
	}
	else
	{
		// 타이틀·방 밖·눌러서 말하기 대기 중에는 설정 창이 열린 동안만 따로 녹음해서 확인합니다.
		const FString& Device = UPlayerOptions::Get()->MicrophoneDevice;
		if (!TestCapture.IsValid() || TestCaptureDevice != Device)
		{
			StopMicrophoneTest();
			if (FVoiceModule::IsAvailable() && FVoiceModule::Get().IsVoiceEnabled())
			{
				TestCapture = FVoiceModule::Get().CreateVoiceCapture(Device);
				// 고른 마이크가 뽑혀 있으면 기본 장치로 확인합니다.
				if (!TestCapture.IsValid() && !Device.IsEmpty()) TestCapture = FVoiceModule::Get().CreateVoiceCapture(FString());
			}
			if (TestCapture.IsValid()) TestCapture->Start();
			TestCaptureDevice = Device;
		}
		if (TestCapture.IsValid())
		{
			// 녹음 중이면 모아 두고, 아니면 버퍼가 넘치지 않게 비워 둡니다.
			uint32 Available = 0;
			if (TestCapture->GetCaptureState(Available) == EVoiceCaptureState::Ok && Available > 0)
			{
				TestBuffer.SetNumUninitialized(Available);
				uint32 Written = 0;
				TestCapture->GetVoiceData(TestBuffer.GetData(), Available, Written);
				if (MicrophoneTestState == EMicrophoneTestState::Recording)
				{
					// 엔진은 조용한 구간을 건너뛰고 말소리만 내보냅니다. 건너뛴 시간만큼 침묵을 채워 말한 타이밍 그대로 들리게 합니다.
					const int32 Received = int32(FMath::Min(Written, Available)) & ~1;
					PadMicrophoneRecording(Received);
					RecordedVoice.Append(TestBuffer.GetData(), Received);
				}
			}
			Level = FMath::Max(TestCapture->GetCurrentAmplitude(), 0.f);
		}
	}

	// 너무 길어지지 않게 최대 길이가 되면 녹음을 끝내고 들려줍니다.
	if (MicrophoneTestState == EMicrophoneTestState::Recording)
	{
		MicrophoneRecordingTime += DeltaTime;
		if (MicrophoneRecordingTime >= MaxMicrophoneTestSeconds) FinishMicrophoneRecording();
	}
	if (MicrophoneTestState == EMicrophoneTestState::Playing)
	{
		PlaybackTimeLeft -= DeltaTime;
		if (PlaybackTimeLeft <= 0.f || !PlaybackAudio) StopMicrophonePlayback();
	}
	// 마이크 아이콘과 같은 기준으로, 말소리면 막대가 거의 다 찹니다.
	const float Target = FMath::Clamp(Level / MicrophoneTestFullLevel, 0.f, 1.f);
	MicrophoneTestPercent = FMath::FInterpTo(MicrophoneTestPercent, Target, DeltaTime, Target > MicrophoneTestPercent ? 20.f : 6.f);
	MicrophoneTestBar->SetPercent(MicrophoneTestPercent);
}

void UGameSettingsWidget::HandleMicrophoneTestClicked()
{
	switch (MicrophoneTestState)
	{
	case EMicrophoneTestState::Idle:
		// 버튼을 누른 뒤의 소리만 담도록, 그 전에 쌓인 소리는 버립니다.
		if (TestCapture.IsValid())
		{
			uint32 Available = 0;
			if (TestCapture->GetCaptureState(Available) == EVoiceCaptureState::Ok && Available > 0)
			{
				TestBuffer.SetNumUninitialized(Available);
				uint32 Written = 0;
				TestCapture->GetVoiceData(TestBuffer.GetData(), Available, Written);
			}
		}
		RecordedVoice.Reset();
		MicrophoneRecordingTime = 0.f;
		MicrophoneTestState = EMicrophoneTestState::Recording;
		break;
	case EMicrophoneTestState::Recording:
		FinishMicrophoneRecording();
		break;
	case EMicrophoneTestState::Playing:
		StopMicrophonePlayback();
		break;
	}
	RefreshMicrophoneTestButton();
}

void UGameSettingsWidget::FinishMicrophoneRecording()
{
	const int32 SampleRate = UVOIPStatics::GetVoiceSampleRate();
	const int32 NumChannels = UVOIPStatics::GetVoiceNumChannels();
	const int32 BytesPerSecond = SampleRate * NumChannels * sizeof(int16);
	// 마지막 말 뒤의 조용한 시간도 채워, 누른 시간 전체를 들려줍니다.
	PadMicrophoneRecording(0);
	if (RecordedVoice.Num() < BytesPerSecond / 10)
	{
		// 0.1초도 안 되면 들려줄 것이 없으므로 처음 상태로 돌아갑니다.
		MicrophoneTestState = EMicrophoneTestState::Idle;
		RefreshMicrophoneTestButton();
		return;
	}
	// 녹음된 16비트 소리를 그대로 흘려 보내는 사운드로 만들어 2D로 재생합니다.
	PlaybackWave = NewObject<USoundWaveProcedural>(this);
	PlaybackWave->SetSampleRate(SampleRate);
	PlaybackWave->NumChannels = NumChannels;
	PlaybackWave->Duration = float(RecordedVoice.Num()) / BytesPerSecond;
	PlaybackWave->SoundGroup = SOUNDGROUP_Voice;
	PlaybackWave->bLooping = false;
	PlaybackWave->QueueAudio(RecordedVoice.GetData(), RecordedVoice.Num());
	PlaybackAudio = UGameplayStatics::CreateSound2D(this, PlaybackWave, 1.f, 1.f, 0.f, nullptr, false, false);
	if (!PlaybackAudio)
	{
		MicrophoneTestState = EMicrophoneTestState::Idle;
		RefreshMicrophoneTestButton();
		return;
	}
	// 일시정지 메뉴에서도 들리도록 UI 소리로 재생합니다.
	PlaybackAudio->bIsUISound = true;
	PlaybackAudio->Play();
	PlaybackTimeLeft = PlaybackWave->Duration + 0.2f;
	MicrophoneTestState = EMicrophoneTestState::Playing;
	RefreshMicrophoneTestButton();
}

void UGameSettingsWidget::StopMicrophonePlayback()
{
	if (PlaybackAudio)
	{
		PlaybackAudio->Stop();
		PlaybackAudio->DestroyComponent();
	}
	PlaybackAudio = nullptr;
	PlaybackWave = nullptr;
	MicrophoneTestState = EMicrophoneTestState::Idle;
	RefreshMicrophoneTestButton();
}

void UGameSettingsWidget::PadMicrophoneRecording(int32 IncomingBytes)
{
	const int32 BytesPerSecond = UVOIPStatics::GetVoiceSampleRate() * UVOIPStatics::GetVoiceNumChannels() * sizeof(int16);
	// 지금까지 녹음한 시간에 맞는 길이에서, 막 들어온 소리만큼을 뺀 자리까지 침묵을 넣습니다.
	const int32 Expected = (FMath::RoundToInt(MicrophoneRecordingTime * BytesPerSecond) & ~1) - IncomingBytes;
	const int32 Slack = BytesPerSecond / 20;
	if (Expected - RecordedVoice.Num() > Slack) RecordedVoice.AddZeroed(Expected - RecordedVoice.Num());
}

void UGameSettingsWidget::RefreshMicrophoneTestButton()
{
	if (!MicrophoneTestIcon) return;
	// 크기를 정한 이미지로 그려서 버튼 안에서 늘어나지 않게 합니다.
	auto Icon = [](const FLinearColor& Color, float Radius)
	{
		FSlateRoundedBoxBrush Brush(Color, Radius);
		Brush.ImageSize = FVector2D(12, 12);
		return Brush;
	};
	switch (MicrophoneTestState)
	{
	case EMicrophoneTestState::Idle:
		MicrophoneTestIcon->SetBrush(Icon(FLinearColor(0.92f, 0.92f, 0.87f), 6.f));
		break;
	case EMicrophoneTestState::Recording:
		MicrophoneTestIcon->SetBrush(Icon(FLinearColor(0.85f, 0.16f, 0.13f), 2.f));
		break;
	case EMicrophoneTestState::Playing:
		MicrophoneTestIcon->SetBrush(Icon(FLinearColor(0.92f, 0.92f, 0.87f), 2.f));
		break;
	}
}

void UGameSettingsWidget::StopMicrophoneTest()
{
	if (TestCapture.IsValid())
	{
		TestCapture->Shutdown();
		TestCapture.Reset();
	}
	TestCaptureDevice.Reset();
}

void UGameSettingsWidget::HandleBrightnessChanged(float Value)
{
	UPlayerOptions::Get()->Brightness = Value;
	ApplySoundOptions();
}

void UGameSettingsWidget::HandleFieldOfViewChanged(float Value)
{
	UPlayerOptions::Get()->FieldOfView = Value;
	ApplySoundOptions();
}

void UGameSettingsWidget::NativeDestruct()
{
	// 창을 닫으면 녹음과 재생을 모두 멈춥니다.
	StopMicrophoneTest();
	StopMicrophonePlayback();
	RecordedVoice.Reset();
	if (bOptionsDirty)
	{
		UPlayerOptions::Get()->Save();
		bOptionsDirty = false;
	}
	Super::NativeDestruct();
}

FReply UGameSettingsWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	// 말하기 키를 고르는 중에는 Esc(취소)와 Tab도 키 선택 칸이 받습니다.
	const bool bSelectingKey = PushToTalkKeySelector && PushToTalkKeySelector->GetIsSelectingKey();
	if (bPopup && !bSelectingKey && (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Tab))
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
	// 긴 장치 이름은 칸 밖으로 넘치지 않고 "…"로 줄입니다. 펼친 목록에서는 전체 이름이 보입니다.
	Label->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	Label->SetClipping(EWidgetClipping::ClipToBounds);
	return Label;
}

void UGameSettingsWidget::HandleClose()
{
	OnCloseRequested.Broadcast();
}

void UGameSettingsWidget::HandleMicrophoneSelected(FString Item, ESelectInfo::Type SelectionType)
{
	if (SelectionType == ESelectInfo::Direct) return;
	UPlayerOptions* Options = UPlayerOptions::Get();
	Options->MicrophoneDevice = MicrophoneBox->GetSelectedIndex() <= 0 ? FString() : Item;
	Options->Save();
	ApplySoundOptions();
}

void UGameSettingsWidget::HandleTalkModeSelected(FString Item, ESelectInfo::Type SelectionType)
{
	if (SelectionType == ESelectInfo::Direct) return;
	UPlayerOptions* Options = UPlayerOptions::Get();
	// 플레이어 컨트롤러가 매 프레임 이 값을 읽어 음성 전송을 바로 바꿉니다.
	Options->bPushToTalk = TalkModeBox->GetSelectedIndex() == 1;
	Options->Save();
	RefreshSettings();
}

void UGameSettingsWidget::HandlePushToTalkKeySelected(FInputChord SelectedKey)
{
	// 아래에서 키를 되돌릴 때 이 함수가 한 번 더 불리므로, 그때는 안내를 지우지 않도록 건너뜁니다.
	if (bRestoringKey) return;
	// 게임에서 이미 쓰는 키는 받지 않고, 안내를 띄운 뒤 이전 키로 되돌립니다.
	const FKey Key = SelectedKey.Key;
	UPlayerOptions* Options = UPlayerOptions::Get();
	if (Key.IsValid() && !FindKeyUse(Key).IsEmpty())
	{
		KeyNoticeText->SetVisibility(ESlateVisibility::HitTestInvisible);
		KeyNoticeTime = KeyNoticeDuration;
	}
	else if (Key.IsValid())
	{
		Options->PushToTalkKey = Key;
		Options->Save();
		KeyNoticeText->SetVisibility(ESlateVisibility::Hidden);
	}
	TGuardValue<bool> Restoring(bRestoringKey, true);
	PushToTalkKeySelector->SetSelectedKey(FInputChord(Options->PushToTalkKey));
}

void UGameSettingsWidget::HandleSpeakerSelected(FString Item, ESelectInfo::Type SelectionType)
{
	if (SelectionType == ESelectInfo::Direct) return;
	const int32 Index = SpeakerBox->GetSelectedIndex();
	if (!SpeakerDeviceIds.IsValidIndex(Index)) return;
	UPlayerOptions* Options = UPlayerOptions::Get();
	Options->SpeakerDeviceId = SpeakerDeviceIds[Index];
	Options->Save();
	ApplySoundOptions();
}

void UGameSettingsWidget::HandleSpeakersListed(const TArray<FAudioOutputDeviceInfo>& Devices)
{
	// 창을 빠르게 다시 열면 응답이 두 번 올 수 있으므로 매번 목록을 새로 만듭니다.
	SpeakerBox->ClearOptions();
	SpeakerBox->AddOption(TEXT("시스템 기본 장치"));
	SpeakerDeviceIds = { FString() };
	for (const FAudioOutputDeviceInfo& Device : Devices)
	{
		SpeakerBox->AddOption(Device.Name);
		SpeakerDeviceIds.Add(Device.DeviceId);
	}
	RefreshSettings();
}

void UGameSettingsWidget::HandleMicrophoneVolumeChanged(float Value)
{
	UPlayerOptions::Get()->MicrophoneGain = Value;
	ApplySoundOptions();
}

void UGameSettingsWidget::HandleVolumeChanged(float Value)
{
	UPlayerOptions::Get()->MasterVolume = Value;
	ApplySoundOptions();
}

void UGameSettingsWidget::HandleAimSensitivityChanged(float Value)
{
	// 캐릭터가 시점을 돌릴 때마다 읽으므로 값만 바꾸면 됩니다.
	UPlayerOptions::Get()->AimSensitivity = Value;
	bOptionsDirty = true;
	RefreshSliderValues();
}

void UGameSettingsWidget::HandleSliderReleased()
{
	// 끄는 동안에는 매번 파일에 쓰지 않고, 놓았을 때 저장합니다.
	if (bOptionsDirty)
	{
		UPlayerOptions::Get()->Save();
		bOptionsDirty = false;
	}
}

void UGameSettingsWidget::ApplySoundOptions()
{
	bOptionsDirty = true;
	if (UGameInstance* GameInstance = GetGameInstance())
		if (auto* Applier = GameInstance->GetSubsystem<UPlayerOptionsSubsystem>()) Applier->ApplyNow();
	RefreshSliderValues();
}

void UGameSettingsWidget::RefreshSliderValues()
{
	const UPlayerOptions* Options = UPlayerOptions::Get();
	BrightnessText->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Options->Brightness * 100.f))));
	FieldOfViewText->SetText(FText::FromString(FString::Printf(TEXT("%d°"), FMath::RoundToInt(Options->FieldOfView))));
	MicrophoneVolumeText->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Options->MicrophoneGain * 100.f))));
	VolumeText->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Options->MasterVolume * 100.f))));
	// 입력 중인 값을 막대 이동으로 덮어쓰지 않도록, 입력 칸에 커서가 있을 때는 그대로 둡니다.
	if (!AimSensitivityInput->HasKeyboardFocus())
		AimSensitivityInput->SetText(FText::FromString(FString::Printf(TEXT("%.2f"), Options->AimSensitivity)));
}

void UGameSettingsWidget::HandleAimSensitivityTyped(const FText& Text, ETextCommit::Type CommitType)
{
	// 숫자가 아니면 바꾸지 않고, 범위를 벗어나면 가장 가까운 허용 값으로 맞춥니다.
	const FString Typed = Text.ToString().TrimStartAndEnd();
	if (Typed.IsNumeric())
	{
		const float Value = FMath::Clamp(FCString::Atof(*Typed), UPlayerOptions::MinAimSensitivity, UPlayerOptions::MaxAimSensitivity);
		UPlayerOptions* Options = UPlayerOptions::Get();
		Options->AimSensitivity = Value;
		Options->Save();
		bOptionsDirty = false;
		AimSensitivitySlider->SetValue(Value);
	}
	AimSensitivityInput->SetText(FText::FromString(FString::Printf(TEXT("%.2f"), UPlayerOptions::Get()->AimSensitivity)));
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

	const UPlayerOptions* Options = UPlayerOptions::Get();
	// 저장된 장치가 지금 연결되어 있지 않으면 목록 맨 아래에 따로 보여 줍니다. 적용할 때는 기본 장치를 씁니다.
	if (Options->MicrophoneDevice.IsEmpty()) MicrophoneBox->SetSelectedIndex(0);
	else
	{
		if (MicrophoneBox->FindOptionIndex(Options->MicrophoneDevice) == INDEX_NONE) MicrophoneBox->AddOption(Options->MicrophoneDevice);
		MicrophoneBox->SetSelectedOption(Options->MicrophoneDevice);
	}
	const int32 SpeakerIndex = SpeakerDeviceIds.IndexOfByKey(Options->SpeakerDeviceId);
	SpeakerBox->SetSelectedIndex(SpeakerIndex != INDEX_NONE ? SpeakerIndex : 0);

	MicrophoneVolumeSlider->SetValue(Options->MicrophoneGain);
	VolumeSlider->SetValue(Options->MasterVolume);
	AimSensitivitySlider->SetValue(Options->AimSensitivity);
	BrightnessSlider->SetValue(Options->Brightness);
	FieldOfViewSlider->SetValue(Options->FieldOfView);
	TalkModeBox->SetSelectedIndex(Options->bPushToTalk ? 1 : 0);
	PushToTalkKeySelector->SetSelectedKey(FInputChord(Options->PushToTalkKey));
	// 열린 마이크에서는 말하기 키를 쓰지 않으므로 고를 수 없게 둡니다.
	PushToTalkKeySelector->SetIsEnabled(Options->bPushToTalk);
	RefreshSliderValues();
}
