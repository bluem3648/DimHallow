#include "Interaction/SurvivalHUDWidget.h"
#include "DimhallowCharacter.h"
#include "SilentFogStyle.h"
#include "Variant_Horror/HorrorCharacter.h"
#include "Voice/MicrophoneIndicatorWidget.h"
#include "Monster/MonsterSafeZone.h"
#include "Shop/RoomBank.h"
#include "Monster/HealthComponent.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"

TSharedRef<SWidget> USurvivalHUDWidget::RebuildWidget()
{
	auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>(); WidgetTree->RootWidget = Root;
	auto Bar = [this](float Width, float Height)
	{
		auto* Meter = WidgetTree->ConstructWidget<UProgressBar>();
		FProgressBarStyle Style;
		// 숲 배경 위에서도 막대 길이가 보이도록 빈 부분은 어두운 반투명으로 둡니다.
		Style.BackgroundImage = FSlateRoundedBoxBrush(FLinearColor(0.f, 0.f, 0.f, 0.45f), Height * 0.5f);
		Style.FillImage = FSlateRoundedBoxBrush(FLinearColor::White, Height * 0.5f);
		Meter->SetWidgetStyle(Style); Meter->SetBorderPadding(FVector2D::ZeroVector);
		auto* Size = WidgetTree->ConstructWidget<USizeBox>(); Size->SetWidthOverride(Width); Size->SetHeightOverride(Height); Size->SetContent(Meter);
		return TPair<UProgressBar*, USizeBox*>(Meter, Size);
	};

	// 왼쪽 위에 체력 막대를 둡니다. 글자 없이 막대만 그립니다
	const auto Health = Bar(HealthBarSize.X, HealthBarSize.Y);
	HealthBar = Health.Key;
	HealthBar->SetFillColorAndOpacity(HealthColor);
	auto* HealthSlot = Root->AddChildToCanvas(Health.Value);
	HealthSlot->SetPosition(FVector2D(32, 32)); HealthSlot->SetAutoSize(true);

	// 기절·탈출 때만 왼쪽 위에 상태를 적습니다.
	StatusText = WidgetTree->ConstructWidget<UTextBlock>();
	StatusText->SetFont(SilentFog::Font(15)); StatusText->SetColorAndOpacity(SilentFog::Ivory);
	StatusText->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.8f)); StatusText->SetShadowOffset(FVector2D(1, 1));
	auto* StatusSlot = Root->AddChildToCanvas(StatusText);
	StatusSlot->SetPosition(FVector2D(32, 28)); StatusSlot->SetAutoSize(true);

	// 쉘터 안에서는 오른쪽 위에 방 돈을 띄웁니다. 상점 창구와 자판기가 이 돈을 씁니다.
	auto* MoneyRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	auto* MoneyCaption = WidgetTree->ConstructWidget<UTextBlock>();
	MoneyCaption->SetText(NSLOCTEXT("HUD", "ShelterMoneyCaption", "방 돈"));
	FSlateFontInfo CaptionFont = SilentFog::Font(13); CaptionFont.LetterSpacing = 200;
	MoneyCaption->SetFont(CaptionFont); MoneyCaption->SetColorAndOpacity(SilentFog::Ember);
	MoneyCaption->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.8f)); MoneyCaption->SetShadowOffset(FVector2D(1, 1));
	MoneyRow->AddChildToHorizontalBox(MoneyCaption)->SetVerticalAlignment(VAlign_Center);
	ShelterMoneyText = WidgetTree->ConstructWidget<UTextBlock>();
	ShelterMoneyText->SetFont(SilentFog::LatinFont(26)); ShelterMoneyText->SetColorAndOpacity(SilentFog::Ivory);
	ShelterMoneyText->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.8f)); ShelterMoneyText->SetShadowOffset(FVector2D(1, 1));
	auto* MoneySlot = MoneyRow->AddChildToHorizontalBox(ShelterMoneyText);
	MoneySlot->SetVerticalAlignment(VAlign_Center); MoneySlot->SetPadding(FMargin(12, 0, 0, 0));
	auto* MoneyCanvas = Root->AddChildToCanvas(MoneyRow);
	MoneyCanvas->SetAnchors(FAnchors(1.f, 0.f)); MoneyCanvas->SetAlignment(FVector2D(1.f, 0.f));
	MoneyCanvas->SetPosition(FVector2D(-36, 28)); MoneyCanvas->SetAutoSize(true);
	ShelterMoneyGroup = MoneyRow;
	ShelterMoneyGroup->SetRenderOpacity(0.f);

	// 화면 가운데 아래에 마이크 표시, 그 아래에 지구력 막대를 둡니다. 발전기 수리 창(맨 아래 가운데)과 겹치지 않게 조금 띄웁니다.
	auto* BottomColumn = WidgetTree->ConstructWidget<UVerticalBox>();
	auto* BottomSlot = Root->AddChildToCanvas(BottomColumn);
	BottomSlot->SetAnchors(FAnchors(0.5f, 1.f)); BottomSlot->SetAlignment(FVector2D(0.5f, 1.f));
	BottomSlot->SetPosition(FVector2D(0, -180)); BottomSlot->SetAutoSize(true);
	auto* Microphone = WidgetTree->ConstructWidget<UMicrophoneIndicatorWidget>();
	BottomColumn->AddChildToVerticalBox(Microphone)->SetHorizontalAlignment(HAlign_Center);
	const auto Stamina = Bar(240, 6);
	StaminaBar = Stamina.Key;
	StaminaBar->SetFillColorAndOpacity(StaminaColor);
	StaminaGroup = Stamina.Value;
	StaminaGroup->SetRenderOpacity(0.f);
	BottomColumn->AddChildToVerticalBox(Stamina.Value)->SetPadding(FMargin(0, 10, 0, 0));

	// 화면 정가운데에 작은 동그라미 조준점을 둡니다. 속은 비우고 테두리만 그립니다.
	auto* Crosshair = WidgetTree->ConstructWidget<UImage>();
	Crosshair->SetBrush(FSlateRoundedBoxBrush(FLinearColor::Transparent, CrosshairSize * 0.5f, CrosshairColor, CrosshairThickness, FVector2D(CrosshairSize)));
	// 화면 전체를 덮는 겹침 패널의 정가운데에 두어, 해상도와 UI 배율이 달라도 시선 중심에 옵니다.
	auto* Center = WidgetTree->ConstructWidget<UOverlay>();
	auto* CenterSlot = Root->AddChildToCanvas(Center);
	CenterSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f)); CenterSlot->SetOffsets(FMargin(0.f));
	auto* CrosshairSlot = Center->AddChildToOverlay(Crosshair);
	CrosshairSlot->SetHorizontalAlignment(HAlign_Center); CrosshairSlot->SetVerticalAlignment(VAlign_Center);
	CrosshairImage = Crosshair;

	// 아이템을 끌거나 카트를 미는 동안은 조준점 대신 같은 자리에 작은 손을 띄웁니다
	GrabHandImage = WidgetTree->ConstructWidget<UImage>();
	if (UTexture2D* Hand = GrabHandIcon.LoadSynchronous()) GrabHandImage->SetBrushFromTexture(Hand);
	GrabHandImage->SetDesiredSizeOverride(FVector2D(GrabHandSize));
	GrabHandImage->SetColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, GrabHandOpacity));
	GrabHandImage->SetVisibility(ESlateVisibility::Collapsed);
	auto* HandSlot = Center->AddChildToOverlay(GrabHandImage);
	HandSlot->SetHorizontalAlignment(HAlign_Center); HandSlot->SetVerticalAlignment(VAlign_Center);

	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

void USurvivalHUDWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	const auto* Character = Cast<ADimhallowCharacter>(GetOwningPlayerPawn());
	SetRenderOpacity(Character ? 1.f : 0.f);
	if (!Character) return;

	// 기절·사망·탈출 안내는 발전기 UI(UGeneratorRepairWidget)의 판과 띠가 맡으므로 여기서는 겹쳐 쓰지 않습니다.
	FString Status;
	StatusText->SetText(FText::FromString(Status));
	StatusText->SetVisibility(Status.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);

	const UHealthComponent* Health = Character->FindComponentByClass<UHealthComponent>();
	HealthBar->SetPercent(Health ? FMath::Clamp(Health->GetCurrentHealth() / FMath::Max(Health->GetMaxHealth(), 1.f), 0.f, 1.f) : 0.f);
	HealthBar->SetVisibility(Health && !Character->IsOutOfPlay() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	// 지구력은 달려서 줄어든 동안만 보이고, 다 차면 천천히 사라집니다.
	const auto* Horror = Cast<AHorrorCharacter>(Character);
	const float Stamina = Horror && !Character->IsOutOfPlay() ? Horror->GetStaminaFraction() : 1.f;
	StaminaBar->SetPercent(Stamina);
	// 다 써서 못 뛰는 동안은 연한 붉은빛으로 천천히 맥박치듯 차오릅니다.
	const bool bExhausted = Horror && !Character->IsOutOfPlay() && Horror->IsRecoveringStamina();
	const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * UE_TWO_PI * StaminaExhaustedPulse);
	StaminaBar->SetFillColorAndOpacity(bExhausted ? FMath::Lerp(StaminaExhaustedColor, StaminaExhaustedColor * 0.7f + StaminaColor * 0.3f, Pulse) : StaminaColor);
	StaminaOpacity = FMath::FInterpTo(StaminaOpacity, Stamina < 0.999f ? 1.f : 0.f, DeltaTime, StaminaFadeSpeed);
	StaminaGroup->SetRenderOpacity(StaminaOpacity);

	// 잡고 있는 동안은 조준점 대신 손이 보입니다
	const bool bGrabbing = Character->IsGrabbing() && !Character->IsOutOfPlay();
	GrabHandImage->SetVisibility(bGrabbing ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	CrosshairImage->SetVisibility(bGrabbing ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);

	// 쉘터 안에 있는 동안만 방 돈이 보입니다.
	const ARoomBank* Bank = ARoomBank::Find(this);
	const bool bInShelter = Bank && !Character->IsOutOfPlay() && AMonsterSafeZone::IsActorSafe(Character);
	if (Bank) ShelterMoneyText->SetText(FText::Format(NSLOCTEXT("HUD", "ShelterMoney", "${0}"), FText::AsNumber(Bank->GetMoney())));
	ShelterMoneyOpacity = FMath::FInterpTo(ShelterMoneyOpacity, bInShelter ? 1.f : 0.f, DeltaTime, ShelterMoneyFadeSpeed);
	ShelterMoneyGroup->SetRenderOpacity(ShelterMoneyOpacity);
}
