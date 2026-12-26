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
	/** Printed ink of the survey sheet: dark grey-brown, red, green for a running generator, and the paper colour used to cut shapes out of the ink */
	const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(52, 50, 44));
	const FLinearColor Red = FLinearColor::FromSRGBColor(FColor(150, 38, 30));
	const FLinearColor Green = FLinearColor::FromSRGBColor(FColor(52, 104, 44));
	const FLinearColor Pine = FLinearColor::FromSRGBColor(FColor(40, 46, 36));
	const FLinearColor PaperInk = FLinearColor::FromSRGBColor(FColor(206, 202, 188));

	FLinearColor Alpha(const FLinearColor& Color, float A) { FLinearColor C = Color; C.A *= A; return C; }

	/** Cheap repeatable noise in 0..1 */
	float Hash(int32 X, int32 Y, int32 Seed)
	{
		uint32 H = uint32(X) * 374761393u + uint32(Y) * 668265263u + uint32(Seed) * 2246822519u;
		H = (H ^ (H >> 13)) * 1274126177u;
		return float((H ^ (H >> 16)) & 0xFFFF) / 65535.0f;
	}

	/** Smooth noise in 0..1 with features about Cell apart, for ragged forest edges and the uneven wash */
	float SmoothNoise(double X, double Y, double Cell, int32 Seed)
	{
		const double FX = X / Cell, FY = Y / Cell;
		const int32 IX = FMath::FloorToInt(FX), IY = FMath::FloorToInt(FY);
		const float TX = FMath::SmoothStep(0.0f, 1.0f, float(FX - IX)), TY = FMath::SmoothStep(0.0f, 1.0f, float(FY - IY));
		const float A = FMath::Lerp(Hash(IX, IY, Seed), Hash(IX + 1, IY, Seed), TX);
		const float B = FMath::Lerp(Hash(IX, IY + 1, Seed), Hash(IX + 1, IY + 1, Seed), TX);
		return FMath::Lerp(A, B, TY);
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

	/** Marks that open a clearing in the forest */
	bool OpensClearing(EFieldMapMarkerKind Kind)
	{
		return Kind == EFieldMapMarkerKind::Area || Kind == EFieldMapMarkerKind::Start || Kind == EFieldMapMarkerKind::Generator || Kind == EFieldMapMarkerKind::Exit;
	}
}

void UFieldMapWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Refresh();
}

void UFieldMapWidget::Refresh()
{
	Markers.Reset();
	if (const UFieldMapSubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<UFieldMapSubsystem>() : nullptr)
	{
		Subsystem->GatherMarkers(GetOwningPlayer(), Markers);
		Area = Subsystem->GetArea(Markers);
	}

	// 종이: 준비된 종이 그림을 쓰고, 없으면 코드로 만듭니다.
	if (!Paper)
	{
		if (UTexture2D* Loaded = PaperTexture.LoadSynchronous())
		{
			Paper = Loaded;
			PaperBrush = FSlateBrush();
			PaperBrush.SetResourceObject(Paper);
			PaperBrush.ImageSize = FVector2D(Paper->GetSizeX(), Paper->GetSizeY());
		}
	}
	if (!Paper || (PaperTexture.IsNull() && Area.Seed != PaperSeed)) BuildPaper(Area.Seed);

	// 숲은 배치(시드와 모듈·발전기·탈출구 자리)가 바뀔 때만 다시 만듭니다.
	uint32 Signature = GetTypeHash(Area.Seed);
	for (const FFieldMapMarker& M : Markers)
		if (FieldMap::OpensClearing(M.Kind))
			Signature = HashCombine(Signature, HashCombine(GetTypeHash(FIntPoint(FMath::RoundToInt(M.Location.X / 100.0), FMath::RoundToInt(M.Location.Y / 100.0))), GetTypeHash(uint8(M.Kind))));
	if (!Forest || Signature != ForestSignature)
	{
		ForestSignature = Signature;
		BuildForest();
	}

	// 이번에 그릴 아이콘을 미리 불러 둡니다. 그리기(NativePaint)에서는 불러올 수 없습니다.
	for (const FFieldMapMarker& M : Markers)
		if (!M.IconKey.IsNone()) GetIcon(M.IconKey);
	GetIcon(TEXT("Generator"));
	GetIcon(TEXT("Exit"));
}

const FSlateBrush* UFieldMapWidget::GetIcon(FName Key)
{
	if (Key.IsNone()) return nullptr;
	if (const FSlateBrush* Found = IconBrushes.Find(Key)) return Found->GetResourceObject() ? Found : nullptr;
	const FString Name = FString::Printf(TEXT("T_MapIcon_%s"), *Key.ToString());
	UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), *IconFolder, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	IconTextures.Add(Key, Texture);
	FSlateBrush& Brush = IconBrushes.Add(Key);
	if (!Texture) return nullptr;
	Brush.SetResourceObject(Texture);
	Brush.ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
	return &Brush;
}

void UFieldMapWidget::BuildForest()
{
	using namespace FieldMap;
	const FVector2D Half = Area.HalfSize;
	if (Half.X <= 0.0 || Half.Y <= 0.0) return;
	const int32 W = ForestResolution, H = FMath::Max(16, FMath::RoundToInt(ForestResolution * Half.Y / Half.X));
	const int32 Seed = Area.Seed;

	// 공터: 모듈 자리(전환 구간과 둘레까지 ClearingScale배), 발전기·탈출구 주변. 숲은 들판 띠 안쪽 전부에서 이 공터들을 뺀 곳입니다.
	struct FClearing { FVector2D P; double R; };
	TArray<FClearing> Clearings;
	for (const FFieldMapMarker& M : Markers)
	{
		if (!OpensClearing(M.Kind)) continue;
		double R = M.Size > 0.0f ? M.Size * ClearingScale : 1500.0;
		// 이름 있는 구역과 발전기는 크기를 통일합니다. 공터 크기로 모듈 종류를 짐작하지 못하게 합니다.
		if (M.Kind == EFieldMapMarkerKind::Area || M.Kind == EFieldMapMarkerKind::Generator) R = AreaClearingSize * ClearingScale;
		if (M.Kind == EFieldMapMarkerKind::Exit) R = ExitClearingRadius;
		Clearings.Add({ FVector2D(M.Location), R });
	}
	const FVector2D Inner = Half - FVector2D(Area.FieldBand, Area.FieldBand);

	TArray<float> Mask;
	Mask.SetNumUninitialized(W * H);
	TArray<FColor> Pixels;
	Pixels.SetNumUninitialized(W * H);
	const FLinearColor Dark = ForestColor * 0.72f;
	for (int32 Y = 0; Y < H; ++Y)
	{
		for (int32 X = 0; X < W; ++X)
		{
			const FVector2D Local(((X + 0.5) / W * 2.0 - 1.0) * Half.X, ((Y + 0.5) / H * 2.0 - 1.0) * Half.Y);
			const FVector2D World = Area.Center + Local;
			// 숲 안쪽으로 얼마나 들어와 있는지(cm). 가장자리를 흔들어서 자연스러운 모양으로 만듭니다.
			double S = FMath::Min(Inner.X - FMath::Abs(Local.X), Inner.Y - FMath::Abs(Local.Y));
			for (const FClearing& C : Clearings) S = FMath::Min(S, FVector2D::Distance(World, C.P) - C.R);
			const float Wobble = (SmoothNoise(World.X, World.Y, 5000.0, Seed + 11) * 0.65f + SmoothNoise(World.X, World.Y, 1600.0, Seed + 12) * 0.35f) * 2.0f - 1.0f;
			S += Wobble * ForestEdgeNoise;
			const float Cover = FMath::SmoothStep(-140.0f, 140.0f, float(S));
			Mask[Y * W + X] = Cover;
			// 물감처럼 고르지 않게 칠하고, 가장자리는 물감이 고여 조금 진해집니다.
			const float Wash = 0.8f + 0.4f * SmoothNoise(World.X, World.Y, 2600.0, Seed + 13);
			const float Rim = S > 0.0 ? 1.0f - FMath::Clamp(float(S) / 320.0f, 0.0f, 1.0f) : 0.0f;
			FLinearColor C = FMath::Lerp(ForestColor, Dark, Rim * 0.55f);
			C.A = FMath::Clamp(Cover * ForestOpacity * Wash * (1.0f + Rim * 0.35f), 0.0f, 1.0f);
			Pixels[Y * W + X] = C.ToFColor(true);
		}
	}

	Forest = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
	if (!Forest) return;
	Forest->SRGB = true;
	Forest->Filter = TF_Bilinear;
	void* Data = Forest->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(Data, Pixels.GetData(), Pixels.Num() * sizeof(FColor));
	Forest->GetPlatformData()->Mips[0].BulkData.Unlock();
	Forest->UpdateResource();
	ForestBrush = FSlateBrush();
	ForestBrush.SetResourceObject(Forest);
	ForestBrush.ImageSize = FVector2D(W, H);

	// 인쇄된 소나무 기호: 숲 한가운데에만 찍습니다. 판마다 같은 자리입니다.
	Trees.Reset();
	FRandomStream R(Seed * 7 + 3);
	for (int32 Try = 0; Try < TreeMarks * 4 && Trees.Num() < TreeMarks; ++Try)
	{
		const float U = R.FRand(), V = R.FRand();
		const int32 PX = FMath::Clamp(int32(U * W), 0, W - 1), PY = FMath::Clamp(int32(V * H), 0, H - 1);
		if (Mask[PY * W + PX] < 0.9f) continue;
		Trees.Add(FVector3f(Area.Center.X + (U * 2.0f - 1.0f) * Half.X, Area.Center.Y + (V * 2.0f - 1.0f) * Half.Y, 0.35f + R.FRand() * 0.25f));
	}
	BuildTreeLayer();
}

void UFieldMapWidget::BuildTreeLayer()
{
	// 소나무 기호 1400개를 매번 선으로 그리면 패키징 게임에서 한 번에 100ms 넘게 걸려서, 배치가 바뀔 때 한 번만 그림으로 찍어 둡니다.
	using namespace FieldMap;
	const FVector2D Half = Area.HalfSize;
	if (Half.X <= 0.0 || Half.Y <= 0.0) return;
	const int32 W = TreeLayerResolution, H = FMath::Max(16, FMath::RoundToInt(TreeLayerResolution * Half.Y / Half.X));
	const double PxPerCm = W / (Half.X * 2.0);
	// 화면에 그릴 때와 같은 크기: 격자 한 칸의 1/55가 단위
	const double Unit = GridCell / 55.0 * PxPerCm;
	const double S = 2.3 * Unit;

	TArray<float> Cover;
	Cover.SetNumZeroed(W * H);
	auto Segment = [&](const FVector2D& A, const FVector2D& B, double HalfWidth, float Strength)
	{
		const int32 X0 = FMath::Max(0, FMath::FloorToInt(FMath::Min(A.X, B.X) - HalfWidth - 1)), X1 = FMath::Min(W - 1, FMath::CeilToInt(FMath::Max(A.X, B.X) + HalfWidth + 1));
		const int32 Y0 = FMath::Max(0, FMath::FloorToInt(FMath::Min(A.Y, B.Y) - HalfWidth - 1)), Y1 = FMath::Min(H - 1, FMath::CeilToInt(FMath::Max(A.Y, B.Y) + HalfWidth + 1));
		for (int32 Y = Y0; Y <= Y1; ++Y)
			for (int32 X = X0; X <= X1; ++X)
			{
				const double D = SegmentDistance(FVector2D(X + 0.5, Y + 0.5), A, B);
				const float C = FMath::Clamp(float(HalfWidth + 0.5 - D), 0.0f, 1.0f) * Strength;
				float& Out = Cover[Y * W + X];
				Out = FMath::Max(Out, C);
			}
	};
	for (const FVector3f& Tree : Trees)
	{
		const FVector2D P((Tree.X - Area.Center.X + Half.X) * PxPerCm, (Tree.Y - Area.Center.Y + Half.Y) * PxPerCm);
		const FVector2D Top = P + FVector2D(0, -S);
		Segment(P + FVector2D(-S * 0.7, S * 0.35), Top, 0.4 * Unit, Tree.Z);
		Segment(Top, P + FVector2D(S * 0.7, S * 0.35), 0.4 * Unit, Tree.Z);
		Segment(P + FVector2D(0, S * 0.35), P + FVector2D(0, S * 0.8), 0.35 * Unit, Tree.Z);
	}

	TArray<FColor> Pixels;
	Pixels.SetNumUninitialized(W * H);
	for (int32 i = 0; i < W * H; ++i)
	{
		FLinearColor C = Pine;
		C.A = Pine.A * Cover[i];
		Pixels[i] = C.ToFColor(true);
	}
	TreeLayer = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
	if (!TreeLayer) return;
	TreeLayer->SRGB = true;
	TreeLayer->Filter = TF_Bilinear;
	void* Data = TreeLayer->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(Data, Pixels.GetData(), Pixels.Num() * sizeof(FColor));
	TreeLayer->GetPlatformData()->Mips[0].BulkData.Unlock();
	TreeLayer->UpdateResource();
	TreeBrush = FSlateBrush();
	TreeBrush.SetResourceObject(TreeLayer);
	TreeBrush.ImageSize = FVector2D(W, H);
}

void UFieldMapWidget::BuildPaper(int32 Seed)
{
	PaperSeed = Seed;
	const int32 W = PaperResolution, H = FMath::RoundToInt(PaperResolution * DesignHeight / DesignWidth);
	FRandomStream R(Seed * 31 + 7);

	// 찢긴 가장자리 모양. 시드로 정해서 같은 판이면 모두 같은 종이를 봅니다.
	TArray<FVector2D> Outline;
	const double M = 0.03;
	const int32 PerEdge = 26;
	auto Edge = [&](FVector2D From, FVector2D To, FVector2D Inward)
	{
		for (int32 i = 0; i < PerEdge; ++i)
		{
			const double T = double(i) / PerEdge;
			const double Jag = (R.FRand() - 0.5) * M * 1.1 + (R.FRand() < 0.08 ? -M * 1.2 : 0.0);
			const FVector2D P = FMath::Lerp(From, To, T) + Inward * (M + Jag);
			Outline.Add(FVector2D(P.X * W, P.Y * H));
		}
	};
	Edge(FVector2D(0, 0), FVector2D(1, 0), FVector2D(0, 1));
	Edge(FVector2D(1, 0), FVector2D(1, 1), FVector2D(-1, 0));
	Edge(FVector2D(1, 1), FVector2D(0, 1), FVector2D(0, -1));
	Edge(FVector2D(0, 1), FVector2D(0, 0), FVector2D(1, 0));

	const float Worn = W * 0.04f;
	const FLinearColor Light = FLinearColor::FromSRGBColor(FColor(214, 210, 198));
	const FLinearColor Dark = FLinearColor::FromSRGBColor(FColor(150, 146, 134));
	TArray<FColor> Pixels;
	Pixels.SetNumUninitialized(W * H);
	for (int32 Y = 0; Y < H; ++Y)
	{
		for (int32 X = 0; X < W; ++X)
		{
			const FVector2D P(X + 0.5, Y + 0.5);
			FColor& Out = Pixels[Y * W + X];
			const float Border = float(FMath::Min(FMath::Min(P.X, W - P.X), FMath::Min(P.Y, H - P.Y)));
			const bool bNearEdge = Border < Worn + W * 0.07f;
			if (bNearEdge && !FieldMap::Inside(Outline, P)) { Out = FColor(0, 0, 0, 0); continue; }
			// 회갈색 종이에 큰 얼룩과 작은 결을 얹고, 접힌 자국을 넣습니다.
			FLinearColor C = FMath::Lerp(Light, Dark, FieldMap::SmoothNoise(X, Y, W * 0.18, Seed) * 0.45f);
			C *= 0.95f + FieldMap::Hash(X, Y, Seed) * 0.06f;
			if (FMath::Abs(P.X - W / 2.0f) < 1.5f || FMath::Abs(P.Y - H / 2.0f) < 1.5f) C *= 0.85f;
			float Edge2 = TNumericLimits<float>::Max();
			if (bNearEdge)
				for (int32 i = 0, j = Outline.Num() - 1; i < Outline.Num(); j = i++) Edge2 = FMath::Min(Edge2, FieldMap::SegmentDistance(P, Outline[j], Outline[i]));
			if (Edge2 < Worn) C *= 0.8f + 0.2f * (Edge2 / Worn);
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

	// 화면을 어둡게 덮고, 가운데에 종이 한 장을 크게 펼칩니다. 손에 든 지도에 그릴 때는 종이만 꽉 채웁니다.
	// 종이 안은 설계 크기(960×800) 단위로 그려서 해상도와 상관없이 같은 모양입니다.
	if (!bDrawnOnItem) FSlateDrawElement::MakeBox(Elements, L, AllottedGeometry.ToPaintGeometry(), White, ESlateDrawEffect::None, FLinearColor(0, 0, 0, ScreenDim) * Tint);
	const float Fraction = bDrawnOnItem ? 1.0f : SheetScreenFraction;
	const float FitScale = float(FMath::Min(Screen.X * Fraction / DesignWidth, Screen.Y * Fraction / DesignHeight));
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
	// Draws an icon centred on Pos; returns false if there is no such icon
	auto Icon = [&](FName Key, const FVector2D& Pos, double IconExtent, float Opacity = 1.0f)
	{
		const FSlateBrush* Brush = IconBrushes.Find(Key);
		if (!Brush || !Brush->GetResourceObject()) return false;
		FSlateDrawElement::MakeBox(Elements, L, Geometry.ToPaintGeometry(FVector2D(IconExtent, IconExtent), FSlateLayoutTransform(Pos - FVector2D(IconExtent, IconExtent) * 0.5)),
			Brush, ESlateDrawEffect::None, FLinearColor(1, 1, 1, Opacity) * Tint);
		return true;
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
	const double Pad = Short * 0.1;
	const double Scale = FMath::Min((Size.X - Pad * 2) / (Area.HalfSize.X * 2), (Size.Y - Pad * 2) / (Area.HalfSize.Y * 2));
	const FVector2D Origin(Size.X * 0.5, Size.Y * 0.5);
	// 화면 오른쪽이 월드 +X, 아래쪽이 +Y입니다(위에서 내려다본 방향). 바라보는 방향 Yaw가 그대로 화면 각도가 됩니다.
	auto ToSheet = [&](const FVector& World) { return Origin + (FVector2D(World) - Area.Center) * Scale; };
	const double Cell = GridCell * Scale;
	const double U = FMath::Max(0.8, Cell / 55.0);
	const float FontPx = float(FMath::Clamp(Cell * 0.24, 14.0, 30.0));
	const FSlateFontInfo Label = SilentFog::Font(FMath::RoundToInt(FontPx * 0.66f));
	const FSlateFontInfo OldSmall = SilentFog::OldMapFont(FMath::RoundToInt(FontPx * 0.8f));
	const FVector2D TopLeft = Origin - Area.HalfSize * Scale, BottomRight = Origin + Area.HalfSize * Scale;
	const double IconExtent = IconSize * U;
	// 무엇인지 숨긴 곳(모듈·발전기·탈출구): 손으로 쓴 듯한 물음표만 찍습니다
	const FName UnknownIcon(TEXT("Unknown"));
	const FSlateFontInfo UnknownFont = SilentFog::OldMapFont(FMath::RoundToInt(IconExtent * 0.95));
	auto Unknown = [&](const FVector2D& Pos) { Text(TEXT("?"), Pos, UnknownFont, Alpha(Ink, 0.9f)); };

	// 숲: 물감처럼 칠한 녹색과 그 위에 찍힌 작은 소나무
	if (Forest) FSlateDrawElement::MakeBox(Elements, L, Geometry.ToPaintGeometry(BottomRight - TopLeft, FSlateLayoutTransform(TopLeft)), &ForestBrush, ESlateDrawEffect::None, Tint);
	++L;
	if (TreeLayer) FSlateDrawElement::MakeBox(Elements, L, Geometry.ToPaintGeometry(BottomRight - TopLeft, FSlateLayoutTransform(TopLeft)), &TreeBrush, ESlateDrawEffect::None, Tint);

	// 100m 좌표 격자와 테두리, 가장자리의 A.. / 1.. 글자
	{
		const int32 Cols = FMath::Max(1, FMath::RoundToInt(Area.HalfSize.X * 2 / GridCell)), Rows = FMath::Max(1, FMath::RoundToInt(Area.HalfSize.Y * 2 / GridCell));
		for (int32 c = 0; c <= Cols; ++c)
		{
			const double X = TopLeft.X + c * Cell;
			Lines({ FVector2D(X, TopLeft.Y), FVector2D(X, BottomRight.Y) }, Alpha(Ink, 0.32f), 1.0f);
			if (c < Cols) Text(FString::FromInt(c + 1), FVector2D(X + Cell * 0.5, TopLeft.Y - FontPx * 0.9), OldSmall, Alpha(Ink, 0.8f));
		}
		for (int32 r = 0; r <= Rows; ++r)
		{
			const double Y = TopLeft.Y + r * Cell;
			Lines({ FVector2D(TopLeft.X, Y), FVector2D(BottomRight.X, Y) }, Alpha(Ink, 0.32f), 1.0f);
			if (r < Rows) Text(FString::Chr(TCHAR('A' + r)), FVector2D(TopLeft.X - FontPx * 1.0, Y + Cell * 0.5), OldSmall, Alpha(Ink, 0.8f));
		}
		Lines({ TopLeft, FVector2D(BottomRight.X, TopLeft.Y), BottomRight, FVector2D(TopLeft.X, BottomRight.Y), TopLeft }, Alpha(Ink, 0.85f), float(1.4 * U));
	}

	// ---------- Marks: places first, then the players on top ----------
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (const FFieldMapMarker& M : Markers)
		{
			const bool bPlayer = M.Kind == EFieldMapMarkerKind::Self || M.Kind == EFieldMapMarkerKind::Teammate || M.Kind == EFieldMapMarkerKind::DownedTeammate;
			if (bPlayer != (Pass == 1)) continue;
			const FVector2D P = ToSheet(M.Location);
			switch (M.Kind)
			{
			case EFieldMapMarkerKind::Area:
			case EFieldMapMarkerKind::Start:
			{
				// 모듈: 종류별 그림과 이름. 공터는 작게, 이름 없이 그립니다. 쉘터는 예전 출발 지점 그림에 쉘터 이름을 붙입니다.
				const bool bClearing = M.IconKey == TEXT("Clearing");
				const double Extent = IconExtent * (bClearing ? 0.7 : 1.0);
				if (M.IconKey == UnknownIcon)
				{
					Unknown(P);
				}
				else if (!Icon(M.IconKey, P, Extent))
				{
					const double W = Extent * 0.8;
					Lines({ P + FVector2D(-W / 2, -W / 3), P + FVector2D(W / 2, -W / 3), P + FVector2D(W / 2, W / 3), P + FVector2D(-W / 2, W / 3), P + FVector2D(-W / 2, -W / 3) }, Alpha(Ink, 0.7f), float(U));
				}
				const FString Name = M.Kind == EFieldMapMarkerKind::Start && M.Label.IsEmpty() ? TEXT("출발") : M.Label.ToString();
				if (!Name.IsEmpty()) Text(Name, P + FVector2D(0, Extent * 0.5 + FontPx * 0.55), Label, Alpha(Ink, 0.9f));
				break;
			}
			case EFieldMapMarkerKind::Generator:
			{
				if (M.IconKey == UnknownIcon) { Unknown(P); break; }
				// 발전기: 그림 둘레에 수리한 만큼 붉은 호가 차오르고, 켜지면 초록 원과 "켜짐"
				const bool bOn = M.Progress >= 1.0f;
				const double R = IconExtent * 0.62;
				if (bOn) Lines(CirclePoints(P, R, 36), Alpha(Green, 0.9f), float(2.0 * U));
				else if (M.Progress > 0.0f)
				{
					TArray<FVector2D> Arc;
					const int32 Steps = FMath::Max(2, FMath::CeilToInt(36 * M.Progress));
					for (int32 i = 0; i <= Steps; ++i) { const double A = -PI / 2 + 2 * PI * M.Progress * i / Steps; Arc.Add(P + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R); }
					Lines(Arc, Alpha(Red, 0.85f), float(2.0 * U));
				}
				if (!Icon(TEXT("Generator"), P, IconExtent)) Lines(CirclePoints(P, R * 0.8), Alpha(Ink, 0.8f), float(1.3 * U));
				const FString State = bOn ? TEXT("켜짐") : M.Progress > 0.0f ? FString::Printf(TEXT("%d%%"), FMath::RoundToInt(M.Progress * 100)) : TEXT("꺼짐");
				Text(State, P + FVector2D(0, R + FontPx * 0.55), Label, bOn ? Green : Alpha(Ink, 0.9f));
				break;
			}
			case EFieldMapMarkerKind::Exit:
			{
				if (M.IconKey == UnknownIcon) { Unknown(P); break; }
				// 탈출구: 붉은 해치 도장. 잠겨 있으면 흐리게 찍히고 자물쇠가 붙습니다.
				const double Extent = IconExtent * 1.15;
				if (!Icon(TEXT("Exit"), P, Extent, M.bOpen ? 1.0f : 0.55f)) Lines(CirclePoints(P, Extent * 0.45), Alpha(Red, M.bOpen ? 1.0f : 0.55f), float(2.0 * U));
				if (!M.bOpen)
				{
					const FVector2D Lock = P + FVector2D(Extent * 0.5, -Extent * 0.42);
					const double S = 5 * U;
					TArray<FVector2D> Shackle;
					for (int32 i = 0; i <= 10; ++i) { const double A = PI + PI * i / 10; Shackle.Add(Lock + FVector2D(FMath::Cos(A), FMath::Sin(A)) * S * 0.6 + FVector2D(0, -S * 0.3)); }
					Lines(Shackle, Alpha(Ink, 0.85f), float(1.2 * U));
					Box(Lock + FVector2D(-S * 0.85, -S * 0.3), FVector2D(S * 1.7, S * 1.3), Alpha(Ink, 0.85f));
				}
				Text(M.bOpen ? TEXT("탈출구 · 열림") : TEXT("탈출구 · 잠김"), P + FVector2D(0, Extent * 0.5 + FontPx * 0.55), Label, M.bOpen ? Red : Alpha(Ink, 0.9f));
				break;
			}
			case EFieldMapMarkerKind::Landfill:
			case EFieldMapMarkerKind::Altar:
			case EFieldMapMarkerKind::SoundNest:
			{
				// 폐기물 의뢰의 목적지: 손으로 두 번 그린 붉은 동그라미와 위쪽 글씨. 모듈 그림과 이름 위에 겹쳐 그립니다
				const double R = IconExtent * 0.95;
				TArray<FVector2D> Ring, Ring2;
				for (int32 i = 0; i <= 40; ++i)
				{
					const double A = 2 * PI * i / 40 * 1.08 - 0.3;
					Ring.Add(P + FVector2D(FMath::Cos(A) * R * 1.08, FMath::Sin(A) * R * 0.92));
					Ring2.Add(P + FVector2D(FMath::Cos(A + 0.4) * R * 1.02, FMath::Sin(A + 0.4) * R * 0.98));
				}
				Lines(Ring, Alpha(Red, 0.9f), float(2.2 * U));
				Lines(Ring2, Alpha(Red, 0.55f), float(1.3 * U));
				Text(M.Kind == EFieldMapMarkerKind::Altar ? TEXT("의식 치르는 곳") : M.Kind == EFieldMapMarkerKind::SoundNest ? TEXT("축음기가 있는 곳") : TEXT("폐기물 버리는 곳"), P - FVector2D(0, R + FontPx * 0.6), Label, Red);
				break;
			}
			case EFieldMapMarkerKind::Self:
			{
				// 나: 바라보는 쪽을 가리키는 붉은 화살촉과 옅은 원, 옆에 내 번호
				Lines(CirclePoints(P, 11 * U), Alpha(Red, 0.4f), float(U));
				Fill(Rotated({ FVector2D(9, 0), FVector2D(-6, 6), FVector2D(-2.5, 0), FVector2D(-6, -6) }, P, FMath::DegreesToRadians(M.Yaw), U), Red);
				if (M.Number > 0) Text(FString::FromInt(M.Number), P + FVector2D(11 * U, -7 * U), OldSmall, Red, false);
				break;
			}
			case EFieldMapMarkerKind::Teammate:
			{
				Fill(CirclePoints(P, 4 * U, 16), Alpha(Ink, 0.95f));
				Lines(CirclePoints(P, 6.8 * U), Alpha(Ink, 0.5f), float(0.8 * U));
				if (M.Number > 0) Text(FString::FromInt(M.Number), P + FVector2D(8 * U, -7 * U), OldSmall, Alpha(Ink, 0.95f), false);
				break;
			}
			case EFieldMapMarkerKind::DownedTeammate:
			{
				// 기절한 팀원: 작은 해골
				Fill(CirclePoints(P + FVector2D(0, -1.5 * U), 5 * U, 16), Alpha(Ink, 0.9f));
				Box(P + FVector2D(-3 * U, 1.5 * U), FVector2D(6 * U, 3.5 * U), Alpha(Ink, 0.9f));
				Fill(CirclePoints(P + FVector2D(-1.9 * U, -1.5 * U), 1.3 * U, 10), PaperInk);
				Fill(CirclePoints(P + FVector2D(1.9 * U, -1.5 * U), 1.3 * U, 10), PaperInk);
				Box(P + FVector2D(-0.5 * U, 2.2 * U), FVector2D(U, 2.8 * U), PaperInk);
				if (M.Number > 0) Text(FString::FromInt(M.Number), P + FVector2D(8 * U, -7 * U), OldSmall, Alpha(Ink, 0.95f), false);
				break;
			}
			case EFieldMapMarkerKind::Monster:
			{
				// 개발용: 종류별 붉은 그림. 그림이 없는 괴물은 붉은 눈 두 개
				if (Icon(M.IconKey, P, IconExtent * 0.8)) break;
				TArray<FVector2D> Smudge;
				for (int32 i = 0; i <= 20; ++i) { const double A = 2 * PI * i / 20; Smudge.Add(P + FVector2D(FMath::Cos(A) * 8, FMath::Sin(A) * 5.5) * U); }
				Fill(Smudge, FLinearColor(0.02f, 0.004f, 0.002f, 0.55f));
				Fill(CirclePoints(P + FVector2D(-3 * U, 0), 1.5 * U, 10), Red);
				Fill(CirclePoints(P + FVector2D(3 * U, 0), 1.5 * U, 10), Red);
				break;
			}
			}
		}
	}

	// ---------- North arrow, sheet name, scale bar ----------
	{
		// 북쪽 화살표: 한쪽은 잉크, 한쪽은 종이색인 가는 삼각형
		const FVector2D Base(BottomRight.X - Cell * 0.3, TopLeft.Y + Cell * 0.62);
		const double R = Cell * 0.26;
		const FVector2D Tip = Base + FVector2D(0, -R * 1.5);
		Fill({ Tip, Base, Base + FVector2D(-R * 0.42, R * 0.35) }, Alpha(Ink, 0.9f));
		Fill({ Tip, Base, Base + FVector2D(R * 0.42, R * 0.35) }, Alpha(PaperInk, 0.95f));
		Lines({ Tip, Base + FVector2D(-R * 0.42, R * 0.35), Base, Base + FVector2D(R * 0.42, R * 0.35), Tip }, Alpha(Ink, 0.9f), 1.0f);
		Text(TEXT("N"), Tip + FVector2D(0, -R * 0.45), SilentFog::OldMapFont(FMath::RoundToInt(R * 0.6)), Alpha(Ink, 0.9f));
	}
	{
		// 지도 이름
		const FSlateFontInfo TitleFont = SilentFog::Font(FMath::RoundToInt(FontPx * 0.85f));
		Text(Area.Name.ToString(), FVector2D(TopLeft.X, BottomRight.Y + FontPx * 1.3), TitleFont, Alpha(Ink, 0.9f), false);
	}
	{
		// 축척: 흑백 칸 네 개가 100m
		const double X = BottomRight.X - Cell, Y = BottomRight.Y + FontPx * 1.5, H = FMath::Max(4.0, FontPx * 0.3);
		for (int32 i = 0; i < 4; ++i) Box(FVector2D(X + i * Cell / 4, Y - H / 2), FVector2D(Cell / 4, H), (i % 2) ? Alpha(PaperInk, 0.9f) : Alpha(Ink, 0.85f));
		Lines({ FVector2D(X, Y - H / 2), FVector2D(X + Cell, Y - H / 2), FVector2D(X + Cell, Y + H / 2), FVector2D(X, Y + H / 2), FVector2D(X, Y - H / 2) }, Alpha(Ink, 0.9f), 1.0f);
		const int32 Metres = FMath::RoundToInt(GridCell / 100.0f);
		Text(TEXT("0"), FVector2D(X, Y - H - FontPx * 0.5), OldSmall, Alpha(Ink, 0.9f));
		Text(FString::Printf(TEXT("%d m"), Metres), FVector2D(X + Cell, Y - H - FontPx * 0.5), OldSmall, Alpha(Ink, 0.9f));
	}
	// 종이 아래, 화면의 다른 안내와 같은 글씨로 닫는 법을 적습니다.
	if (!bDrawnOnItem) Text(CloseHint.ToString(), FVector2D(Size.X * 0.5, Size.Y + 26), SilentFog::Font(15), SilentFog::Ivory.CopyWithNewOpacity(0.75f));
	return L;
}
