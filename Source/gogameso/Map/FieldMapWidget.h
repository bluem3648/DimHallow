#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Map/FieldMapMarkers.h"
#include "FieldMapWidget.generated.h"

class UTexture2D;

/**
 *  The field map drawn as a worn military survey sheet: grey-beige folded paper with torn edges, the forest as a green wash
 *  with printed pines, clearings and the field band left as bare paper, a coordinate grid, and printed icons for the modules,
 *  generators, the exit and the players, all live.
 *  The paper and the icons are textures; the forest, the grid and the marks are drawn from the generated layout, so new modules
 *  and new maps need no map art beyond an icon.
 *  Shown over the whole screen while the player reads the map (AMapItem): the view dims and the sheet lies in the middle.
 *  The same widget also draws the sheet in the holder's hand (SetDrawnOnItem), filling its whole area
 */
UCLASS()
class GOGAMESO_API UFieldMapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Size the sheet is designed at; the drawing scales with the widget */
	static constexpr float DesignWidth = 960.0f;
	static constexpr float DesignHeight = 800.0f;

	/** Draws only the sheet, filling the widget, with no dimmed screen behind it and no hint under it. For the map in the player's hand */
	void SetDrawnOnItem(bool bOnItem) { bDrawnOnItem = bOnItem; }

	/** Gathers the marks for this moment and loads what drawing them needs. Done every tick on screen; call it before drawing the widget off screen */
	void Refresh();

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

	/** Paper of the sheet: worn folded survey paper, transparent outside its torn edge. Without it the paper is generated */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look")
	TSoftObjectPtr<UTexture2D> PaperTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/FieldMap/T_FieldMapPaper.T_FieldMapPaper")));

	/** Folder of the icons. A mark with IconKey Barn is drawn with T_MapIcon_Barn from here; a missing icon falls back to a drawn mark */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look")
	FString IconFolder = TEXT("/Game/UI/FieldMap/Icons");

	/** Icon size on the sheet at the usual zoom, in sheet units (the sheet is 960 wide) */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look", meta = (ClampMin = 4, ClampMax = 120))
	float IconSize = 22.0f;

	/** Width of the generated paper texture, used only when PaperTexture is missing; its height follows the sheet's shape */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look", meta = (ClampMin = 128, ClampMax = 2048))
	int32 PaperResolution = 1280;

	/** Width of the forest wash texture over the play area. Higher gives smoother edges and takes longer to build once per round */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look", meta = (ClampMin = 64, ClampMax = 2048))
	int32 ForestResolution = 512;

	/** Colour of the forest wash */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look")
	FLinearColor ForestColor = FLinearColor::FromSRGBColor(FColor(82, 92, 70));

	/** How strongly the forest wash covers the paper, 0 to 1 */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look", meta = (ClampMin = 0, ClampMax = 1))
	float ForestOpacity = 0.6f;

	/** How far the forest edge wanders in and out, so clearings and the field band have ragged natural edges */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look", meta = (ClampMin = 0, Units = "cm"))
	float ForestEdgeNoise = 600.0f;

	/** Radius of the bare ground around a module, as a share of its slot's side. Above 0.5 takes in the transition to the forest around it */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look", meta = (ClampMin = 0.1, ClampMax = 3))
	float ClearingScale = 1.1f;

	/** Every named area opens a clearing as if it were this wide, so the clearing size does not give away how big, and so which kind, the module is */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look", meta = (ClampMin = 100, Units = "cm"))
	float AreaClearingSize = 4000.0f;

	/** Bare ground around a generator, which has no slot size on the map */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look", meta = (ClampMin = 0, Units = "cm"))
	float GeneratorClearingRadius = 3500.0f;

	/** Bare ground around the exit */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look", meta = (ClampMin = 0, Units = "cm"))
	float ExitClearingRadius = 4500.0f;

	/** Printed pine marks scattered over the forest */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look", meta = (ClampMin = 0, ClampMax = 6000))
	int32 TreeMarks = 1400;

	/** Width of the texture the pine marks are printed into once per layout. Drawing them as lines every time was far too slow in packaged games */
	UPROPERTY(EditDefaultsOnly, Category="Field Map|Look", meta = (ClampMin = 256, ClampMax = 4096))
	int32 TreeLayerResolution = 1536;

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
	/** Builds aged paper for a seed: stains, fibres, folds and singed torn edges. Only used when PaperTexture is missing */
	void BuildPaper(int32 Seed);

	/** Builds the forest wash and picks the pine marks for this layout: forest everywhere inside the field band except the clearings */
	void BuildForest();

	/** Brush for an icon, loading it the first time; null if there is no such icon */
	const FSlateBrush* GetIcon(FName Key);

	/** Paper the sheet is drawn on */
	UPROPERTY(Transient) TObjectPtr<UTexture2D> Paper;
	int32 PaperSeed = INDEX_NONE;
	/** Brush that draws Paper; kept alive with the widget for the renderer */
	FSlateBrush PaperBrush;

	/** Forest wash over the play area, the layout it was built for, and the pine marks in world space with their shade */
	UPROPERTY(Transient) TObjectPtr<UTexture2D> Forest;
	FSlateBrush ForestBrush;
	uint32 ForestSignature = 0;
	TArray<FVector3f> Trees;

	/** The pine marks printed once into a texture over the play area, drawn as a single image */
	UPROPERTY(Transient) TObjectPtr<UTexture2D> TreeLayer;
	FSlateBrush TreeBrush;

	/** Prints the pine marks into TreeLayer */
	void BuildTreeLayer();

	/** Loaded icons and their brushes; a key maps to null when its icon doesn't exist */
	UPROPERTY(Transient) TMap<FName, TObjectPtr<UTexture2D>> IconTextures;
	TMap<FName, FSlateBrush> IconBrushes;

	/** If true, only the sheet is drawn, filling the widget */
	bool bDrawnOnItem = false;

	/** Marks gathered this frame */
	TArray<FFieldMapMarker> Markers;
	FFieldMapArea Area;
};
