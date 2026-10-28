#include "GeneratorRepairWidget.h"
#include "GeneratorActor.h"
#include "ExitGateActor.h"
#include "EngineUtils.h"
#include "Match/RoundState.h"
#include "gogamesoCharacter.h"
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
    const ARoundState* Round = ARoundState::Find(GetWorld());
    if (Character && ((Round && Round->Outcome != ERoundOutcome::Playing) || Character->IsDowned() || Character->IsEliminated()))
    {
        SetRenderOpacity(1.f);
        SkillCanvas->SetVisibility(ESlateVisibility::Hidden);
        Progress->SetPercent(0.f);
        if (Round && Round->Outcome != ERoundOutcome::Playing)
        {
            Title->SetText(FText::FromString(Round->Outcome == ERoundOutcome::Victory ? TEXT("팀 승리 — 전원 탈출!") : TEXT("팀 패배 — 더 이상 구조할 수 없습니다")));
            Hint->SetText(FText::FromString(FString::Printf(TEXT("탈출 %d/%d명 | %d초 후 함께 로비 복귀"), Round->EscapedCount, Round->PlayerCount, FMath::Max(0, FMath::CeilToInt(Round->ReturnAt - Character->GetRepairClock())))));
        }
        else if (Character->IsDowned())
        {
            Title->SetText(FText::FromString(TEXT("기절 — 동료의 구조를 기다리세요")));
            Hint->SetText(FText::FromString(FString::Printf(TEXT("%d초 후 관전 | 동료가 가까이서 E: 부활"), FMath::Max(0, FMath::CeilToInt(Character->GetBleedOutAt() - Character->GetRepairClock())))));
        }
        else
        {
            Title->SetText(FText::FromString(TEXT("탈락 — 동료 관전 중")));
            Hint->SetText(FText::FromString(TEXT("]: 다음 동료 | TAB: 메뉴")));
        }
        return;
    }
	AGeneratorActor* Generator = Character ? Character->GetDisplayGenerator() : nullptr;
    // 발전기를 보지 않을 때는 출구 목표와 탈출 결과를 같은 HUD에서 안내합니다.
    if (Character && (Character->HasEscaped() || !IsValid(Generator)))
    {
        AExitGateActor* Exit = nullptr;
        for (TActorIterator<AExitGateActor> It(GetWorld()); It; ++It) { Exit = *It; break; }
        SetRenderOpacity(Exit || Character->HasEscaped() ? 1.f : 0.f);
        SkillCanvas->SetVisibility(ESlateVisibility::Hidden);
        if (Character->HasEscaped())
        {
            Title->SetText(FText::FromString(Exit && Exit->IsEveryoneEscaped() ? TEXT("전원 탈출 성공!") : TEXT("탈출 성공!")));
            Hint->SetText(FText::FromString(Exit ? FString::Printf(TEXT("탈출 %d / %d명 | ]: 관전 전환 | TAB: 메뉴"), Exit->GetEscapedPlayers(), Exit->GetTotalPlayers()) : TEXT("TAB: 메뉴")));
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
