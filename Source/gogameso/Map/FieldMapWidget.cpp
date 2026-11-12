#include "Map/FieldMapWidget.h"
#include "SilentFogStyle.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace FieldMap
{
	/** Brown ink, red ink and green ink of the old map, and the paper colour used to cut shapes out of the ink */
	const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(64, 38, 20));
	const FLinearColor Red = FLinearColor::FromSRGBColor(FColor(138, 36, 20));
	const FLinearColor Green = FLinearColor::FromSRGBColor(FColor(62, 90, 42));
	const FLinearColor PaperInk = FLinearColor::FromSRGBColor(FColor(232, 214, 176));

	FLinearColor Alpha(const FLinearColor& Color, float A) { FLinearColor C = Color; C.A *= A; return C; }

	/** Cheap repeatable noise in 0..1 for the paper grain */
	float Hash(int32 X, int32 Y, int32 Seed)
	{
		uint32 H = uint32(X) * 374761393u + uint32(Y) * 668265263u + uint32(Seed) * 2246822519u;
		H = (H ^ (H >> 13)) * 1274126177u;
		return float((H ^ (H >> 16)) & 0xFFFF) / 65535.0f;
	}

	/** Distance from a point to a segment */
	float SegmentDistance(const FVector2D& P, const FVector2D& A, const FVector2D& B)
	{
		const FVector2D AB = B - A;
		const double T = FMath::Clamp(FVector2D::DotProduct(P - A, AB) / FMath::Max(AB.SizeSquared(), 1e-9), 0.0, 1.0);
		return float(FVector2D::Distance(P, A + AB * T));
	}

	bool Inside(const TArray<FVector2D>& Poly, const FVector2D& P)
	{
		bool bIn = false;
		for (int32 i = 0, j = Poly.Num() - 1; i < Poly.Num(); j = i++)
			if ((Poly[i].Y > P.Y) != (Poly[j].Y > P.Y) && P.X < (Poly[j].X - Poly[i].X) * (P.Y - Poly[i].Y) / (Poly[j].Y - Poly[i].Y) + Poly[i].X) bIn = !bIn;
		return bIn;
	}
}

void UFieldMapWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Markers.Reset();
	if (const UFieldMapSubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UFieldMapSubsystem>() : nullptr)
	{
		Subsystem->GatherMarkers(GetOwningPlayer(), Markers);
		Area = Subsystem->GetArea(Markers);
	}
	if (!Paper || Area.Seed != PaperSeed) BuildPaper(Area.Seed);
}

void UFieldMapWidget::BuildPaper(int32 Seed)
{
	PaperSeed = Seed;
	const int32 W = PaperResolution, H = FMath::RoundToInt(PaperResolution * DesignHeight / DesignWidth);
	FRandomStream R(Seed * 31 + 7);

	// 찢기고 그을린 가장자리 모양. 시드로 정해서 같은 판이면 모두 같은 종이를 봅니다.
	TearOutline.Reset();
	const double M = 0.035;
	const int32 PerEdge = 26;
	auto Edge = [&](FVector2D From, FVector2D To, FVector2D Inward)
	{
		for (int32 i = 0; i < PerEdge; ++i)
		{
			const double T = double(i) / PerEdge;
			const double Jag = (R.FRand() - 0.5) * M * 1.1 + (R.FRand() < 0.08 ? -M * 1.2 : 0.0);
			TearOutline.Add(FMath::Lerp(From, To, T) + Inward * (M + Jag));
		}
	};
	Edge(FVector2D(0, 0), FVector2D(1, 0), FVector2D(0, 1));
	Edge(FVector2D(1, 0), FVector2D(1, 1), FVector2D(-1, 0));
	Edge(FVector2D(1, 1), FVector2D(0, 1), FVector2D(0, -1));
	Edge(FVector2D(0, 1), FVector2D(0, 0), FVector2D(1, 0));

	struct FStain { FVector2D P; float Radius; bool bDark; };
	TArray<FStain> Stains;
	for (int32 i = 0; i < 26; ++i) Stains.Add({ FVector2D(R.FRand(), R.FRand()), (0.04f + R.FRand() * 0.16f), R.FRand() < 0.7f });

	// 종이 단위(0..1)의 테두리를 픽셀 단위로 바꿔 거리 계산에 씁니다. 세로·가로 비율을 맞춥니다.
	TArray<FVector2D> Outline;
	for (const FVector2D& P : TearOutline) Outline.Add(FVector2D(P.X * W, P.Y * H));
	const float Burn = W * 0.055f;
	const FLinearColor Light = FLinearColor::FromSRGBColor(FColor(236, 220, 180));
	const FLinearColor Mid = FLinearColor::FromSRGBColor(FColor(220, 195, 148));
	const FLinearColor Dark = FLinearColor::FromSRGBColor(FColor(168, 131, 78));
	const FLinearColor Char = FLinearColor::FromSRGBColor(FColor(52, 26, 9));

	TArray<FColor> Pixels;
	Pixels.SetNumUninitialized(W * H);
	for (int32 Y = 0; Y < H; ++Y)
	{
		for (int32 X = 0; X < W; ++X)
		{
			const FVector2D P(X + 0.5, Y + 0.5);
			FColor& Out = Pixels[Y * W + X];
			// 찢긴 테두리와 그을림은 가장자리 띠에만 있으므로, 안쪽 픽셀은 테두리 계산을 건너뜁니다.
			const float Border = float(FMath::Min(FMath::Min(P.X, W - P.X), FMath::Min(P.Y, H - P.Y)));
			const bool bNearEdge = Border < Burn + W * 0.08f;
			if (bNearEdge && !FieldMap::Inside(Outline, P)) { Out = FColor(0, 0, 0, 0); continue; }
			const FVector2D UV(P.X / W, P.Y / H);
			// 가운데는 밝고 가장자리로 갈수록 누렇게 바랩니다.
			const float D = float(FVector2D::Distance(UV, FVector2D(0.48, 0.45)) / 0.75);
			FLinearColor C = D < 0.55f ? FMath::Lerp(Light, Mid, D / 0.55f) : FMath::Lerp(Mid, Dark, FMath::Min((D - 0.55f) / 0.45f, 1.0f));
			// 물·차 얼룩
			for (const FStain& S : Stains)
			{
				const float SD = float(FVector2D::Distance(FVector2D(UV.X, UV.Y * H / W), FVector2D(S.P.X, S.P.Y * H / W))) / S.Radius;
				if (SD >= 1.0f) continue;
				const float Ring = SD > 0.78f && SD < 0.86f ? 0.06f : 0.0f;
				C = S.bDark ? FMath::Lerp(C, Dark * 0.8f, (1.0f - SD) * 0.12f + Ring) : FMath::Lerp(C, Light * 1.04f, (1.0f - SD) * 0.12f);
			}
			// 종이 결: 작은 무늬를 얹습니다.
			const float Grain = FieldMap::Hash(X, Y, Seed) * 0.5f + FieldMap::Hash(X / 3, Y / 2, Seed + 1) * 0.5f;
			C *= 0.94f + Grain * 0.08f;
			// 접힌 자국: 세로 두 줄, 가로 한 줄
			for (const float Fold : { W / 3.0f, W * 2 / 3.0f })
				if (FMath::Abs(P.X - Fold) < 1.5f) C *= 0.86f; else if (FMath::Abs(P.X - Fold - 2.5f) < 1.0f) C *= 1.05f;
			if (FMath::Abs(P.Y - H / 2.0f) < 1.5f) C *= 0.86f; else if (FMath::Abs(P.Y - H / 2.0f - 2.5f) < 1.0f) C *= 1.05f;
			// 그을린 가장자리: 테두리에 가까울수록 진한 갈색으로 탑니다.
			float Edge2 = TNumericLimits<float>::Max();
			if (bNearEdge)
				for (int32 i = 0, j = Outline.Num() - 1; i < Outline.Num(); j = i++) Edge2 = FMath::Min(Edge2, FieldMap::SegmentDistance(P, Outline[j], Outline[i]));
			if (Edge2 < Burn)
			{
				const float T = 1.0f - Edge2 / Burn;
				C = FMath::Lerp(C, Char, FMath::Clamp(T * T * (0.75f + FieldMap::Hash(X / 4, Y / 4, Seed + 2) * 0.5f), 0.0f, 0.95f));
			}
			C.A = 1.0f;
			Out = C.ToFColor(true);
		}
	}

	Paper = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
	if (!Paper) return;
	Paper->SRGB = true;
	Paper->Filter = TF_Bilinear;
	void* Data = Paper->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(Data, Pixels.GetData(), Pixels.Num() * sizeof(FColor));
	Paper->GetPlatformData()->Mips[0].BulkData.Unlock();
	Paper->UpdateResource();
	PaperBrush = FSlateBrush();
	PaperBrush.SetResourceObject(Paper);
	PaperBrush.ImageSize = FVector2D(W, H);
}

int32 UFieldMapWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& CullingRect,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	using namespace FieldMap;
	int32 L = Super::NativePaint(Args, AllottedGeometry, CullingRect, Elements, Layer, Style, bEnabled) + 1;
	const FVector2D Screen = AllottedGeometry.GetLocalSize();
	if (Screen.X <= 0.0 || !Paper) return L;
	const FLinearColor Tint = Style.GetColorAndOpacityTint();
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

	// 화면을 어둡게 덮고, 가운데에 종이 한 장을 크게 펼칩니다. 종이 안은 설계 크기(960×800) 단위로 그려서 해상도와 상관없이 같은 모양입니다.
	FSlateDrawElement::MakeBox(Elements, L, AllottedGeometry.ToPaintGeometry(), White, ESlateDrawEffect::None, FLinearColor(0, 0, 0, ScreenDim) * Tint);
	const float FitScale = float(FMath::Min(Screen.X * SheetScreenFraction / DesignWidth, Screen.Y * SheetScreenFraction / DesignHeight));
	const FVector2D SheetOnScreen(DesignWidth * FitScale, DesignHeight * FitScale);
	const FVector2D SheetOrigin = (Screen - SheetOnScreen) * 0.5;
	const FGeometry Geometry = AllottedGeometry.MakeChild(FVector2D(DesignWidth, DesignHeight), FSlateLayoutTransform(FitScale, SheetOrigin));
	const FVector2D Size(DesignWidth, DesignHeight);
	++L;
	FSlateDrawElement::MakeBox(Elements, L, Geometry.ToPaintGeometry(), &PaperBrush, ESlateDrawEffect::None, Tint);
	++L;

	// ---------- Drawing helpers, all in the sheet's local space ----------
	auto Lines = [&](const TArray<FVector2D>& Points, const FLinearColor& Color, float Thickness)
	{
		if (Points.Num() < 2) return;
		FSlateDrawElement::MakeLines(Elements, L, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color * Tint, true, Thickness);
	};
	// Slate draws no filled polygons here, so shapes are filled with one-pixel scanlines.
	auto Fill = [&](const TArray<FVector2D>& Poly, const FLinearColor& Color)
	{
		if (Poly.Num() < 3) return;
		double MinY = Poly[0].Y, MaxY = Poly[0].Y;
		for (const FVector2D& P : Poly) { MinY = FMath::Min(MinY, P.Y); MaxY = FMath::Max(MaxY, P.Y); }
		TArray<double> Xs;
		for (double Y = MinY + 0.5; Y < MaxY; Y += 1.0)
		{
			Xs.Reset();
			for (int32 i = 0, j = Poly.Num() - 1; i < Poly.Num(); j = i++)
				if ((Poly[i].Y > Y) != (Poly[j].Y > Y)) Xs.Add(Poly[i].X + (Y - Poly[i].Y) / (Poly[j].Y - Poly[i].Y) * (Poly[j].X - Poly[i].X));
			Xs.Sort();
			for (int32 k = 0; k + 1 < Xs.Num(); k += 2)
				FSlateDrawElement::MakeLines(Elements, L, Geometry.ToPaintGeometry(), { FVector2D(Xs[k], Y), FVector2D(Xs[k + 1], Y) }, ESlateDrawEffect::None, Color * Tint, false, 1.1f);
		}
	};
	auto CirclePoints = [](const FVector2D& C, double R, int32 Steps = 28)
	{
		TArray<FVector2D> P;
		for (int32 i = 0; i <= Steps; ++i) { const double A = 2.0 * PI * i / Steps; P.Add(C + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R); }
		return P;
	};
	auto Box = [&](const FVector2D& Pos, const FVector2D& BoxSize, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeBox(Elements, L, Geometry.ToPaintGeometry(BoxSize, FSlateLayoutTransform(Pos)), White, ESlateDrawEffect::None, Color * Tint);
	};
	// Writes text with its centre (or left edge) at Pos.
	auto Text = [&](const FString& String, const FVector2D& Pos, const FSlateFontInfo& Font, const FLinearColor& Color, bool bCentered = true)
	{
		const FVector2D TextSize = Measure->Measure(String, Font);
		const FVector2D TopLeft = Pos - FVector2D(bCentered ? TextSize.X * 0.5 : 0.0, TextSize.Y * 0.5);
		FSlateDrawElement::MakeText(Elements, L, Geometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(TopLeft)), String, Font, ESlateDrawEffect::None, Color * Tint);
		return TextSize;
	};
	auto Rotated = [](const TArray<FVector2D>& Shape, const FVector2D& At, double Angle, double Scale)
	{
		TArray<FVector2D> Out;
		const double C = FMath::Cos(Angle), S = FMath::Sin(Angle);
		for (const FVector2D& P : Shape) Out.Add(At + FVector2D(P.X * C - P.Y * S, P.X * S + P.Y * C) * Scale);
		return Out;
	};

	// ---------- World to sheet ----------
	const double Short = FMath::Min(Size.X, Size.Y);
	const double Pad = Short * 0.12;
	const double Scale = FMath::Min((Size.X - Pad * 2) / (Area.HalfSize.X * 2), (Size.Y - Pad * 2.1) / (Area.HalfSize.Y * 2));
	const FVector2D Origin(Size.X * 0.5, Size.Y * 0.5 - Short * 0.02);
	// 화면 오른쪽이 월드 +X, 아래쪽이 +Y입니다(위에서 내려다본 방향). 바라보는 방향 Yaw가 그대로 화면 각도가 됩니다.
	auto ToSheet = [&](const FVector& World) { return Origin + (FVector2D(World) - Area.Center) * Scale; };
	const double Cell = GridCell * Scale;
	const double U = FMath::Max(0.8, Cell / 55.0);
	const float FontPx = float(FMath::Clamp(Cell * 0.24, 14.0, 30.0));
	const FSlateFontInfo Small = SilentFog::Font(FMath::RoundToInt(FontPx * 0.66f));
	const FSlateFontInfo Label = SilentFog::Font(FMath::RoundToInt(FontPx * 0.72f));
	const FSlateFontInfo OldSmall = SilentFog::OldMapFont(FMath::RoundToInt(FontPx * 0.8f));
	const FVector2D TopLeft = Origin - Area.HalfSize * Scale, BottomRight = Origin + Area.HalfSize * Scale;

	// 나침반 위치와 거기서 뻗는 방위선. 종이 안쪽에서 멈추게 자릅니다.
	const FVector2D Rose(BottomRight.X - Cell * 0.55, TopLeft.Y + Cell * 0.6);
	{
		const FVector2D Min(Size.X * 0.08, Size.Y * 0.08), Max(Size.X * 0.92, Size.Y * 0.92);
		for (int32 i = 0; i < 16; ++i)
		{
			const FVector2D Dir(FMath::Cos(i * PI / 8), FMath::Sin(i * PI / 8));
			double T = 1e9;
			if (Dir.X > 1e-6) T = FMath::Min(T, (Max.X - Rose.X) / Dir.X); else if (Dir.X < -1e-6) T = FMath::Min(T, (Min.X - Rose.X) / Dir.X);
			if (Dir.Y > 1e-6) T = FMath::Min(T, (Max.Y - Rose.Y) / Dir.Y); else if (Dir.Y < -1e-6) T = FMath::Min(T, (Min.Y - Rose.Y) / Dir.Y);
			Lines({ Rose, Rose + Dir * FMath::Max(T, 0.0) }, Alpha(Ink, 0.08f), 1.0f);
		}
	}

	// 숲: 잉크로 찍은 작은 소나무. 판마다 같은 자리에 찍히도록 시드로 정합니다. 발전기·탈출구·출발 근처는 비웁니다.
	{
		FRandomStream Trees(Area.Seed * 7 + 3);
		const FVector2D Inner = Area.HalfSize - FVector2D(Area.FieldBand, Area.FieldBand);
		for (int32 i = 0; i < TreeMarks; ++i)
		{
			const FVector World(Area.Center.X + Trees.FRandRange(-Inner.X, Inner.X), Area.Center.Y + Trees.FRandRange(-Inner.Y, Inner.Y), 0);
			const float Shade = 0.28f + Trees.FRand() * 0.14f, Height = (2.4f + Trees.FRand() * 2.0f);
			bool bClear = true;
			for (const FFieldMapMarker& M : Markers)
				if ((M.Kind == EFieldMapMarkerKind::Generator || M.Kind == EFieldMapMarkerKind::Exit || M.Kind == EFieldMapMarkerKind::Start || M.Kind == EFieldMapMarkerKind::Area)
					&& FVector2D::Distance(FVector2D(World), FVector2D(M.Location)) < 3500.0) { bClear = false; break; }
			if (!bClear) continue;
			const FVector2D P = ToSheet(World);
			const double S = Height * U;
			Lines({ P + FVector2D(-S * 0.8, S * 0.5), P + FVector2D(0, -S * 1.1), P + FVector2D(S * 0.8, S * 0.5) }, Alpha(Ink, Shade), float(0.9 * U));
		}
	}

	// 플레이 영역의 이중 테두리, 안쪽의 들판 띠는 점선
	Lines({ TopLeft, FVector2D(BottomRight.X, TopLeft.Y), BottomRight, FVector2D(TopLeft.X, BottomRight.Y), TopLeft }, Alpha(Ink, 0.85f), float(1.8 * U));
	{
		const FVector2D O(5 * U, 5 * U);
		Lines({ TopLeft - O, FVector2D(BottomRight.X + O.X, TopLeft.Y - O.Y), BottomRight + O, FVector2D(TopLeft.X - O.X, BottomRight.Y + O.Y), TopLeft - O }, Alpha(Ink, 0.85f), float(0.8 * U));
	}
	if (Area.FieldBand > 0.0f)
	{
		const FVector2D B(Area.FieldBand * Scale, Area.FieldBand * Scale), A = TopLeft + B, C = BottomRight - B;
		const TArray<FVector2D> Corners = { A, FVector2D(C.X, A.Y), C, FVector2D(A.X, C.Y), A };
		const double Dash = 1.5 * U, Gap = 4.0 * U;
		for (int32 i = 0; i + 1 < Corners.Num(); ++i)
		{
			const double Len = FVector2D::Distance(Corners[i], Corners[i + 1]);
			const FVector2D Dir = (Corners[i + 1] - Corners[i]) / Len;
			for (double T = 0; T < Len; T += Dash + Gap) Lines({ Corners[i] + Dir * T, Corners[i] + Dir * FMath::Min(T + Dash, Len) }, Alpha(Ink, 0.5f), float(1.2 * U));
		}
	}

	// 100m 격자와 가장자리의 A.. / 1.. 글자
	{
		const int32 Cols = FMath::Max(1, FMath::RoundToInt(Area.HalfSize.X * 2 / GridCell)), Rows = FMath::Max(1, FMath::RoundToInt(Area.HalfSize.Y * 2 / GridCell));
		for (int32 c = 0; c <= Cols; ++c)
		{
			const double X = TopLeft.X + c * Cell;
			Lines({ FVector2D(X, TopLeft.Y), FVector2D(X, BottomRight.Y) }, Alpha(Ink, 0.12f), 1.0f);
			if (c < Cols) Text(FString::Chr(TCHAR('A' + c)), FVector2D(X + Cell * 0.5, TopLeft.Y - FontPx * 1.1), OldSmall, Alpha(Ink, 0.75f));
		}
		for (int32 r = 0; r <= Rows; ++r)
		{
			const double Y = TopLeft.Y + r * Cell;
			Lines({ FVector2D(TopLeft.X, Y), FVector2D(BottomRight.X, Y) }, Alpha(Ink, 0.12f), 1.0f);
			if (r < Rows) Text(FString::FromInt(r + 1), FVector2D(TopLeft.X - FontPx * 1.2, Y + Cell * 0.5), OldSmall, Alpha(Ink, 0.75f));
		}
	}

	// ---------- Marks ----------
	for (const FFieldMapMarker& M : Markers)
	{
		const FVector2D P = ToSheet(M.Location);
		switch (M.Kind)
		{
		case EFieldMapMarkerKind::Area:
		{
			// 이름 있는 구역: 작은 집 그림과 이름
			const double W = FMath::Max(10 * U, M.Size * Scale * 0.7);
			Lines({ P + FVector2D(-W / 2, -W / 3), P + FVector2D(W / 2, -W / 3), P + FVector2D(W / 2, W / 3), P + FVector2D(-W / 2, W / 3), P + FVector2D(-W / 2, -W / 3) }, Alpha(Ink, 0.6f), float(U));
			Lines({ P + FVector2D(-W / 2 - 2 * U, -W / 3), P + FVector2D(0, -W * 0.72), P + FVector2D(W / 2 + 2 * U, -W / 3) }, Alpha(Ink, 0.6f), float(U));
			Text(M.Label.ToString(), P + FVector2D(0, W * 0.33 + FontPx * 0.8), Small, Alpha(Ink, 0.75f));
			break;
		}
		case EFieldMapMarkerKind::Start:
		{
			// 출발: 작은 천막과 깃발
			const double R = FMath::Max(9 * U, M.Size * 0.5 * Scale * 0.7);
			Lines({ P + FVector2D(-R, R * 0.6), P + FVector2D(0, -R * 0.7), P + FVector2D(R, R * 0.6), P + FVector2D(-R, R * 0.6) }, Alpha(Ink, 0.7f), float(1.2 * U));
			Lines({ P + FVector2D(0, -R * 0.7), P + FVector2D(0, -R * 1.4), P + FVector2D(R * 0.6, -R * 1.2), P + FVector2D(0, -R * 1.0) }, Alpha(Ink, 0.7f), float(1.2 * U));
			Text(TEXT("출발"), P + FVector2D(0, R + FontPx * 0.9), Label, Alpha(Ink, 0.85f));
			break;
		}
		case EFieldMapMarkerKind::Generator:
		{
			// 발전기: 이중 원 속 번개. 수리한 만큼 붉게 차오르고, 켜지면 초록 잉크로 바뀝니다.
			const double R = 12 * U;
			const bool bOn = M.Progress >= 1.0f;
			if (M.Progress > 0.0f)
			{
				TArray<FVector2D> Wedge = { P };
				const int32 Steps = FMath::Max(2, FMath::CeilToInt(28 * M.Progress));
				for (int32 i = 0; i <= Steps; ++i) { const double A = -PI / 2 + 2 * PI * M.Progress * i / Steps; Wedge.Add(P + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R); }
				Fill(Wedge, bOn ? Alpha(Green, 0.28f) : Alpha(Red, 0.22f));
			}
			Lines(CirclePoints(P, R), Alpha(Ink, 0.55f), float(1.3 * U));
			Lines(CirclePoints(P, R * 1.18), Alpha(Ink, 0.55f), float(0.7 * U));
			const double S = R * 0.62;
			Fill({ P + FVector2D(S * 0.15, -S), P + FVector2D(-S * 0.55, S * 0.12), P + FVector2D(-S * 0.02, S * 0.12), P + FVector2D(-S * 0.2, S),
				P + FVector2D(S * 0.55, -S * 0.18), P + FVector2D(S * 0.02, -S * 0.18) }, bOn ? Green : Alpha(Ink, 0.92f));
			const FString State = bOn ? TEXT("켜짐") : M.Progress > 0.0f ? FString::Printf(TEXT("%d%%"), FMath::RoundToInt(M.Progress * 100)) : TEXT("꺼짐");
			Text(State, P + FVector2D(0, R * 1.18 + FontPx * 0.85), Label, bOn ? Green : Alpha(Ink, 0.85f));
			break;
		}
		case EFieldMapMarkerKind::Exit:
		{
			// 탈출구는 보물 자리처럼 붉은 ✕. 잠겨 있으면 흐린 점선과 자물쇠, 열리면 굵게 그립니다.
			const double R = 15 * U;
			auto Curve = [&](FVector2D A, FVector2D Ctrl, FVector2D B)
			{
				TArray<FVector2D> Pts;
				for (int32 i = 0; i <= 12; ++i) { const double T = i / 12.0; Pts.Add((1 - T) * (1 - T) * A + 2 * (1 - T) * T * Ctrl + T * T * B); }
				return Pts;
			};
			const TArray<FVector2D> Strokes[2] = {
				Curve(P + FVector2D(-R * 0.8, -R * 0.75), P + FVector2D(0, -R * 0.05), P + FVector2D(R * 0.82, R * 0.8)),
				Curve(P + FVector2D(R * 0.78, -R * 0.8), P + FVector2D(R * 0.05, 0), P + FVector2D(-R * 0.8, R * 0.78)) };
			for (const TArray<FVector2D>& Stroke : Strokes)
			{
				if (M.bOpen) { Lines(Stroke, Red, float(4.2 * U)); continue; }
				for (int32 i = 0; i + 1 < Stroke.Num(); i += 2) Lines({ Stroke[i], Stroke[i + 1] }, Alpha(Red, 0.55f), float(2.4 * U));
			}
			if (!M.bOpen)
			{
				const FVector2D Lock = P + FVector2D(R * 1.1, -R * 0.9);
				const double S = 5 * U;
				TArray<FVector2D> Shackle;
				for (int32 i = 0; i <= 10; ++i) { const double A = PI + PI * i / 10; Shackle.Add(Lock + FVector2D(FMath::Cos(A), FMath::Sin(A)) * S * 0.6 + FVector2D(0, -S * 0.3)); }
				Lines(Shackle, Alpha(Ink, 0.8f), float(1.2 * U));
				Box(Lock + FVector2D(-S * 0.85, -S * 0.3), FVector2D(S * 1.7, S * 1.3), Alpha(Ink, 0.8f));
			}
			Text(M.bOpen ? TEXT("탈출구 · 열림") : TEXT("탈출구 · 잠김"), P + FVector2D(0, R + FontPx * 1.05), Label, M.bOpen ? Red : Alpha(Ink, 0.85f));
			break;
		}
		case EFieldMapMarkerKind::Self:
		{
			// 나: 바라보는 쪽을 가리키는 붉은 화살촉과 옅은 원, 옆에 내 번호
			Lines(CirclePoints(P, 11 * U), Alpha(Red, 0.35f), float(U));
			Fill(Rotated({ FVector2D(9, 0), FVector2D(-6, 6), FVector2D(-2.5, 0), FVector2D(-6, -6) }, P, FMath::DegreesToRadians(M.Yaw), U), Red);
			if (M.Number > 0) Text(FString::FromInt(M.Number), P + FVector2D(11 * U, -7 * U), OldSmall, Red, false);
			break;
		}
		case EFieldMapMarkerKind::Teammate:
		{
			Fill(CirclePoints(P, 4 * U, 16), Alpha(Ink, 0.95f));
			Lines(CirclePoints(P, 6.8 * U), Alpha(Ink, 0.45f), float(0.8 * U));
			if (M.Number > 0) Text(FString::FromInt(M.Number), P + FVector2D(8 * U, -7 * U), OldSmall, Alpha(Ink, 0.9f), false);
			break;
		}
		case EFieldMapMarkerKind::DownedTeammate:
		{
			// 기절한 팀원: 작은 해골. ✕는 탈출구 표시라 쓰지 않습니다.
			Fill(CirclePoints(P + FVector2D(0, -1.5 * U), 5 * U, 16), Alpha(Ink, 0.9f));
			Box(P + FVector2D(-3 * U, 1.5 * U), FVector2D(6 * U, 3.5 * U), Alpha(Ink, 0.9f));
			Fill(CirclePoints(P + FVector2D(-1.9 * U, -1.5 * U), 1.3 * U, 10), PaperInk);
			Fill(CirclePoints(P + FVector2D(1.9 * U, -1.5 * U), 1.3 * U, 10), PaperInk);
			Box(P + FVector2D(-0.5 * U, 2.2 * U), FVector2D(U, 2.8 * U), PaperInk);
			if (M.Number > 0) Text(FString::FromInt(M.Number), P + FVector2D(8 * U, -7 * U), OldSmall, Alpha(Ink, 0.9f), false);
			break;
		}
		case EFieldMapMarkerKind::Monster:
		{
			// 개발용: 어두운 얼룩 속 붉은 눈 두 개
			TArray<FVector2D> Smudge;
			for (int32 i = 0; i <= 20; ++i) { const double A = 2 * PI * i / 20; Smudge.Add(P + FVector2D(FMath::Cos(A) * 8, FMath::Sin(A) * 5.5) * U); }
			Fill(Smudge, FLinearColor(0.02f, 0.004f, 0.002f, 0.55f));
			Fill(CirclePoints(P + FVector2D(-3 * U, 0), 1.5 * U, 10), FLinearColor::FromSRGBColor(FColor(192, 48, 28)));
			Fill(CirclePoints(P + FVector2D(3 * U, 0), 1.5 * U, 10), FLinearColor::FromSRGBColor(FColor(192, 48, 28)));
			break;
		}
		}
	}

	// ---------- Compass rose, title ribbon, scale bar ----------
	{
		const double R = Cell * 0.42;
		Lines(CirclePoints(Rose, R * 0.92, 40), Alpha(Ink, 0.8f), 1.0f);
		Lines(CirclePoints(Rose, R * 0.8, 40), Alpha(Ink, 0.8f), 1.0f);
		for (int32 i = 0; i < 8; ++i)
		{
			// 주 방위는 길게, 사이 방위는 짧게. 한쪽은 잉크로 칠하고 다른 쪽은 종이색으로 남깁니다. 북쪽(화면 위)은 붉게.
			const double A = i * PI / 4 - PI / 2, Len = (i % 2) ? R * 0.7 : R * 1.08, W = (i % 2) ? R * 0.1 : R * 0.16;
			const FVector2D Tip = Rose + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Len;
			const FVector2D Side(FMath::Cos(A - PI / 2) * W, FMath::Sin(A - PI / 2) * W);
			Fill({ Rose, Rose + Side, Tip }, i == 0 ? Red : Alpha(Ink, 0.85f));
			Fill({ Rose, Rose - Side, Tip }, Alpha(PaperInk, 0.9f));
			Lines({ Rose, Rose - Side, Tip, Rose + Side, Rose }, Alpha(Ink, 0.8f), 1.0f);
		}
		Text(TEXT("N"), Rose + FVector2D(0, -R * 1.38), SilentFog::OldMapFont(FMath::RoundToInt(R * 0.42)), Alpha(Ink, 0.9f));
	}
	{
		// 지도 이름을 적은 띠
		const FSlateFontInfo TitleFont = SilentFog::Font(FMath::RoundToInt(FontPx * 0.9f));
		const FString Name = Area.Name.ToString();
		const FVector2D TextSize = Measure->Measure(Name, TitleFont);
		const double H = FontPx * 2, W = TextSize.X + FontPx * 3, X = TopLeft.X, Y = BottomRight.Y + FontPx * 2.2;
		const TArray<FVector2D> Ribbon = { FVector2D(X, Y - H / 2), FVector2D(X + W, Y - H / 2), FVector2D(X + W - H * 0.35, Y), FVector2D(X + W, Y + H / 2), FVector2D(X, Y + H / 2), FVector2D(X + H * 0.35, Y) };
		Fill(Ribbon, Alpha(PaperInk, 0.85f));
		TArray<FVector2D> Closed = Ribbon; Closed.Add(Ribbon[0]);
		Lines(Closed, Alpha(Ink, 0.85f), 1.2f);
		Text(Name, FVector2D(X + W / 2, Y + 1), TitleFont, Alpha(Ink, 0.92f));
	}
	{
		// 축척: 흑백 칸 네 개가 100m
		const double X = BottomRight.X - Cell, Y = BottomRight.Y + FontPx * 2.2, H = FMath::Max(4.0, FontPx * 0.35);
		for (int32 i = 0; i < 4; ++i) Box(FVector2D(X + i * Cell / 4, Y - H / 2), FVector2D(Cell / 4, H), (i % 2) ? Alpha(PaperInk, 0.9f) : Alpha(Ink, 0.85f));
		Lines({ FVector2D(X, Y - H / 2), FVector2D(X + Cell, Y - H / 2), FVector2D(X + Cell, Y + H / 2), FVector2D(X, Y + H / 2), FVector2D(X, Y - H / 2) }, Alpha(Ink, 0.9f), 1.0f);
		const int32 Metres = FMath::RoundToInt(GridCell / 100.0f);
		Text(TEXT("0"), FVector2D(X, Y - H - FontPx * 0.6), OldSmall, Alpha(Ink, 0.9f));
		Text(FString::FromInt(Metres / 2), FVector2D(X + Cell / 2, Y - H - FontPx * 0.6), OldSmall, Alpha(Ink, 0.9f));
		Text(FString::Printf(TEXT("%d m"), Metres), FVector2D(X + Cell, Y - H - FontPx * 0.6), OldSmall, Alpha(Ink, 0.9f));
	}
	// 종이 아래, 화면의 다른 안내와 같은 글씨로 닫는 법을 적습니다.
	Text(CloseHint.ToString(), FVector2D(Size.X * 0.5, Size.Y + 26), SilentFog::Font(15), SilentFog::Ivory.CopyWithNewOpacity(0.75f));
	return L;
}
