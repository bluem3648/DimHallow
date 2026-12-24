#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InventoryWidget.generated.h"

class UBorder;
class UHorizontalBox;
class UImage;
class UTextBlock;

/**
 *  Inventory bar for the local player.
 *  Builds one square cell per inventory slot inside SlotBox, with the slot number above it.
 *  A cell shows the item's icon, or its label when the item has no icon. The selected cell gets a white outline.
 *  Only displays state; the inventory component on the pawn owns it
 */
UCLASS()
class DIMHALLOW_API UInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

protected:

	/** Row that receives the slot cells. Place and anchor it in the widget blueprint */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UHorizontalBox> SlotBox;

	/** Width and height of a cell, including its outline */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory|UI", meta = (ClampMin = 16))
	float CellSize = 96.0f;

	/** Thickness of the outline around a cell */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory|UI", meta = (ClampMin = 0))
	float OutlineThickness = 3.0f;

	/** Space between the outline and the icon or label inside a cell */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory|UI", meta = (ClampMin = 0))
	float CellPadding = 6.0f;

	/** Space between neighbouring cells */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory|UI", meta = (ClampMin = 0))
	float CellSpacing = 8.0f;

	/** Font size of the item label. Long labels wrap and shrink further to stay inside the cell */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory|UI", meta = (ClampMin = 1))
	int32 LabelFontSize = 14;

	/** Font size of the slot number above each cell */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory|UI", meta = (ClampMin = 1))
	int32 NumberFontSize = 12;

	/** Font size of the upgrade mark (+1, +2...) in the top-right corner of a cell, kept small so it never meets the slot number */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory|UI", meta = (ClampMin = 1))
	int32 UpgradeFontSize = 11;

	/** Fill color of a cell */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory|UI")
	FLinearColor CellColor = FLinearColor(0.035f, 0.035f, 0.035f, 0.85f);

	/** Outline color of a cell that isn't selected */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory|UI")
	FLinearColor OutlineColor = FLinearColor(0.25f, 0.25f, 0.25f, 0.9f);

	/** Outline color of the selected cell */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory|UI")
	FLinearColor SelectedOutlineColor = FLinearColor::White;

	/** Widgets of one cell, created at runtime and kept alive by CellWidgets */
	struct FSlotCell
	{
		/** Outer border whose color draws the outline */
		UBorder* Outline = nullptr;

		/** Item picture */
		UImage* Icon = nullptr;

		/** Item label, shown when there's no picture */
		UTextBlock* Label = nullptr;

		/** Upgrade step in the top-right corner, empty for items that were never upgraded */
		UTextBlock* Upgrade = nullptr;
	};

	/** Cells in slot order */
	TArray<FSlotCell> Cells;

	/** Keeps the runtime cell widgets alive */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> CellWidgets;

	/** Refreshes the cells from the local pawn's inventory, building them when the slot count changes */
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Clears SlotBox and creates SlotCount cells */
	void BuildCells(int32 SlotCount);
};
