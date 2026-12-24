#include "Interaction/QuotaScreenWidget.h"
#include "Match/RoundState.h"
#include "MapGen/MapGenDirector.h"
#include "SilentFogStyle.h"
#include "Rendering/DrawElements.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"

const FVector2D UQuotaScreenWidget::DrawSize(1536.0f, 768.0f);

namespace
{
	// 지휘소 상황판처럼 어두운 판에 희게 빛나는 글씨와 선
	const FLinearColor Ink(0.86f, 0.95f, 0.86f);
	const FLinearColor InkDim(0.45f, 0.54f, 0.47f);
	const FLinearColor Rule(0.32f, 0.42f, 0.35f);
	const FLinearColor Glass(0.004f, 0.007f, 0.005f);
	const FLinearColor Warning(1.0f, 0.36f, 0.24f);
	const FLinearColor LampAmber(1.0f, 0.68f, 0.15f);
	const FLinearColor LampGreen(0.3f, 1.0f, 0.4f);
	const FLinearColor LampRed(1.0f, 0.25f, 0.15f);
	const FLinearColor LampOff(0.06f, 0.075f, 0.065f);

	// 표 칸: 왼쪽 내용 칸과 오른쪽 상태 램프 칸, 가로줄 위치
	constexpr float TableL = 36.0f, TableR = 1500.0f, StatusL = 1040.0f;
	constexpr float ContentL = 66.0f, ContentR = 1010.0f;
	constexpr float RowY[] = { 24.0f, 104.0f, 278.0f, 368.0f, 508.0f, 632.0f, 744.0f };

	FString Money(int32 Amount) { return TEXT("$") + FText::AsNumber(Amount).ToString(); }
	FString Clock(float Seconds)
	{
		const int32 Total = FMath::Max(0, FMath::FloorToInt32(Seconds));
		return FString::Printf(TEXT("%02d:%02d"), Total / 60, Total % 60);
	}
}

void UQuotaScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// 시계가 흐르므로 매 틱 다시 그립니다
	Invalidate(EInvalidateWidgetReason::Paint);
}

int32 UQuotaScreenWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& CullingRect,
	FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 L = Super::NativePaint(Args, AllottedGeometry, CullingRect, Out, LayerId, InWidgetStyle, bParentEnabled) + 1;
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	if (Size.X <= 0.0) return L;
	const float K = float(Size.X / DrawSize.X);
	const FLinearColor Tint = InWidgetStyle.GetColorAndOpacityTint();
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	auto Box = [&](FVector2D Pos, FVector2D BoxSize, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeBox(Out, L, AllottedGeometry.ToPaintGeometry(FVector2f(BoxSize * K), FSlateLayoutTransform(FVector2f(Pos * K))), White, ESlateDrawEffect::None, Color * Tint);
	};
	auto Text = [&](const FString& String, FVector2D Pos, int32 FontSize, const FLinearColor& Color, float AlignX = 0.0f, float AlignY = 0.5f, bool bLatin = false)
	{
		const FSlateFontInfo Font = bLatin ? SilentFog::LatinFont(FMath::Max(1, FMath::RoundToInt32(FontSize * K))) : SilentFog::Font(FMath::Max(1, FMath::RoundToInt32(FontSize * K)));
		const FVector2D Measured = Measure->Measure(String, Font);
		const FVector2D At(Pos.X * K - Measured.X * AlignX, Pos.Y * K - Measured.Y * AlignY);
		FSlateDrawElement::MakeText(Out, L + 1, AllottedGeometry.ToPaintGeometry(FVector2f(Measured), FSlateLayoutTransform(FVector2f(At))), String, Font, ESlateDrawEffect::None, Color * Tint);
	};
	// 상태 칸의 사각 램프: 켜지면 둘레에 번진 빛
	auto Lamp = [&](float Y, const FString& Label, const FLinearColor& Color, bool bOn)
	{
		const FVector2D At(StatusL + 34.0f, Y - 20.0f);
		if (bOn) Box(At - FVector2D(10, 10), FVector2D(60, 60), Color * FLinearColor(1, 1, 1, 0.22f));
		Box(At, FVector2D(40, 40), bOn ? Color : LampOff);
		Text(Label, FVector2D(StatusL + 96.0f, Y), 34, bOn ? Ink : InkDim);
	};

	// 유리, 희미한 주사선, 표 선
	Box(FVector2D::ZeroVector, DrawSize, Glass);
	for (int32 Y = 0; Y < DrawSize.Y; Y += 6) Box(FVector2D(0, Y), FVector2D(DrawSize.X, 2), FLinearColor(0.0f, 0.0f, 0.0f, 0.25f));
	const float Top = RowY[0], Bottom = RowY[UE_ARRAY_COUNT(RowY) - 1];
	for (int32 i = 0; i < UE_ARRAY_COUNT(RowY); ++i)
	{
		// 위·헤더·아래 선은 표 전체를 가로지르고, 가운데 칸 선은 왼쪽 내용 칸에만 그어 상태 램프 칸과 겹치지 않게 합니다
		const bool bFullRow = (i == 0 || i == 1 || i == UE_ARRAY_COUNT(RowY) - 1);
		Box(FVector2D(TableL, RowY[i]), FVector2D((bFullRow ? TableR : StatusL) - TableL, 3), Rule);
	}
	for (const float X : { TableL, StatusL, TableR - 3.0f }) Box(FVector2D(X, Top), FVector2D(3, Bottom - Top), Rule);

	const UWorld* World = GetWorld();
	const ARoundState* Round = ARoundState::Find(World);
	Text(TEXT("QUOTA  /  할당량"), FVector2D(ContentL, 64), 38, Ink);
	Text(TEXT("STATUS  /  상태"), FVector2D((StatusL + TableR) * 0.5f, 64), 34, Ink, 0.5f);
	if (!Round)
	{
		Text(TEXT("NO SIGNAL"), FVector2D((TableL + StatusL) * 0.5f, (RowY[1] + Bottom) * 0.5f), 72, InkDim, 0.5f, 0.5f, true);
		return L + 2;
	}
	const float Elapsed = Round->GetElapsedSeconds();
	const bool bBlink = FMath::Fmod(Elapsed, 1.0f) < 0.6f;

	// 판 금액 / 할당량, 초과분
	Text(Money(Round->QuotaProgress), FVector2D(ContentL, 194), 108, Ink, 0.0f, 0.5f, true);
	Text(FString::Printf(TEXT("초과 판매 → 방 금고  +%s"), *Money(Round->SurplusPaid)), FVector2D(ContentR, 142), 28, InkDim, 1.0f);
	Text(TEXT("/ ") + Money(Round->Quota), FVector2D(ContentR, 224), 60, Ink, 1.0f, 0.5f, true);

	// 막대와 퍼센트
	const float Fill = Round->Quota > 0 ? FMath::Clamp(float(Round->QuotaProgress) / Round->Quota, 0.0f, 1.0f) : 1.0f;
	Box(FVector2D(ContentL, 301), FVector2D(740, 44), InkDim * FLinearColor(1, 1, 1, 0.45f));
	Box(FVector2D(ContentL + 6, 307), FVector2D(728 * Fill, 32), Ink);
	Text(FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(Fill * 100.0f)), FVector2D(ContentR, 323), 46, Ink, 1.0f, 0.5f, true);

	// 키카드 단계
	FString Status, Detail;
	switch (Round->KeycardState)
	{
	case EKeycardState::Waiting:
		Status = FString::Printf(TEXT("남은 할당량 %s"), *Money(FMath::Max(0, Round->Quota - Round->QuotaProgress)));
		Detail = TEXT("판매 리프트로 보물을 내려보내세요");
		break;
	case EKeycardState::Coming:
		Status = TEXT("할당량 달성");
		Detail = TEXT("키카드가 판매 리프트로 올라옵니다");
		break;
	case EKeycardState::Delivered:
		Status = TEXT("키카드 지급됨");
		Detail = TEXT("탈출구 제어함에 키카드를 꽂으세요");
		break;
	case EKeycardState::Inserted:
		Status = TEXT("키카드 꽂힘");
		Detail = TEXT("발전기를 모두 켜면 탈출구가 열립니다");
		break;
	}
	Text(Status, FVector2D(ContentL, 412), 42, Ink);
	Text(TEXT("> ") + Detail + (bBlink ? TEXT("_") : TEXT("")), FVector2D(ContentL, 470), 30, Ink);

	// 서브 미션: 한 줄에 둘씩, 더 많으면 6초마다 다음 둘
	if (Round->SubMissions.Num() > 0)
	{
		const int32 Pages = (Round->SubMissions.Num() + 1) / 2;
		const int32 First = (FMath::FloorToInt32(Elapsed / 6.0f) % Pages) * 2;
		for (int32 i = 0; i < 2 && First + i < Round->SubMissions.Num(); ++i)
		{
			const FSubMissionStatus& Mission = Round->SubMissions[First + i];
			const FLinearColor Color = Mission.bDone ? InkDim : Ink;
			const float X = ContentL + i * 480.0f;
			Text(FString::Printf(TEXT("%s %s  %d/%d"), Mission.bDone ? TEXT("[■]") : TEXT("[  ]"), *Mission.Title, Mission.Progress, Mission.Target), FVector2D(X, 550), 28, Color);
			Text(TEXT("보상 +") + Money(Mission.Reward), FVector2D(X + 46, 596), 24, InkDim);
		}
	}
	else
	{
		Text(TEXT("서브 미션 없음"), FVector2D(ContentL, 570), 32, InkDim);
	}

	// 시간 제한
	Text(TEXT("경과 ") + Clock(Elapsed), FVector2D(ContentL, 688), 40, Ink);
	bool bOvertime = false;
	if (const AMapGenDirector* Director = AMapGenDirector::Find(World); Director && Director->OvertimeStart > 0.0f)
	{
		const float Left = Director->OvertimeStart - Elapsed;
		bOvertime = Left <= 0.0f;
		if (!bOvertime) Text(TEXT("괴물 증가까지 ") + Clock(Left), FVector2D(ContentR, 688), 40, Left < 60.0f ? Warning : Ink, 1.0f);
		// 시간이 지나면 깜빡이며 경고합니다
		else if (bBlink) Text(TEXT("괴물이 늘어나는 중"), FVector2D(ContentR, 688), 40, Warning, 1.0f);
	}

	// 상태 램프 넷: 할당량, 키카드, 탈출구 제어함, 괴물 경계
	const EKeycardState Card = Round->KeycardState;
	const float Cell = (Bottom - RowY[1]) / 4.0f;
	auto Mid = [&](int32 Index) { return RowY[1] + Cell * (Index + 0.5f); };
	Lamp(Mid(0), TEXT("할당량"), Card == EKeycardState::Waiting ? LampAmber : LampGreen, true);
	Lamp(Mid(1), TEXT("키카드"), Card == EKeycardState::Coming ? LampAmber : LampGreen, Card == EKeycardState::Delivered || Card == EKeycardState::Inserted || (Card == EKeycardState::Coming && bBlink));
	Lamp(Mid(2), TEXT("탈출구 제어함"), LampGreen, Card == EKeycardState::Inserted);
	Lamp(Mid(3), TEXT("괴물 경계"), bOvertime ? LampRed : LampGreen, !bOvertime || bBlink);
	for (int32 i = 1; i < 4; ++i) Box(FVector2D(StatusL, RowY[1] + Cell * i), FVector2D(TableR - StatusL, 2), Rule * FLinearColor(1, 1, 1, 0.5f));
	return L + 2;
}
