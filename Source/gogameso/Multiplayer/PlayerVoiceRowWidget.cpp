#include "Multiplayer/PlayerVoiceRowWidget.h"
#include "Multiplayer/PlayerOptions.h"
#include "SilentFogStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerState.h"

TSharedRef<SWidget> UPlayerVoiceRowWidget::RebuildWidget()
{
	auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	WidgetTree->RootWidget = Row;

	// 긴 이름은 "…"로 줄여 행 폭이 바뀌지 않게 합니다.
	NameText = WidgetTree->ConstructWidget<UTextBlock>();
	NameText->SetFont(SilentFog::Font(15));
	NameText->SetColorAndOpacity(SilentFog::Ivory);
	NameText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	NameText->SetClipping(EWidgetClipping::ClipToBounds);
	auto* NameSize = WidgetTree->ConstructWidget<USizeBox>();
	NameSize->SetWidthOverride(110); NameSize->SetContent(NameText);
	Row->AddChildToHorizontalBox(NameSize)->SetVerticalAlignment(VAlign_Center);

	VolumeSlider = WidgetTree->ConstructWidget<USlider>();
	VolumeSlider->SetMinValue(UPlayerOptions::MinPlayerVoiceVolume);
	VolumeSlider->SetMaxValue(UPlayerOptions::MaxPlayerVoiceVolume);
	VolumeSlider->SetStepSize(0.01f);
	VolumeSlider->SetSliderBarColor(FLinearColor(0.90f, 0.88f, 0.82f, 0.35f));
	VolumeSlider->SetSliderHandleColor(FLinearColor(0.92f, 0.92f, 0.87f));
	VolumeSlider->OnValueChanged.AddDynamic(this, &ThisClass::HandleVolumeChanged);
	VolumeSlider->OnMouseCaptureEnd.AddDynamic(this, &ThisClass::HandleSliderReleased);
	VolumeSlider->OnControllerCaptureEnd.AddDynamic(this, &ThisClass::HandleSliderReleased);
	auto* SliderSize = WidgetTree->ConstructWidget<USizeBox>();
	SliderSize->SetWidthOverride(110); SliderSize->SetContent(VolumeSlider);
	Row->AddChildToHorizontalBox(SliderSize)->SetVerticalAlignment(VAlign_Center);

	ValueText = WidgetTree->ConstructWidget<UTextBlock>();
	ValueText->SetFont(SilentFog::Font(14));
	ValueText->SetColorAndOpacity(SilentFog::Ivory);
	ValueText->SetJustification(ETextJustify::Right);
	auto* ValueSize = WidgetTree->ConstructWidget<USizeBox>();
	ValueSize->SetWidthOverride(52); ValueSize->SetContent(ValueText);
	Row->AddChildToHorizontalBox(ValueSize)->SetVerticalAlignment(VAlign_Center);

	return Super::RebuildWidget();
}

void UPlayerVoiceRowWidget::Setup(APlayerState* InPlayer)
{
	Player = InPlayer;
	TakeWidget();
	NameText->SetText(FText::FromString(InPlayer ? InPlayer->GetPlayerName() : FString()));
	VolumeSlider->SetValue(UPlayerOptions::GetPlayerVoiceVolume(InPlayer));
	RefreshValue();
}

void UPlayerVoiceRowWidget::HandleVolumeChanged(float Value)
{
	// 음성 재생 쪽이 매번 이 값을 읽으므로, 말하는 도중에도 바로 바뀝니다.
	UPlayerOptions::SetPlayerVoiceVolume(Player.Get(), Value);
	RefreshValue();
}

void UPlayerVoiceRowWidget::HandleSliderReleased()
{
	UPlayerOptions::Get()->Save();
}

void UPlayerVoiceRowWidget::RefreshValue()
{
	ValueText->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(UPlayerOptions::GetPlayerVoiceVolume(Player.Get()) * 100.f))));
}
