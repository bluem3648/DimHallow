#include "Interaction/QuotaScreenWidget.h"
#include "Shop/ShopSettings.h"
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
	const int32 QuotaRounds = UShopSettings::Get()->QuotaRounds;
	Text(TEXT("QUOTA  /  할당량"), FVector2D(ContentL, 64), 38, Ink);
	if (Round) Text(FString::Printf(TEXT("%d판 중 %d번째"), QuotaRounds, Round->QuotaRound), FVector2D(ContentR, 68), 34,
		Round->QuotaRound >= QuotaRounds ? Warning : Ink, 1.0f);
	Text(TEXT("STATUS  /  상태"), FVector2D((StatusL + TableR) * 0.5f, 64), 34, Ink, 0.5f);
	if (!Round)
	{
		Text(TEXT("NO SIGNAL"), FVector2D((TableL + StatusL) * 0.5f, (RowY[1] + Bottom) * 0.5f), 72, InkDim, 0.5f, 0.5f, true);
		return L + 2;
	}
	const float Elapsed = Round->GetElapsedSeconds();
	const bool bBlink = FMath::Fmod(Elapsed, 1.0f) < 0.6f;

	// 판 금액 / 할당량, 이번 판 수입
	Text(Money(Round->QuotaProgress), FVector2D(ContentL, 194), 108, Ink, 0.0f, 0.5f, true);
	Text(FString::Printf(TEXT("이번 판 수입 → 방 금고  +%s"), *Money(Round->EarnedPaid)), FVector2D(ContentR, 142), 28, InkDim, 1.0f);
	Text(TEXT("/ ") + Money(Round->Quota), FVector2D(ContentR, 224), 60, Ink, 1.0f, 0.5f, true);

	// 막대와 퍼센트
	const float Fill = Round->Quota > 0 ? FMath::Clamp(float(Round->QuotaProgress) / Round->Quota, 0.0f, 1.0f) : 1.0f;
	Box(FVector2D(ContentL, 301), FVector2D(740, 44), InkDim * FLinearColor(1, 1, 1, 0.45f));
	Box(FVector2D(ContentL + 6, 307), FVector2D(728 * Fill, 32), Ink);
	// 키카드가 나오는 자리에 눈금을 세웁니다. 앞 판에서 쌓은 만큼 뒤에서 시작합니다
	if (Round->KeycardState == EKeycardState::Waiting && Round->Quota > 0)
	{
		const float Mark = FMath::Clamp(float(Round->QuotaProgress + Round->GetKeycardMoneyLeft()) / Round->Quota, 0.0f, 1.0f);
		Box(FVector2D(ContentL + 6 + 728 * Mark - 2, 295), FVector2D(4, 56), Warning);
	}
	Text(FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(Fill * 100.0f)), FVector2D(ContentR, 323), 46, Ink, 1.0f, 0.5f, true);

	// 키카드 단계
	FString Status, Detail;
	switch (Round->KeycardState)
	{
	case EKeycardState::Waiting:
		Status = FString::Printf(TEXT("키카드까지 %s"), *Money(Round->GetKeycardMoneyLeft()));
		Detail = TEXT("리프트로 물건을 팔아 주세요");
		break;
	case EKeycardState::Ready:
		Status = TEXT("키카드 발급 가능");
		Detail = TEXT("발권기에서 뽑고, 나갈지 더 벌지 정하세요");
		break;
	case EKeycardState::Delivered:
		Status = Round->IsQuotaMet() ? FString(TEXT("할당량 달성")) : FString::Printf(TEXT("남은 할당량 %s"), *Money(Round->Quota - Round->QuotaProgress));
		Detail = Round->bQuotaFilledBefore ? TEXT("더 버는 돈은 모두 방 금고에 남습니다") : TEXT("탈출해야 번 돈이 할당량에 쌓입니다");
		break;
	case EKeycardState::Inserted:
		Status = TEXT("키카드 꽂힘");
		Detail = TEXT("탈출구가 열렸습니다");
		break;
	}
	// 마지막 판에 할당량이 모자라면, 키카드가 있어도 나가는 순간 방이 초기화된다고 알립니다
	const bool bWipeWarning = Round->WouldLeavingWipeRoom() && Round->KeycardState != EKeycardState::Waiting;
	if (bWipeWarning)
	{
		Status = FString::Printf(TEXT("할당량 부족  %s"), *Money(Round->Quota - Round->QuotaProgress));
		Detail = TEXT("지금 나가면 방이 초기화됩니다");
	}
	Text(Status, FVector2D(ContentL, 412), 42, bWipeWarning ? Warning : Ink);
	Text(TEXT("> ") + Detail + (bBlink ? TEXT("_") : TEXT("")), FVector2D(ContentL, 470), 30, bWipeWarning ? Warning : Ink);

	// 의뢰: 진행 중인 하나, 없으면 단말기 안내
	if (Round->SubMissions.IsValidIndex(Round->ActiveSubMission))
	{
		const FSubMissionStatus& Mission = Round->SubMissions[Round->ActiveSubMission];
		const FString Name = TEXT("의뢰  ") + Mission.Title;
		const FString Count = FString::Printf(TEXT("%d / %d"), Mission.Progress, Mission.Target);
		// 긴 이름이 오른쪽 개수를 덮지 않게, 남는 폭에 들어갈 때까지 글자를 줄입니다
		const double Room = ContentR - ContentL - Measure->Measure(Count, SilentFog::LatinFont(34)).X - 24.0;
		int32 NameSize = 34;
		while (NameSize > 16 && Measure->Measure(Name, SilentFog::Font(NameSize)).X > Room) --NameSize;
		Text(Name, FVector2D(ContentL, 548), NameSize, Ink);
		Text(Count, FVector2D(ContentR, 548), 34, Ink, 1.0f, 0.5f, true);
		Text(TEXT("보상 +") + Money(Mission.Reward) + TEXT("  (방 금고·할당량)"), FVector2D(ContentL, 598), 26, InkDim);
	}
	else if (Round->SubMissions.Num() > 0)
	{
		int32 Done = 0;
		for (const FSubMissionStatus& Mission : Round->SubMissions) Done += Mission.IsDone() ? 1 : 0;
		Text(TEXT("진행 중인 의뢰 없음"), FVector2D(ContentL, 548), 34, Ink);
		Text(FString::Printf(TEXT("완료 %d / %d"), Done, Round->SubMissions.Num()), FVector2D(ContentR, 548), 30, InkDim, 1.0f);
		Text(TEXT("의뢰 단말기에서 의뢰를 받으세요"), FVector2D(ContentL, 598), 26, InkDim);
	}
	else
	{
		Text(TEXT("의뢰 없음"), FVector2D(ContentL, 570), 32, InkDim);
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
	Lamp(Mid(0), TEXT("할당량"), Round->IsQuotaMet() ? LampGreen : LampAmber, true);
	Lamp(Mid(1), TEXT("키카드"), Card == EKeycardState::Ready ? LampAmber : LampGreen, Card == EKeycardState::Delivered || Card == EKeycardState::Inserted || (Card == EKeycardState::Ready && bBlink));
	Lamp(Mid(2), TEXT("탈출구 제어함"), LampGreen, Card == EKeycardState::Inserted);
	Lamp(Mid(3), TEXT("괴물 경계"), bOvertime ? LampRed : LampGreen, !bOvertime || bBlink);
	for (int32 i = 1; i < 4; ++i) Box(FVector2D(StatusL, RowY[1] + Cell * i), FVector2D(TableR - StatusL, 2), Rule * FLinearColor(1, 1, 1, 0.5f));
	return L + 2;
}
