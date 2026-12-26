#include "GeneratorRepairWidget.h"
#include "GeneratorActor.h"
#include "Match/RoundState.h"
#include "ExitGateActor.h"
#include "ChurchAltarActor.h"
#include "EngineUtils.h"
#include "DimhallowCharacter.h"
#include "DimhallowPlayerState.h"
#include "Inventory/InventoryComponent.h"
#include "Items/MedkitItem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "GameFramework/GameStateBase.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "SilentFogStyle.h"
#include "Rendering/DrawElements.h"

namespace GeneratorUI
{
	/** Green ink for a running generator, the same as the lobby's ready mark */
	const FLinearColor OkInk = FLinearColor::FromSRGBColor(FColor(169, 199, 162));
}

TSharedRef<SWidget> UGeneratorRepairWidget::RebuildWidget()
{
	// 모든 것을 NativePaint에서 그리므로 빈 캔버스 하나만 둡니다. 입력은 받지 않습니다.
	WidgetTree->RootWidget = WidgetTree->ConstructWidget<UCanvasPanel>();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	PanelBrush = SilentFog::PanelBrush(0.94f);
	return Super::RebuildWidget();
}

void UGeneratorRepairWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	View = EView::None;
	Keys.Reset();
	bCheck = false;
	PanelProgress = -1.0f;
	Caption.Reset();
	Line.Reset();
	LineColor = SilentFog::Ivory.CopyWithNewOpacity(0.7f);
	const ADimhallowCharacter* Character = Cast<ADimhallowCharacter>(GetOwningPlayerPawn());
	if (!Character) return;
	if (!Character->HasEscaped()) EscapedSeenTime = -1.0;

	// 판이 끝나면 아무것도 띄우지 않고 화면만 까맣게 사라진 뒤 로비 결산 화면이 결과를 보여 줍니다.
	const ARoundState* Round = ARoundState::Find(GetWorld());
	if (Round && Round->Outcome != ERoundOutcome::Playing) return;

	AExitGateActor* Exit = nullptr;
	for (TActorIterator<AExitGateActor> It(GetWorld()); It; ++It) { Exit = *It; break; }

	// 탈출한 사람은 결과를 결산 화면에서 보므로 "탈출 성공" 판·띠 없이 아래쪽 관전 안내만 둡니다.
	// 기절한 채 시간이 다 되어 죽은 사람은 위쪽 띠로 사망과 남은 동료 관전을 알립니다.
	const bool bDead = Character->IsDead() && !Character->HasEscaped();
	if (Character->HasEscaped() || bDead)
	{
		const double Now = GetWorld()->GetTimeSeconds();
		if (EscapedSeenTime < 0.0) EscapedSeenTime = Now;
		const bool bEveryone = !bDead && Exit && Exit->IsEveryoneEscaped();
		View = EView::EscapeBand;
		bBandPanel = bDead;
		Heading = bDead ? TEXT("사망") : bEveryone ? TEXT("전원 탈출") : TEXT("탈출 성공");
		Caption = bDead ? TEXT("Dead") : bEveryone ? TEXT("Everyone escaped") : TEXT("Escaped");
		Team.Reset();
		int32 Escaped = 0;
		if (const AGameStateBase* State = GetWorld()->GetGameState())
		{
			TArray<const ADimhallowPlayerState*> Players;
			for (const APlayerState* Player : State->PlayerArray)
				if (const auto* P = Cast<ADimhallowPlayerState>(Player)) Players.Add(P);
			Players.Sort([](const ADimhallowPlayerState& A, const ADimhallowPlayerState& B) { return A.GetMapNumber() < B.GetMapNumber(); });
			for (const ADimhallowPlayerState* P : Players)
			{
				const EFieldMapPlayerStatus Status = P->GetMapStatus();
				Team.Add(Status == EFieldMapPlayerStatus::Escaped ? 1 : Status == EFieldMapPlayerStatus::Downed ? 2 : 0);
				Escaped += Status == EFieldMapPlayerStatus::Escaped ? 1 : 0;
			}
			// 내 상태는 복제를 기다리지 않고 바로 탈출로 칩니다.
			if (const auto* Mine = bDead ? nullptr : Character->GetPlayerState<ADimhallowPlayerState>())
			{
				const int32 Index = Players.IndexOfByKey(Mine);
				if (Team.IsValidIndex(Index) && Team[Index] != 1) { Team[Index] = 1; ++Escaped; }
			}
		}
		// 전원 탈출이면 남은 사람 안내 없이 제목과 팀원 칸만 둡니다.
		if (!bEveryone)
		{
			Line = FString::Printf(TEXT("탈출 %d / %d명 · 남은 동료가 탈출하거나 쓰러질 때까지 관전합니다"), Escaped, Team.Num());
			Keys.Add({ TEXT("좌클릭"), TEXT("다음 동료 관전") });
		}
		Keys.Add({ TEXT("TAB"), TEXT("메뉴") });
		const ADimhallowCharacter* Target = Character->GetSpectateTarget();
		const auto* TargetState = Target ? Target->GetPlayerState<ADimhallowPlayerState>() : nullptr;
		SpectatedNumber = TargetState ? TargetState->GetMapNumber() : 0;
		// 동료가 내 유골함을 제단에 올렸으면 돌아올 때까지 남은 시간을 알려 줍니다.
		float Returning = -1.f;
		for (TActorIterator<AChurchAltarActor> It(GetWorld()); bDead && It; ++It)
			if (It->GetReturning() == Character) Returning = It->GetRemaining();
		if (Returning >= 0.f) Line = FString::Printf(TEXT("동료가 제단에 유골함을 올렸습니다 · %d초 뒤 부활"), FMath::CeilToInt(Returning));
		else if (View == EView::EscapeBand) Line = bDead ? FString::Printf(TEXT("남은 동료를 관전합니다 · 탈출 %d / %d명"), Escaped, Team.Num())
			: FString::Printf(TEXT("탈출 %d / %d명"), Escaped, Team.Num());
		return;
	}

	// 구급상자 치료는 조준점 둘레 원으로, 치료하는 쪽과 받는 쪽 모두에게 보여 줍니다.
	const AMedkitItem* Medkit = nullptr;
	if (Character->IsDowned())
	{
		for (TActorIterator<AMedkitItem> It(GetWorld()); It; ++It)
			if (It->GetReviveTarget() == Character) { Medkit = *It; break; }
	}
	else if (!Character->IsOutOfPlay())
	{
		Medkit = Cast<AMedkitItem>(Character->GetInventory()->GetEquippedItem());
	}
	if (Medkit && (Medkit->GetReviveTarget() || Medkit->FindReviveTarget()))
	{
		View = EView::Ring;
		const bool bReviving = Medkit->GetReviveTarget() != nullptr;
		RingProgress = bReviving ? Medkit->GetReviveProgress() : 0.0f;
		RingColor = SilentFog::Ember;
		RingTitleColor = SilentFog::Ivory;
		const bool bSelf = bReviving && Medkit->GetReviveTarget() == Medkit->GetHolder();
		RingTitle = bSelf ? TEXT("스스로 치료 중") : Character->IsDowned() ? TEXT("치료받는 중") : bReviving ? TEXT("동료 치료 중") : TEXT("기절한 동료");
		RingValue = bReviving ? FString::Printf(TEXT("%d%%"), FMath::RoundToInt(RingProgress * 100)) : FString();
		if (bSelf) Keys.Add({ TEXT("좌클릭"), TEXT("떼면 중단") });
		else if (Character->IsDowned()) Keys.Add({ FString(), TEXT("동료가 구급상자를 쓰고 있습니다") });
		else if (bReviving) Keys.Add({ TEXT("좌클릭"), TEXT("떼거나 멀어지면 중단") });
		else Keys.Add({ TEXT("좌클릭 유지"), TEXT("구급상자로 치료") });
		return;
	}

	// 기절: 아래쪽 판에 안내합니다.
	if (Character->IsDowned())
	{
		View = EView::Panel;
		const bool bWiped = Exit && Exit->IsTeamWiped();
		Heading = bWiped ? TEXT("전원 기절") : TEXT("기절");
		Caption = TEXT("Down");
		Line = bWiped ? TEXT("더 이상 구조할 동료가 없습니다") : TEXT("동료가 구급상자로 살릴 수 있습니다");
		LineColor = bWiped ? SilentFog::RedInk : LineColor;
		// 구조되지 않으면 죽기까지 남은 시간. 판 아래 막대가 그만큼 줄어듭니다.
		const float Remaining = Character->GetBleedOutRemaining();
		if (!bWiped && Remaining >= 0.f)
		{
			const int32 Seconds = FMath::CeilToInt(Remaining);
			Line = FString::Printf(TEXT("동료가 구급상자로 살릴 수 있습니다 · %d:%02d 뒤 사망"), Seconds / 60, Seconds % 60);
			PanelProgress = FMath::Clamp(Remaining / FMath::Max(Character->GetBleedOutTime(), 0.01f), 0.f, 0.999f);
		}
		// 구급상자를 가지고 있으면 스스로 일어날 수 있습니다. 손에 들고 있어야 씁니다
		if (Character->CanReviveSelf())
		{
			Line = Line.Replace(TEXT("동료가 구급상자로 살릴 수 있습니다"), TEXT("구급상자로 스스로 일어날 수 있습니다"));
			if (Cast<AMedkitItem>(Character->GetInventory()->GetEquippedItem())) Keys.Add({ TEXT("좌클릭 유지"), TEXT("나에게 구급상자 쓰기") });
			else Keys.Add({ TEXT("숫자 키"), TEXT("구급상자 들기") });
		}
		if (!bWiped) Keys.Add({ TEXT("WASD"), TEXT("느리게 기어가기") });
		// 스페이스바(또는 E)를 누르고 있는 동안 판 아래 막대가 포기 진행도로 바뀝니다
		const float GiveUp = Character->GetGiveUpProgress();
		if (GiveUp >= 0.f)
		{
			Line = TEXT("포기하는 중... 손을 떼면 취소됩니다");
			LineColor = SilentFog::RedInk;
			PanelProgress = FMath::Min(GiveUp, 0.999f);
		}
		Keys.Add({ TEXT("SPACE 길게"), TEXT("포기하기 (바로 사망)") });
		Keys.Add({ TEXT("TAB"), TEXT("메뉴") });
		return;
	}

	// 발전기: 조준점 둘레 원이 수리한 만큼 차오르고, 스킬 체크는 원 위의 밝은 호와 도는 바늘입니다.
	AGeneratorActor* Generator = Character->GetDisplayGenerator();
	if (IsValid(Generator))
	{
		View = EView::Ring;
		const bool bRepairing = Character->GetRepairGenerator() == Generator;
		RingProgress = Generator->GetRepairProgress();
		RingColor = Generator->IsPowered() ? GeneratorUI::OkInk : SilentFog::Ember;
		RingTitleColor = SilentFog::Ivory;
		RingTitle = Generator->IsPowered() ? TEXT("발전기 가동") : TEXT("발전기");
		RingValue = FString::Printf(TEXT("%d%%"), FMath::RoundToInt(RingProgress * 100));
		const FRepairSkillCheck Check = Character->GetSkillCheck();
		bCheck = bRepairing && Check.bActive;
		if (Generator->IsPowered()) Keys.Add({ FString(), TEXT("켜졌습니다 · 다른 발전기를 찾으세요") });
		else if (bCheck)
		{
			GoodStart = Check.GoodStart;
			GoodWidth = Check.GoodWidth;
			GreatWidth = Check.GreatWidth;
			const double Clock = Character->GetRepairClock();
			CheckPhase = Check.Duration > 0.f ? FMath::Clamp(float((Clock - Check.StartTime) / Check.Duration), 0.f, 1.f) : 0.f;
			Keys.Add({ TEXT("SPACE"), Clock < Check.StartTime ? TEXT("준비!") : TEXT("바늘이 밝은 호 안에 있을 때") });
		}
		else if (bRepairing && Check.Result > 0)
		{
			// 결과는 다음 체크까지 원 아래 제목 자리에 남깁니다. 실패는 붉은 잉크입니다.
			RingTitle = Check.Result == 2 ? TEXT("보너스 +5%") : Check.Result == 1 ? TEXT("성공") : TEXT("실패 -8%");
			RingTitleColor = Check.Result == 3 ? SilentFog::RedInk : SilentFog::Ember;
			RingValue.Reset();
			if (Check.Result == 3) RingColor = SilentFog::RedInk;
			Keys.Add({ TEXT("E"), TEXT("그만두기") });
		}
		else if (bRepairing) Keys.Add({ TEXT("E"), TEXT("그만두기") });
		// 배터리를 넣기 전에는 고칠 수 없으므로 키 없이 알려 줍니다
		else if (!Generator->HasBattery()) Keys.Add({ FString(), TEXT("배터리를 넣으세요") });
		else if (const UInventoryComponent* Held = Character->FindComponentByClass<UInventoryComponent>(); Held && Held->IsHoldingHeavyItem()) Keys.Add({ FString(), TEXT("배터리를 내려놓아야 고칠 수 있습니다") });
		else Keys.Add({ TEXT("E"), TEXT("수리 시작") });
		return;
	}

	// 다른 일이 없을 때는 아래쪽 판을 띄우지 않습니다. 출구가 열렸을 때만 알립니다.
	if (Exit && Exit->IsUnlocked())
	{
		View = EView::Panel;
		Heading = TEXT("출구 열림");
		Caption = TEXT("Exit open");
		Line = TEXT("키카드를 꽂았습니다 · 출구 리프트로 가세요");
		PanelProgress = 1.0f;
	}
}

int32 UGeneratorRepairWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry,
	const FSlateRect& CullingRect, FSlateWindowElementList& Elements, int32 Layer,
	const FWidgetStyle& Style, bool bEnabled) const
{
	int32 L = Super::NativePaint(Args, Geometry, CullingRect, Elements, Layer, Style, bEnabled) + 1;
	if (View == EView::None) return L;
	const FVector2D Size = Geometry.GetLocalSize();
	const FLinearColor Tint = Style.GetColorAndOpacityTint();
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FLinearColor Shadow(0, 0, 0, 0.85f);

	auto Lines = [&](const TArray<FVector2D>& Points, const FLinearColor& Color, float Thickness)
	{
		if (Points.Num() >= 2) FSlateDrawElement::MakeLines(Elements, L, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color * Tint, true, Thickness);
	};
	auto Box = [&](const FVector2D& Pos, const FVector2D& BoxSize, const FSlateBrush* Brush, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeBox(Elements, L, Geometry.ToPaintGeometry(BoxSize, FSlateLayoutTransform(Pos)), Brush, ESlateDrawEffect::None, Color * Tint);
	};
	// Text with a soft drop shadow, placed by its top-left corner. Returns its size
	auto Text = [&](const FString& String, const FVector2D& TopLeft, const FSlateFontInfo& Font, const FLinearColor& Color)
	{
		const FVector2D TextSize = Measure->Measure(String, Font);
		FSlateDrawElement::MakeText(Elements, L, Geometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(TopLeft + FVector2D(1, 1))), String, Font, ESlateDrawEffect::None, Shadow * Tint);
		FSlateDrawElement::MakeText(Elements, L + 1, Geometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(TopLeft)), String, Font, ESlateDrawEffect::None, Color * Tint);
		return TextSize;
	};
	auto Arc = [](const FVector2D& C, double R, double From, double To)
	{
		// Angles in turns (0..1), clockwise from the top
		TArray<FVector2D> P;
		const int32 Steps = FMath::Max(2, FMath::CeilToInt(64 * (To - From)));
		for (int32 i = 0; i <= Steps; ++i) { const double A = (From + (To - From) * i / Steps) * 2 * PI; P.Add(C + FVector2D(FMath::Sin(A), -FMath::Cos(A)) * R); }
		return P;
	};
	// Key hints in a row: each key in a thin box, its action beside it. Centred on CentreX
	auto KeyRow = [&](const TArray<FKeyHint>& Row, double CentreX, double Y, const FSlateFontInfo& Font)
	{
		const double Gap = 18, Pad = 6;
		double Total = 0;
		TArray<FVector2D> KeySizes, TextSizes;
		for (const FKeyHint& K : Row)
		{
			KeySizes.Add(K.Key.IsEmpty() ? FVector2D::ZeroVector : Measure->Measure(K.Key, Font) + FVector2D(Pad * 2, 2));
			TextSizes.Add(Measure->Measure(K.Text, Font));
			Total += KeySizes.Last().X + (K.Key.IsEmpty() ? 0 : 8) + TextSizes.Last().X;
		}
		Total += Gap * FMath::Max(0, Row.Num() - 1);
		double X = CentreX - Total / 2;
		for (int32 i = 0; i < Row.Num(); ++i)
		{
			if (!Row[i].Key.IsEmpty())
			{
				const FVector2D K = KeySizes[i];
				Lines({ FVector2D(X, Y), FVector2D(X + K.X, Y), FVector2D(X + K.X, Y + K.Y), FVector2D(X, Y + K.Y), FVector2D(X, Y) }, SilentFog::Ivory.CopyWithNewOpacity(0.8f), 1.0f);
				Text(Row[i].Key, FVector2D(X + Pad, Y + 1), Font, SilentFog::Ivory);
				X += K.X + 8;
			}
			Text(Row[i].Text, FVector2D(X, Y + 1), Font, SilentFog::Ivory.CopyWithNewOpacity(0.8f));
			X += TextSizes[i].X + Gap;
		}
	};
	// Dark panel with the corner marks of the settings window
	auto Panel = [&](const FVector2D& Pos, const FVector2D& PanelSize, float Mark)
	{
		Box(Pos, PanelSize, &PanelBrush, SilentFog::Ink.CopyWithNewOpacity(0.94f));
		SilentFog::DrawCornerMarks(Elements, L + 1, Geometry, Pos - FVector2D(5, 5), PanelSize + FVector2D(10, 10), Mark, SilentFog::Ember * Tint);
	};
	// Heading with its English caption beside it, centred or from the left, and the scratched underline under it
	auto HeadingRow = [&](const FString& Title, const FString& Cap, const FVector2D& At, int32 TitleSize, int32 CapSize, int32 Spacing, bool bCentred, float UnderlineWidth)
	{
		FSlateFontInfo TitleFont = SilentFog::Font(TitleSize); TitleFont.LetterSpacing = Spacing;
		FSlateFontInfo CapFont = SilentFog::LatinFont(CapSize); CapFont.LetterSpacing = 60;
		const FVector2D T = Measure->Measure(Title, TitleFont), C = Cap.IsEmpty() ? FVector2D::ZeroVector : Measure->Measure(Cap, CapFont);
		const double Width = T.X + (Cap.IsEmpty() ? 0 : 12 + C.X);
		const double X = bCentred ? At.X - Width / 2 : At.X;
		Text(Title, FVector2D(X, At.Y), TitleFont, FLinearColor(0.92f, 0.91f, 0.87f));
		if (!Cap.IsEmpty()) Text(Cap, FVector2D(X + T.X + 12, At.Y + T.Y - C.Y - 2), CapFont, SilentFog::Ember.CopyWithNewOpacity(0.6f));
		const double UnderX = bCentred ? At.X - UnderlineWidth / 2 : X;
		SilentFog::DrawScratchUnderline(Elements, L + 1, Geometry, FVector2D(UnderX, At.Y + T.Y + 3), UnderlineWidth, SilentFog::Ember * Tint);
		return T.Y + 14;
	};

	const FVector2D Centre = Size * 0.5;
	switch (View)
	{
	case EView::Ring:
	{
		const double R = RingRadius;
		// 밝은 연기·조명 앞에서도 보이도록 원 밑에 어두운 띠를 깔고, 선은 그 위에 긋습니다.
		const double W = CheckArcWidth;
		Lines(Arc(Centre, R, 0, 1), SilentFog::Ink.CopyWithNewOpacity(0.7f), W * 1.5);
		Lines(Arc(Centre, R, 0, 1), SilentFog::Ivory.CopyWithNewOpacity(0.25f), W * 0.3);
		if (RingProgress > 0.0f) Lines(Arc(Centre, R, 0, FMath::Min(RingProgress, 0.9999f)), RingColor, W * 0.3);
		if (bCheck)
		{
			// 판정 구간은 발전기의 주황 조명에 묻히지 않게 차가운 색으로, 검은 테두리를 두르고 굵게 칠합니다.
			// 바늘이 구간에 들어오면 더 밝아지고 바깥에 고리가 한 번 뜹니다. 끝의 보너스 구간은 흰색입니다.
			const bool bInside = CheckPhase >= GoodStart && CheckPhase <= GoodStart + GoodWidth;
			Lines(Arc(Centre, R, GoodStart, GoodStart + GoodWidth), FLinearColor::Black, W + 5);
			Lines(Arc(Centre, R, GoodStart, GoodStart + GoodWidth), bInside ? CheckHotColor : CheckColor, W);
			Lines(Arc(Centre, R, GoodStart + GoodWidth - GreatWidth, GoodStart + GoodWidth), CheckGreatColor, W);
			if (bInside) Lines(Arc(Centre, R + W * 1.8, 0, 1), CheckHotColor.CopyWithNewOpacity(0.6f), 2.0f);

			// 바늘: 검은 외곽선 위에 흰 선, 끝에는 바깥을 향한 삼각형
			const double A = CheckPhase * 2 * PI;
			const FVector2D Dir(FMath::Sin(A), -FMath::Cos(A)), Side(-Dir.Y, Dir.X);
			const FVector2D From = Centre + Dir * (R - W * 1.7), To = Centre + Dir * (R + W * 1.1);
			Lines({ From, To }, FLinearColor::Black, W * 0.55);
			Lines({ From, To }, FLinearColor::White, W * 0.27);
			const FVector2D Tip = Centre + Dir * (R + W * 1.25);
			const double S = W * 0.55;
			Lines({ Tip + Dir * S * 1.4, Tip + Side * S, Tip - Side * S, Tip + Dir * S * 1.4 }, FLinearColor::Black, 4.0f);
			for (double F = 0; F <= 1.0; F += 0.2) Lines({ Tip + Dir * S * 1.4, Tip + Side * S * (1 - 2 * F) }, FLinearColor::White, 2.0f);
		}
		// 원 아래: 제목과 값, 그 아래 키 안내. 밝은 곳에서도 읽히게 옅은 어두운 판을 깝니다.
		FSlateFontInfo TitleFont = SilentFog::Font(17); TitleFont.LetterSpacing = 80;
		const FSlateFontInfo ValueFont = SilentFog::LatinFont(21), KeyFont = SilentFog::Font(14);
		const FVector2D T = Measure->Measure(RingTitle, TitleFont), V = RingValue.IsEmpty() ? FVector2D::ZeroVector : Measure->Measure(RingValue, ValueFont);
		const double Width = T.X + (RingValue.IsEmpty() ? 0 : 8 + V.X), Y = Centre.Y + R + 16;
		double KeysWidth = 0;
		for (const FKeyHint& K : Keys) KeysWidth += (K.Key.IsEmpty() ? 0 : Measure->Measure(K.Key, KeyFont).X + 20) + Measure->Measure(K.Text, KeyFont).X + 18;
		const double PlateW = FMath::Max(Width, KeysWidth) + 36;
		Box(FVector2D(Centre.X - PlateW / 2, Y - 8), FVector2D(PlateW, 70), &PanelBrush, SilentFog::Ink.CopyWithNewOpacity(0.62f));
		Text(RingTitle, FVector2D(Centre.X - Width / 2, Y), TitleFont, RingTitleColor);
		if (!RingValue.IsEmpty()) Text(RingValue, FVector2D(Centre.X - Width / 2 + T.X + 8, Y + T.Y - V.Y), ValueFont, SilentFog::Ember);
		KeyRow(Keys, Centre.X, Y + 32, KeyFont);
		break;
	}
	case EView::Panel:
	{
		// 조작 안내가 길면 판도 그만큼 넓힙니다
		double KeysWidth = 0;
		for (const FKeyHint& K : Keys) KeysWidth += (K.Key.IsEmpty() ? 0 : Measure->Measure(K.Key, SilentFog::Font(13)).X + 20) + Measure->Measure(K.Text, SilentFog::Font(13)).X + 18;
		const double W = FMath::Max(460.0, KeysWidth + 38), H = 104 + (PanelProgress >= 0 ? 14 : 0) + (Keys.Num() > 0 ? 30 : 0);
		const FVector2D Pos(Centre.X - W / 2, Size.Y - 48 - H);
		Panel(Pos, FVector2D(W, H), 13);
		double Y = Pos.Y + 18;
		Y += HeadingRow(Heading, Caption, FVector2D(Pos.X + 28, Y), 21, 16, 60, false, 110);
		if (PanelProgress >= 0)
		{
			const double X0 = Pos.X + 28, X1 = Pos.X + W - 28;
			Lines({ FVector2D(X0, Y + 4), FVector2D(X1, Y + 4) }, SilentFog::Ivory.CopyWithNewOpacity(0.25f), 1.0f);
			Box(FVector2D(X0, Y + 2), FVector2D((X1 - X0) * PanelProgress, 4), White, PanelProgress >= 1 ? GeneratorUI::OkInk : SilentFog::Ember);
			Y += 14;
		}
		Text(Line, FVector2D(Pos.X + 28, Y), SilentFog::Font(14), LineColor);
		if (Keys.Num() > 0) KeyRow(Keys, Centre.X, Y + 28, SilentFog::Font(13));
		break;
	}
	case EView::EscapeCard:
	case EView::RoundEnd:
	{
		// 화면을 어둡게 덮고 가운데에 판을 띄웁니다. 판이 끝난 뒤에는 제목만 남기고 화면이 까맣게 사라집니다.
		Box(FVector2D::ZeroVector, Size, White, FLinearColor(0.02f, 0.03f, 0.03f, 0.55f));
		const bool bEnd = View == EView::RoundEnd;
		const double W = 520, H = bEnd ? 140 : 250 - (Line.IsEmpty() ? 26 : 0);
		const FVector2D Pos(Centre.X - W / 2, Size.Y * 0.46 - H / 2);
		Panel(Pos, FVector2D(W, H), 16);
		double Y = Pos.Y + 30;
		Y += HeadingRow(Heading, Caption, FVector2D(Centre.X, Y), 34, 19, 300, true, 170) + 6;
		if (bEnd) break;
		// 팀원 칸: 탈출은 양피지색, 기절은 붉은 잉크, 아직 밖에 있는 사람은 흐린 칸
		const double Cell = 34, Gap = 10, RowW = Team.Num() * Cell + FMath::Max(0, Team.Num() - 1) * Gap;
		for (int32 i = 0; i < Team.Num(); ++i)
		{
			const FVector2D C(Centre.X - RowW / 2 + i * (Cell + Gap), Y);
			const FLinearColor Ink = Team[i] == 1 ? SilentFog::Ember : Team[i] == 2 ? SilentFog::RedInk : SilentFog::Ivory.CopyWithNewOpacity(0.4f);
			if (Team[i] == 1) Box(C, FVector2D(Cell, Cell), White, SilentFog::Ember.CopyWithNewOpacity(0.08f));
			Lines({ C, C + FVector2D(Cell, 0), C + FVector2D(Cell, Cell), C + FVector2D(0, Cell), C }, Ink.CopyWithNewOpacity(Team[i] == 0 ? 0.45f : 0.8f), 1.0f);
			const FSlateFontInfo NumFont = SilentFog::LatinFont(17);
			const FString Num = FString::FromInt(i + 1);
			const FVector2D N = Measure->Measure(Num, NumFont);
			Text(Num, C + (FVector2D(Cell, Cell) - N) * 0.5, NumFont, Ink);
		}
		Y += Cell + 18;
		if (!Line.IsEmpty())
		{
			const FSlateFontInfo LineFont = SilentFog::Font(14);
			const FVector2D Ls = Measure->Measure(Line, LineFont);
			Text(Line, FVector2D(Centre.X - Ls.X / 2, Y), LineFont, LineColor);
			Y += 26;
		}
		KeyRow(Keys, Centre.X, Y + 4, SilentFog::Font(13));
		break;
	}
	case EView::EscapeBand:
	{
		// 관전 중: 아래쪽 관전 안내. 죽은 사람만 위쪽 작은 띠로 사망을 알립니다(탈출은 결산 화면에서 보여 줍니다).
		if (bBandPanel)
		{
			FSlateFontInfo TitleFont = SilentFog::Font(18); TitleFont.LetterSpacing = 180;
			const FSlateFontInfo CapFont = SilentFog::LatinFont(16), LineFont = SilentFog::Font(13);
			const FVector2D T = Measure->Measure(Heading, TitleFont), C = Measure->Measure(Caption, CapFont), Ls = Measure->Measure(Line, LineFont);
			const double W = 52 + T.X + 12 + C.X + 16 + Ls.X, H = T.Y + 20;
			const FVector2D Pos(Centre.X - W / 2, 40);
			Panel(Pos, FVector2D(W, H), 10);
			double X = Pos.X + 26;
			Text(Heading, FVector2D(X, Pos.Y + 10), TitleFont, FLinearColor(0.92f, 0.91f, 0.87f)); X += T.X + 12;
			Text(Caption, FVector2D(X, Pos.Y + 10 + T.Y - C.Y - 2), CapFont, SilentFog::Ember.CopyWithNewOpacity(0.6f)); X += C.X + 16;
			Text(Line, FVector2D(X, Pos.Y + 10 + T.Y - Ls.Y - 2), LineFont, SilentFog::Ivory.CopyWithNewOpacity(0.6f));
		}
		TArray<FKeyHint> Bottom;
		if (SpectatedNumber > 0) Bottom.Add({ FString(), FString::Printf(TEXT("%d번 관전 중"), SpectatedNumber) });
		Bottom.Append(Keys);
		KeyRow(Bottom, Centre.X, Size.Y - 64, SilentFog::Font(14));
		break;
	}
	default: break;
	}
	return L + 2;
}
