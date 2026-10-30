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

TSharedRef<SWidget> UGeneratorRepairWidget::RebuildWidget()
{

	// 컨트롤러에서 한 번 생성하고 매 프레임 값만 갱신합니다.
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>();
	Panel->SetBrushColor(FLinearColor(0.015f, 0.02f, 0.03f, 0.94f));
	Panel->SetPadding(FMargin(18));
	UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Panel);
	CanvasSlot->SetAnchors(FAnchors(0.5f, 0.70f));
	CanvasSlot->SetAlignment(FVector2D(0.5f, 0));
	CanvasSlot->SetAutoSize(true);
	UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>();
	Panel->SetContent(Rows);
	Title = WidgetTree->ConstructWidget<UTextBlock>();
	Rows->AddChildToVerticalBox(Title);
	Progress = WidgetTree->ConstructWidget<UProgressBar>();
	Progress->SetFillColorAndOpacity(FLinearColor(0.15f, 0.7f, 0.9f));
	USizeBox* ProgressSize = WidgetTree->ConstructWidget<USizeBox>();
	ProgressSize->SetWidthOverride(440); ProgressSize->SetHeightOverride(20);
	ProgressSize->SetContent(Progress); Rows->AddChildToVerticalBox(ProgressSize);
	Hint = WidgetTree->ConstructWidget<UTextBlock>();
	Rows->AddChildToVerticalBox(Hint);
	USizeBox* SkillSize = WidgetTree->ConstructWidget<USizeBox>();
	SkillSize->SetWidthOverride(440); SkillSize->SetHeightOverride(34);
	SkillCanvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	SkillSize->SetContent(SkillCanvas); Rows->AddChildToVerticalBox(SkillSize);
	auto AddBar = [this](FLinearColor Color, float X, float Width)
	{
		UImage* Bar = WidgetTree->ConstructWidget<UImage>();
		Bar->SetColorAndOpacity(Color);
		UCanvasPanelSlot* BarSlot = SkillCanvas->AddChildToCanvas(Bar);
		BarSlot->SetPosition(FVector2D(X, 5)); BarSlot->SetSize(FVector2D(Width, 24));
		return Bar;
	};
	AddBar(FLinearColor(0.12f, 0.14f, 0.17f), 0, 440);
	GoodZone = AddBar(GoodColor, 0, 1);
	GreatZone = AddBar(GreatColor, 0, 1);
	Needle = AddBar(FLinearColor::White, 0, 3);
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

void UGeneratorRepairWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	const AgogamesoCharacter* Character = Cast<AgogamesoCharacter>(GetOwningPlayerPawn());
	// Keep idle objectives away from the inventory; active interactions remain central.
	auto PlacePanel = [this](bool bCentral)
	{
		if (auto* PanelSlot = Cast<UCanvasPanelSlot>(Title->GetParent()->GetParent()->Slot))
		{
			PanelSlot->SetAnchors(bCentral ? FAnchors(0.5f, 0.52f) : FAnchors(0.f, 0.f));
			PanelSlot->SetAlignment(bCentral ? FVector2D(0.5f, 0.f) : FVector2D::ZeroVector);
			PanelSlot->SetPosition(bCentral ? FVector2D::ZeroVector : FVector2D(32.f, 32.f));
		}
	};
	PlacePanel(false);
    const auto* Round = ARoundState::Find(GetWorld());
    if (Character && Round && Round->Outcome != ERoundOutcome::Playing)
    {
		PlacePanel(true);
        SetRenderOpacity(1.f);
        SkillCanvas->SetVisibility(ESlateVisibility::Hidden);
        Progress->SetPercent(0.f);
        Title->SetText(FText::FromString(Round->Outcome == ERoundOutcome::Victory ? TEXT("팀 승리 — 전원 탈출!") : TEXT("팀 패배 — 더 이상 구조할 수 없습니다")));
        Hint->SetText(FText::FromString(FString::Printf(TEXT("탈출 %d/%d명 | %d초 후 함께 로비 복귀"), Round->EscapedCount, Round->PlayerCount, FMath::Max(0, FMath::CeilToInt(Round->ReturnAt - Character->GetRepairClock())))));
        return;
    }
	AGeneratorActor* Generator = Character ? Character->GetDisplayGenerator() : nullptr;
	if (Generator) PlacePanel(true);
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
		const bool bReviving = Medkit->GetReviveTarget() != nullptr;
		SetRenderOpacity(1.f);
		SkillCanvas->SetVisibility(ESlateVisibility::Hidden);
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
        SkillCanvas->SetVisibility(ESlateVisibility::Hidden);
        if (Character->IsDowned())
        {
            const bool bWiped = Exit && Exit->IsTeamWiped();
            Title->SetText(FText::FromString(bWiped ? TEXT("전원 기절 - 패배") : TEXT("기절했습니다")));
            Hint->SetText(FText::FromString(bWiped ? TEXT("TAB: 메뉴")
                : TEXT("WASD: 느리게 이동 | 동료가 구급상자로 살릴 수 있습니다")));
            Progress->SetPercent(0.f);
        }
        else if (Character->HasEscaped())
        {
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
	SkillCanvas->SetVisibility(bChecking ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	FString Message = Generator->IsPowered() ? TEXT("발전기가 켜졌습니다") : bRepairing ? TEXT("E: 중단 | 스킬 체크를 기다리세요") : TEXT("E: 수리 시작");
	if (bChecking)
	{
		Message = Character->GetRepairClock() < Check.StartTime ? TEXT("스킬 체크 준비!") : TEXT("SPACE  초록: 성공 / 노랑: 보너스");
		auto SetZone = [](UImage* Bar, float Start, float Width)
		{
			UCanvasPanelSlot* CanvasSlot = CastChecked<UCanvasPanelSlot>(Bar->Slot);
			CanvasSlot->SetPosition(FVector2D(Start * 440, 5)); CanvasSlot->SetSize(FVector2D(Width * 440, 24));
		};
		SetZone(GoodZone, Check.GoodStart, Check.GoodWidth);
		SetZone(GreatZone, Check.GoodStart + Check.GoodWidth - Check.GreatWidth, Check.GreatWidth);
		const float Phase = FMath::Clamp(float((Character->GetRepairClock() - Check.StartTime) / Check.Duration), 0.0f, 1.0f);
		CastChecked<UCanvasPanelSlot>(Needle->Slot)->SetPosition(FVector2D(Phase * 437, 5));
	}
	else if (bRepairing && Check.Result > 0)
	{
		Message = Check.Result == 2 ? TEXT("보너스! +5% | E: 중단") : Check.Result == 1 ? TEXT("성공! | E: 중단") : TEXT("실패! -8% | E: 중단");
	}
	Hint->SetText(FText::FromString(Message));
}
