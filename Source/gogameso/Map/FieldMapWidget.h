#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Map/FieldMapMarkers.h"
#include "FieldMapWidget.generated.h"

class UTexture2D;

/**
 *  The field map drawn as an old parchment treasure map: singed torn edges, stains, brown ink, a compass rose,
 *  a 100 m grid, and live marks for the generators, the exit, named areas and the players.
 *  Everything is drawn in code from the generated layout, so new modules and new maps need no map art.
 *  Shown over the whole screen while the player reads the map (AMapItem): the view dims and the sheet lies in the middle
 */
UCLASS()
class GOGAMESO_API UFieldMapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Size the sheet is designed at; the drawing scales with the widget */
	static constexpr float DesignWidth = 960.0f;
	static constexpr float DesignHeight = 800.0f;

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

	/** Width of the paper texture; its height follows the sheet's shape */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look", meta = (ClampMin = 128, ClampMax = 2048))
	int32 PaperResolution = 1280;

	/** Pine marks scattered over the forest */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look", meta = (ClampMin = 0, ClampMax = 3000))
	int32 TreeMarks = 650;

	/** Grid cell on the ground */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look", meta = (ClampMin = 1000, Units = "cm"))
	float GridCell = 10000.0f;

	/** How much of the screen's height (or width) the sheet takes */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look", meta = (ClampMin = 0.3, ClampMax = 1))
	float SheetScreenFraction = 0.86f;

	/** How dark the game behind the sheet gets, 0 to 1 */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look", meta = (ClampMin = 0, ClampMax = 1))
	float ScreenDim = 0.6f;

	/** Written under the sheet */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Text")
	FText CloseHint = NSLOCTEXT("FieldMap", "CloseHint", "좌클릭 · 지도 접기");

private:
	/** Builds the aged paper for a seed: stains, fibres, folds and singed torn edges, transparent outside the tear */
	void BuildPaper(int32 Seed);

	/** Paper the sheet is drawn on, rebuilt when the round's seed changes */
	UPROPERTY(Transient) TObjectPtr<UTexture2D> Paper;
	int32 PaperSeed = INDEX_NONE;
	/** Brush that draws Paper; kept alive with the widget for the renderer */
	FSlateBrush PaperBrush;
	/** Tear outline in sheet units (0..1), used to keep ink off the singed rim */
	TArray<FVector2D> TearOutline;

	/** Marks gathered this frame */
	TArray<FFieldMapMarker> Markers;
	FFieldMapArea Area;
};
