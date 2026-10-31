#include "Interaction/SurvivalHUDWidget.h"
#include "gogamesoCharacter.h"
#include "SilentFogStyle.h"
#include "Variant_Horror/HorrorCharacter.h"
#include "Monster/HealthComponent.h"
#include "Voice/MicrophoneIndicatorWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Brushes/SlateRoundedBoxBrush.h"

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

	// 체력은 테두리 없이 왼쪽 위에 막대만 둡니다. 기절·탈출 때만 막대 위에 상태를 적습니다.
	auto* HealthColumn = WidgetTree->ConstructWidget<UVerticalBox>();
	auto* HealthSlot = Root->AddChildToCanvas(HealthColumn);
	HealthSlot->SetPosition(FVector2D(32, 28)); HealthSlot->SetAutoSize(true);
	StatusText = WidgetTree->ConstructWidget<UTextBlock>();
	StatusText->SetFont(SilentFog::Font(15)); StatusText->SetColorAndOpacity(SilentFog::Ivory);
	StatusText->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.8f)); StatusText->SetShadowOffset(FVector2D(1, 1));
	HealthColumn->AddChildToVerticalBox(StatusText)->SetPadding(FMargin(0, 0, 0, 6));
	const auto Health = Bar(260, 12);
	HealthBar = Health.Key;
	HealthColumn->AddChildToVerticalBox(Health.Value);

	// 화면 가운데 아래에 마이크 표시, 그 아래에 지구력 막대를 둡니다. 발전기 수리 창(맨 아래 가운데)과 겹치지 않게 조금 띄웁니다.
	auto* BottomColumn = WidgetTree->ConstructWidget<UVerticalBox>();
	auto* BottomSlot = Root->AddChildToCanvas(BottomColumn);
	BottomSlot->SetAnchors(FAnchors(0.5f, 1.f)); BottomSlot->SetAlignment(FVector2D(0.5f, 1.f));
	BottomSlot->SetPosition(FVector2D(0, -180)); BottomSlot->SetAutoSize(true);
	auto* Microphone = WidgetTree->ConstructWidget<UMicrophoneIndicatorWidget>();
	BottomColumn->AddChildToVerticalBox(Microphone)->SetHorizontalAlignment(HAlign_Center);
	const auto Stamina = Bar(240, 6);
	StaminaBar = Stamina.Key;
	StaminaBar->SetFillColorAndOpacity(FLinearColor(0.92f, 0.92f, 0.87f));
	StaminaGroup = Stamina.Value;
	StaminaGroup->SetRenderOpacity(0.f);
	BottomColumn->AddChildToVerticalBox(Stamina.Value)->SetPadding(FMargin(0, 10, 0, 0));

	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

void USurvivalHUDWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	const auto* Character = Cast<AgogamesoCharacter>(GetOwningPlayerPawn());
	SetRenderOpacity(Character ? 1.f : 0.f);
	if (!Character) return;

	const auto* HealthComponent = Character->FindComponentByClass<UHealthComponent>();
	const float Percent = HealthComponent ? FMath::Clamp(HealthComponent->GetCurrentHealth() / FMath::Max(HealthComponent->MaxHealth, 1.f), 0.f, 1.f) : 1.f;
	HealthBar->SetPercent(Percent);
	// 가득 찼을 때는 흰색이고, 줄어들수록 빨개집니다.
	HealthBar->SetFillColorAndOpacity(FMath::Lerp(LowHealthColor, FullHealthColor, Percent));
	const TCHAR* Status = Character->IsDowned() ? TEXT("기절 · 구조 대기") : Character->HasEscaped() ? TEXT("탈출 완료") : TEXT("");
	StatusText->SetText(FText::FromString(Status));
	StatusText->SetVisibility(*Status ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	// 지구력은 달려서 줄어든 동안만 보이고, 다 차면 천천히 사라집니다.
	const auto* Horror = Cast<AHorrorCharacter>(Character);
	const float Stamina = Horror && !Character->IsOutOfPlay() ? Horror->GetStaminaFraction() : 1.f;
	StaminaBar->SetPercent(Stamina);
	StaminaOpacity = FMath::FInterpTo(StaminaOpacity, Stamina < 0.999f ? 1.f : 0.f, DeltaTime, StaminaFadeSpeed);
	StaminaGroup->SetRenderOpacity(StaminaOpacity);
}
