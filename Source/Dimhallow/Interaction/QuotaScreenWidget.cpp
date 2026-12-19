#include "Interaction/QuotaScreenWidget.h"
#include "Match/RoundState.h"
#include "MapGen/MapGenDirector.h"
#include "SilentFogStyle.h"
#include "Rendering/DrawElements.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"

const FVector2D UQuotaScreenWidget::DrawSize(1024.0f, 768.0f);

namespace
{
	const FLinearColor Phosphor(0.42f, 1.0f, 0.52f);
	const FLinearColor PhosphorDim(0.16f, 0.45f, 0.22f);
	const FLinearColor Glass(0.01f, 0.03f, 0.015f);
	const FLinearColor Warning(1.0f, 0.55f, 0.2f);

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
	auto Text = [&](const FString& String, FVector2D Pos, int32 FontSize, const FLinearColor& Color, float AlignX = 0.0f, bool bLatin = false)
	{
		const FSlateFontInfo Font = bLatin ? SilentFog::LatinFont(FMath::Max(1, FMath::RoundToInt32(FontSize * K))) : SilentFog::Font(FMath::Max(1, FMath::RoundToInt32(FontSize * K)));
		const FVector2D Measured = Measure->Measure(String, Font);
		const FVector2D At(Pos.X * K - Measured.X * AlignX, Pos.Y * K);
		FSlateDrawElement::MakeText(Out, L + 1, AllottedGeometry.ToPaintGeometry(FVector2f(Measured), FSlateLayoutTransform(FVector2f(At))), String, Font, ESlateDrawEffect::None, Color * Tint);
	};

	// 유리와 주사선
	Box(FVector2D::ZeroVector, DrawSize, Glass);
	for (int32 Y = 0; Y < DrawSize.Y; Y += 6) Box(FVector2D(0, Y), FVector2D(DrawSize.X, 2), FLinearColor(0.0f, 0.0f, 0.0f, 0.35f));

	const UWorld* World = GetWorld();
	const ARoundState* Round = ARoundState::Find(World);
	Text(TEXT("QUOTA  /  할당량"), FVector2D(50, 28), 60, Phosphor);
	Box(FVector2D(50, 112), FVector2D(924, 5), PhosphorDim);
	if (!Round)
	{
		Text(TEXT("NO SIGNAL"), FVector2D(512, 340), 60, PhosphorDim, 0.5f, true);
		return L + 2;
	}

	// 의뢰가 있으면 할당량 화면 10초, 의뢰 화면 6초를 번갈아 보여 줍니다
	if (Round->SubMissions.Num() > 0 && FMath::Fmod(Round->GetElapsedSeconds(), 16.0f) >= 10.0f)
	{
		Text(TEXT("COMMISSION  /  의뢰"), FVector2D(50, 132), 52, Phosphor);
		if (!Round->SubMissions.IsValidIndex(Round->ActiveSubMission))
		{
			Text(TEXT("진행 중인 의뢰 없음"), FVector2D(50, 232), 52, Phosphor);
			Text(TEXT("쉘터의 의뢰 단말기에서 의뢰를 받으세요"), FVector2D(50, 312), 40, PhosphorDim);
			int32 Done = 0;
			for (const FSubMissionStatus& Mission : Round->SubMissions) Done += Mission.IsDone() ? 1 : 0;
			Text(FString::Printf(TEXT("완료한 의뢰 %d / %d"), Done, Round->SubMissions.Num()), FVector2D(50, 392), 40, PhosphorDim);
			return L + 2;
		}
		const FSubMissionStatus& Mission = Round->SubMissions[Round->ActiveSubMission];
		Text(Mission.Title, FVector2D(50, 232), 52, Phosphor);
		Text(FString::Printf(TEXT("%d / %d"), Mission.Progress, Mission.Target), FVector2D(974, 232), 52, Phosphor, 1.0f, true);
		const float Fill = Mission.Target > 0 ? FMath::Clamp(float(Mission.Progress) / Mission.Target, 0.0f, 1.0f) : 0.0f;
		Box(FVector2D(50, 316), FVector2D(924, 40), PhosphorDim * FLinearColor(1, 1, 1, 0.6f));
		Box(FVector2D(57, 323), FVector2D(910 * Fill, 26), Phosphor);
		Text(TEXT("보상 +") + Money(Mission.Reward) + TEXT("  (방 금고·할당량)"), FVector2D(50, 380), 38, PhosphorDim);
		return L + 2;
	}

	// 판 금액 / 할당량과 막대
	Text(Money(Round->QuotaProgress), FVector2D(50, 122), 130, Phosphor, 0.0f, true);
	Text(TEXT("/ ") + Money(Round->Quota), FVector2D(974, 186), 76, Phosphor, 1.0f, true);
	const float Fill = Round->Quota > 0 ? FMath::Clamp(float(Round->QuotaProgress) / Round->Quota, 0.0f, 1.0f) : 1.0f;
	Box(FVector2D(50, 300), FVector2D(924, 56), PhosphorDim * FLinearColor(1, 1, 1, 0.6f));
	Box(FVector2D(57, 307), FVector2D(910 * Fill, 42), Phosphor);

	// 키카드 상태
	FString Status, Detail;
	switch (Round->KeycardState)
	{
	case EKeycardState::Waiting:
		Status = FString::Printf(TEXT("남은 할당량 %s"), *Money(FMath::Max(0, Round->Quota - Round->QuotaProgress)));
		Detail = TEXT("판매 리프트로 보물을 내려보내세요");
		break;
	case EKeycardState::Ready:
		Status = TEXT("할당량 달성");
		Detail = TEXT("발권기에서 키카드를 뽑으세요");
		break;
	case EKeycardState::Delivered:
		Status = TEXT("키카드 지급됨");
		Detail = TEXT("탈출구 제어함에 키카드를 꽂으세요");
		break;
	case EKeycardState::Inserted:
		Status = TEXT("키카드 꽂힘");
		Detail = TEXT("탈출구가 열렸습니다");
		break;
	}
	Text(Status, FVector2D(50, 372), 64, Phosphor);
	Text(Detail, FVector2D(50, 458), 42, Phosphor);
	Text(FString::Printf(TEXT("이번 판 수입 → 방 금고  +%s"), *Money(Round->EarnedPaid)), FVector2D(50, 522), 38, PhosphorDim);

	// 시간 제한
	Box(FVector2D(50, 592), FVector2D(924, 4), PhosphorDim);
	const float Elapsed = Round->GetElapsedSeconds();
	Text(TEXT("경과 ") + Clock(Elapsed), FVector2D(50, 618), 48, Phosphor);
	if (const AMapGenDirector* Director = AMapGenDirector::Find(World); Director && Director->OvertimeStart > 0.0f)
	{
		const float Left = Director->OvertimeStart - Elapsed;
		if (Left > 0.0f) Text(TEXT("괴물 증가까지 ") + Clock(Left), FVector2D(974, 618), 48, Phosphor, 1.0f);
		// 시간이 지나면 깜빡이며 경고합니다
		else if (FMath::Fmod(Elapsed, 1.0f) < 0.6f) Text(TEXT("괴물이 늘어나는 중"), FVector2D(974, 618), 48, Warning, 1.0f);
	}
	return L + 2;
}
