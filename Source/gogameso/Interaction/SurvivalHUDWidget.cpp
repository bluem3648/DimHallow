#include "Interaction/SurvivalHUDWidget.h"
#include "gogamesoCharacter.h"
#include "Variant_Horror/HorrorCharacter.h"
#include "Monster/HealthComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/Border.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"

TSharedRef<SWidget> USurvivalHUDWidget::RebuildWidget()
{
	auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>(); WidgetTree->RootWidget = Root;
	auto Label = [this](const FText& Text, int32 Size)
	{
		auto* Result = WidgetTree->ConstructWidget<UTextBlock>(); Result->SetText(Text);
		Result->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", Size));
		Result->SetColorAndOpacity(FLinearColor(0.86f, 0.86f, 0.80f));
		Result->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.8f)); Result->SetShadowOffset(FVector2D(1, 1));
		return Result;
	};
	auto* Frame = WidgetTree->ConstructWidget<UBorder>();
	Frame->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.008f, 0.012f, 0.015f, 0.65f), 0.f,
		FLinearColor(0.5f, 0.55f, 0.50f, 0.3f), 1.f)); Frame->SetPadding(FMargin(18, 14));
	auto* FrameSlot = Root->AddChildToCanvas(Frame);
	FrameSlot->SetAnchors(FAnchors(0, 1)); FrameSlot->SetAlignment(FVector2D(0, 1));
	FrameSlot->SetPosition(FVector2D(32, -32)); FrameSlot->SetAutoSize(true);
	auto* Rows = WidgetTree->ConstructWidget<UVerticalBox>(); Frame->SetContent(Rows);
	HealthText = Label(FText::GetEmpty(), 13); Rows->AddChildToVerticalBox(HealthText)->SetPadding(FMargin(0, 0, 0, 8));
	auto Bar = [this, Rows]()
	{
		auto* Meter = WidgetTree->ConstructWidget<UProgressBar>();
		FProgressBarStyle Style;
		Style.BackgroundImage = FSlateRoundedBoxBrush(FLinearColor(0.13f, 0.16f, 0.15f), 0.f);
		Style.FillImage = FSlateRoundedBoxBrush(FLinearColor::White, 0.f);
		Meter->SetWidgetStyle(Style); Meter->SetBorderPadding(FVector2D::ZeroVector);
		Meter->SetFillColorAndOpacity(FLinearColor(0.80f, 0.83f, 0.75f));
		auto* Size = WidgetTree->ConstructWidget<USizeBox>(); Size->SetWidthOverride(190); Size->SetHeightOverride(3); Size->SetContent(Meter);
		Rows->AddChildToVerticalBox(Size)->SetPadding(FMargin(0, 0, 0, 10)); return Meter;
	};
	HealthBar = Bar();
	Rows->AddChildToVerticalBox(Label(NSLOCTEXT("SurvivalUI", "Stamina", "STAMINA · 지구력"), 10))->SetPadding(FMargin(0, 0, 0, 7));
	StaminaBar = Bar();
	TeamText = Label(FText::GetEmpty(), 13);
	auto* TeamSlot = Root->AddChildToCanvas(TeamText); TeamSlot->SetAnchors(FAnchors(1, 0));
	TeamSlot->SetAlignment(FVector2D(1, 0)); TeamSlot->SetPosition(FVector2D(-32, 32)); TeamSlot->SetAutoSize(true);
	auto* Controls = Label(NSLOCTEXT("SurvivalUI", "Controls", "1 / 2 · 장착    G · 버리기\nTAB · 메뉴"), 11);
	Controls->SetJustification(ETextJustify::Right);
	auto* ControlSlot = Root->AddChildToCanvas(Controls); ControlSlot->SetAnchors(FAnchors(1, 1));
	ControlSlot->SetAlignment(FVector2D(1, 1)); ControlSlot->SetPosition(FVector2D(-32, -32)); ControlSlot->SetAutoSize(true);
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

void USurvivalHUDWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	const auto* Character = Cast<AgogamesoCharacter>(GetOwningPlayerPawn());
	SetRenderOpacity(Character ? 1.f : 0.f);
	if (!Character) return;
	const auto* Health = Character->FindComponentByClass<UHealthComponent>();
	const float Percent = Health ? FMath::Clamp(Health->GetCurrentHealth() / FMath::Max(Health->MaxHealth, 1.f), 0.f, 1.f) : 1.f;
	HealthText->SetText(FText::FromString(Character->IsDowned() ? TEXT("DOWNED · 구조 대기") : Character->HasEscaped() ? TEXT("ESCAPED · 탈출 완료") : FString::Printf(TEXT("체력  %d%%"), FMath::RoundToInt(Percent * 100))));
	HealthBar->SetPercent(Percent);
	HealthBar->SetFillColorAndOpacity(Percent < 0.3f ? FLinearColor(0.65f, 0.24f, 0.20f) : FLinearColor(0.80f, 0.83f, 0.75f));
	const auto* Horror = Cast<AHorrorCharacter>(Character);
	StaminaBar->SetPercent(Horror && !Character->IsOutOfPlay() ? Horror->GetStaminaFraction() : 0.f);
	FString Team = TEXT("SURVIVORS / 생존자\n");
	if (const auto* State = GetWorld()->GetGameState())
		for (const APlayerState* Player : State->PlayerArray)
		{
			if (!Player || Player->IsOnlyASpectator()) continue;
			const auto* Pawn = Cast<AgogamesoCharacter>(Player->GetPawn());
			const TCHAR* Status = !Pawn ? TEXT("접속 중") : Pawn->HasEscaped() ? TEXT("탈출") : Pawn->IsDowned() ? TEXT("기절") : TEXT("생존");
			Team += FString::Printf(TEXT("\n%s  ·  %s"), *Player->GetPlayerName().Left(18), Status);
		}
	TeamText->SetText(FText::FromString(Team));
}
