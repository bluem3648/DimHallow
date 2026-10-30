#include "GeneratorRepairWidget.h"
#include "GeneratorActor.h"
#include "Match/RoundState.h"
#include "ExitGateActor.h"
#include "EngineUtils.h"
#include "gogamesoCharacter.h"
#include "Inventory/InventoryComponent.h"
#include "Items/MedkitItem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/Image.h"
#include "Components/VerticalBoxSlot.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"
#include "Rendering/DrawElements.h"

TSharedRef<SWidget> UGeneratorRepairWidget::RebuildWidget()
{
	auto* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;
	Panel = WidgetTree->ConstructWidget<UBorder>();
	Panel->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.008f, 0.012f, 0.015f, 0.82f), 0.f,
		FLinearColor(0.62f, 0.63f, 0.58f, 0.42f), 1.f));
	Panel->SetPadding(FMargin(24, 18));
	auto* PanelSlot = Root->AddChildToCanvas(Panel);
	PanelSlot->SetAutoSize(true);
	auto* Width = WidgetTree->ConstructWidget<USizeBox>();
	Width->SetWidthOverride(360); Panel->SetContent(Width);
	auto* Rows = WidgetTree->ConstructWidget<UVerticalBox>(); Width->SetContent(Rows);
	auto AddLabel = [this, Rows](int32 Size, FLinearColor Color, float Bottom)
	{
		auto* Text = WidgetTree->ConstructWidget<UTextBlock>();
		Text->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", Size));
		Text->SetColorAndOpacity(Color); Text->SetAutoWrapText(true);
		Rows->AddChildToVerticalBox(Text)->SetPadding(FMargin(0, 0, 0, Bottom));
		return Text;
	};
	Section = AddLabel(10, FLinearColor(0.53f, 0.57f, 0.55f), 8);
	Title = AddLabel(21, FLinearColor(0.92f, 0.90f, 0.84f), 14);
	Progress = WidgetTree->ConstructWidget<UProgressBar>();
	FProgressBarStyle BarStyle;
	BarStyle.BackgroundImage = FSlateRoundedBoxBrush(FLinearColor(0.15f, 0.17f, 0.17f), 0.f);
	BarStyle.FillImage = FSlateRoundedBoxBrush(FLinearColor::White, 0.f);
	Progress->SetWidgetStyle(BarStyle);
	Progress->SetFillColorAndOpacity(FLinearColor(0.85f, 0.84f, 0.75f));
	Progress->SetBorderPadding(FVector2D::ZeroVector);
	auto* ProgressSize = WidgetTree->ConstructWidget<USizeBox>();
	ProgressSize->SetHeightOverride(3); ProgressSize->SetContent(Progress);
	Rows->AddChildToVerticalBox(ProgressSize)->SetPadding(FMargin(0, 0, 0, 12));
	Hint = AddLabel(13, FLinearColor(0.63f, 0.67f, 0.64f), 0);
	SkillSize = WidgetTree->ConstructWidget<USizeBox>();
	SkillSize->SetWidthOverride(240); SkillSize->SetHeightOverride(240);
	SkillCanvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	SkillSize->SetContent(SkillCanvas);
	Rows->AddChildToVerticalBox(SkillSize)->SetHorizontalAlignment(HAlign_Center);
	auto* Key = WidgetTree->ConstructWidget<UTextBlock>();
	Key->SetText(FText::FromString(TEXT("SPACE")));
	Key->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 18));
	Key->SetColorAndOpacity(FLinearColor(0.92f, 0.90f, 0.84f));
	auto* KeySlot = SkillCanvas->AddChildToCanvas(Key);
	KeySlot->SetAnchors(FAnchors(0.5f)); KeySlot->SetAlignment(FVector2D(0.5f)); KeySlot->SetAutoSize(true);
	SkillSize->SetVisibility(ESlateVisibility::Collapsed);
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

int32 UGeneratorRepairWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry,
	const FSlateRect& CullingRect, FSlateWindowElementList& Elements, int32 Layer,
	const FWidgetStyle& Style, bool bEnabled) const
{
	int32 TopLayer = Super::NativePaint(Args, Geometry, CullingRect, Elements, Layer, Style, bEnabled);
	if (!bDrawCheck || !SkillSize || SkillSize->GetVisibility() == ESlateVisibility::Collapsed) return TopLayer;
	/** Paint space excludes the desktop window offset used by tick geometry. */
	const FGeometry& RingGeometry = SkillCanvas->GetPaintSpaceGeometry();
	const FVector2D Center = RingGeometry.GetLocalSize() * 0.5f;
	const float Radius = 92.f;
	auto Point = [Center, &Geometry, &RingGeometry](float Phase, float R)
	{
		const float Angle = Phase * 2.f * PI - PI * 0.5f;
		return Geometry.AbsoluteToLocal(RingGeometry.LocalToAbsolute(
			Center + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * R));
	};
	auto Arc = [&](float Start, float Width, float R, FLinearColor Color, float Thickness)
	{
		TArray<FVector2D> Points;
		const int32 Segments = FMath::Max(2, FMath::CeilToInt(128.f * Width));
		for (int32 I = 0; I <= Segments; ++I) Points.Add(Point(Start + Width * I / Segments, R));
		FSlateDrawElement::MakeLines(Elements, ++TopLayer, Geometry.ToPaintGeometry(), Points,
			ESlateDrawEffect::None, Color * Style.GetColorAndOpacityTint(), true, Thickness);
	};
	Arc(0, 1, Radius, FLinearColor(0.26f, 0.30f, 0.29f), 2);
	Arc(0, 1, Radius - 10, FLinearColor(0.14f, 0.18f, 0.17f), 1);
	Arc(GoodStart, GoodWidth, Radius, GoodColor, 9);
	Arc(GoodStart + GoodWidth - GreatWidth, GreatWidth, Radius, GreatColor, 9);
	for (int32 I = 0; I < 12; ++I)
	{
		TArray<FVector2D> Tick = { Point(I / 12.f, Radius + 9), Point(I / 12.f, Radius + 14) };
		FSlateDrawElement::MakeLines(Elements, ++TopLayer, Geometry.ToPaintGeometry(), Tick,
			ESlateDrawEffect::None, FLinearColor(0.35f, 0.39f, 0.36f) * Style.GetColorAndOpacityTint(), true, 1);
	}
	TArray<FVector2D> Needle = { Point(CheckPhase, Radius - 20), Point(CheckPhase, Radius + 12) };
	FSlateDrawElement::MakeLines(Elements, ++TopLayer, Geometry.ToPaintGeometry(), Needle,
		ESlateDrawEffect::None, FLinearColor(0.98f, 0.96f, 0.88f) * Style.GetColorAndOpacityTint(), true, 3);
	return TopLayer;
}

void UGeneratorRepairWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	const AgogamesoCharacter* Character = Cast<AgogamesoCharacter>(GetOwningPlayerPawn());
	// Keep idle objectives away from the inventory; active interactions remain central.
	auto PlacePanel = [this](bool bCentral)
	{
		if (auto* PanelSlot = Cast<UCanvasPanelSlot>(Panel->Slot))
		{
			PanelSlot->SetAnchors(bCentral ? FAnchors(0.5f, 0.28f) : FAnchors(0.f, 0.f));
			PanelSlot->SetAlignment(bCentral ? FVector2D(0.5f, 0.f) : FVector2D::ZeroVector);
			PanelSlot->SetPosition(bCentral ? FVector2D::ZeroVector : FVector2D(32.f, 32.f));
		}
	};
	PlacePanel(false);
	bDrawCheck = false;
	SkillSize->SetVisibility(ESlateVisibility::Collapsed);
	Section->SetText(FText::FromString(TEXT("OBJECTIVE  /  목표")));
	Hint->SetColorAndOpacity(FLinearColor(0.63f, 0.67f, 0.64f));
    const auto* Round = ARoundState::Find(GetWorld());
    if (Character && Round && Round->Outcome != ERoundOutcome::Playing)
    {
		PlacePanel(true);
        Section->SetText(FText::FromString(TEXT("ROUND COMPLETE  /  라운드 종료")));
        SetRenderOpacity(1.f);
        SkillSize->SetVisibility(ESlateVisibility::Collapsed);
        Progress->SetPercent(0.f);
        Title->SetText(FText::FromString(Round->Outcome == ERoundOutcome::Victory ? TEXT("팀 승리 — 전원 탈출!") : TEXT("팀 패배 — 더 이상 구조할 수 없습니다")));
        Hint->SetText(FText::FromString(FString::Printf(TEXT("탈출 %d/%d명 | %d초 후 함께 로비 복귀"), Round->EscapedCount, Round->PlayerCount, FMath::Max(0, FMath::CeilToInt(Round->ReturnAt - Character->GetRepairClock())))));
        return;
    }
	AGeneratorActor* Generator = Character ? Character->GetDisplayGenerator() : nullptr;
	if (Generator) { PlacePanel(true); Section->SetText(FText::FromString(TEXT("GENERATOR  /  발전기"))); }
	// 구급상자 치료는 치료하는 쪽과 받는 쪽 모두에게 진행도를 보여줍니다.
	const AMedkitItem* Medkit = nullptr;
	if (Character && Character->IsDowned())
	{
		for (TActorIterator<AMedkitItem> It(GetWorld()); It; ++It)
			if (It->GetReviveTarget() == Character) { Medkit = *It; break; }
	}
	else if (Character && !Character->IsOutOfPlay())
	{
		Medkit = Cast<AMedkitItem>(Character->GetInventory()->GetEquippedItem());
	}
	if (Medkit && (Medkit->GetReviveTarget() || Medkit->FindReviveTarget()))
	{
		PlacePanel(true);
		Section->SetText(FText::FromString(TEXT("RECOVERY  /  구조")));
		const bool bReviving = Medkit->GetReviveTarget() != nullptr;
		SetRenderOpacity(1.f);
		SkillSize->SetVisibility(ESlateVisibility::Collapsed);
		Progress->SetPercent(Medkit->GetReviveProgress());
		Title->SetText(FText::FromString(Character->IsDowned() ? TEXT("치료받는 중")
			: bReviving ? FString::Printf(TEXT("동료 치료 중 %d%%"), FMath::RoundToInt(Medkit->GetReviveProgress() * 100)) : TEXT("기절한 동료")));
		Hint->SetText(FText::FromString(Character->IsDowned() ? TEXT("동료가 구급상자를 쓰고 있습니다")
			: bReviving ? TEXT("좌클릭을 떼거나 멀어지면 중단됩니다") : TEXT("좌클릭 유지: 구급상자로 치료")));
		return;
	}
    // 발전기를 보지 않을 때는 출구 목표와 탈출 결과를 같은 HUD에서 안내합니다.
    if (Character && (Character->IsOutOfPlay() || !IsValid(Generator)))
    {
        AExitGateActor* Exit = nullptr;
        for (TActorIterator<AExitGateActor> It(GetWorld()); It; ++It) { Exit = *It; break; }
        SetRenderOpacity(Exit || Character->IsOutOfPlay() ? 1.f : 0.f);
        SkillSize->SetVisibility(ESlateVisibility::Collapsed);
        if (Character->IsDowned())
        {
            Section->SetText(FText::FromString(TEXT("DOWNED  /  기절")));
            const bool bWiped = Exit && Exit->IsTeamWiped();
            Title->SetText(FText::FromString(bWiped ? TEXT("전원 기절 - 패배") : TEXT("기절했습니다")));
            Hint->SetText(FText::FromString(bWiped ? TEXT("TAB: 메뉴")
                : TEXT("WASD: 느리게 이동 | 동료가 구급상자로 살릴 수 있습니다")));
            Progress->SetPercent(0.f);
        }
        else if (Character->HasEscaped())
        {
            Section->SetText(FText::FromString(TEXT("ESCAPED  /  탈출")));
            Title->SetText(FText::FromString(Exit && Exit->IsEveryoneEscaped() ? TEXT("전원 탈출 성공!") : TEXT("탈출 성공!")));
            Hint->SetText(FText::FromString(Exit ? FString::Printf(TEXT("탈출 %d / %d명 | TAB: 메뉴"), Exit->GetEscapedPlayers(), Exit->GetTotalPlayers()) : TEXT("TAB: 메뉴")));
            Progress->SetPercent(1.f);
        }
        else if (Exit)
        {
            Title->SetText(FText::FromString(FString::Printf(TEXT("발전기 %d / %d 가동"), Exit->GetPoweredCount(), Exit->GetRequiredCount())));
            Hint->SetText(FText::FromString(Exit->IsUnlocked() ? TEXT("출구 해제! EXIT 표지판 앞에서 E: 탈출") : TEXT("모든 발전기를 수리하면 출구가 열립니다")));
            Progress->SetPercent(Exit->GetRequiredCount() > 0 ? float(Exit->GetPoweredCount()) / Exit->GetRequiredCount() : 0.f);
        }
        return;
    }
	// 위젯 전체를 Collapsed하면 Tick도 멈출 수 있어 루트의 투명도만 바꿉니다.
	SetRenderOpacity(IsValid(Generator) ? 1.0f : 0.0f);
	if (!IsValid(Generator)) return;
	const bool bRepairing = Character->GetRepairGenerator() == Generator;
	Progress->SetPercent(Generator->GetRepairProgress());
	Title->SetText(FText::FromString(FString::Printf(TEXT("발전기 %d%%  %s"),
		FMath::RoundToInt(Generator->GetRepairProgress() * 100), Generator->IsPowered() ? TEXT("가동 완료") : bRepairing ? TEXT("수리 중") : TEXT("수리 대기"))));
	const FRepairSkillCheck Check = Character->GetSkillCheck();
	const bool bChecking = bRepairing && Check.bActive;
	SkillSize->SetVisibility(bChecking ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	bDrawCheck = bChecking;
	FString Message = Generator->IsPowered() ? TEXT("발전기가 켜졌습니다") : bRepairing ? TEXT("E: 중단 | 스킬 체크를 기다리세요") : TEXT("E: 수리 시작");
	if (bChecking)
	{
		Message = Character->GetRepairClock() < Check.StartTime ? TEXT("스킬 체크 준비!") : TEXT("SPACE · 표시된 구간에서 누르세요 · 밝은 구간은 보너스");
        GoodStart = Check.GoodStart;
		GoodWidth = Check.GoodWidth;
		GreatWidth = Check.GreatWidth;
		CheckPhase = Check.Duration > 0.f ? FMath::Clamp(float((Character->GetRepairClock() - Check.StartTime) / Check.Duration), 0.f, 1.f) : 0.f;
	}
	else if (bRepairing && Check.Result > 0)
	{
		Hint->SetColorAndOpacity(Check.Result == 3 ? FLinearColor(0.72f, 0.27f, 0.23f) : GreatColor);
		Message = Check.Result == 2 ? TEXT("보너스! +5% | E: 중단") : Check.Result == 1 ? TEXT("성공! | E: 중단") : TEXT("실패! -8% | E: 중단");
	}
	Hint->SetText(FText::FromString(Message));
}
