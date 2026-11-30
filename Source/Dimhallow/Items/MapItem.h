#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "MapItem.generated.h"

class UFieldMapWidget;

/**
 *  Field map item. Clicking spreads the parchment map over the screen, clicking again folds it away.
 *  The sheet shows the generators, the exit, named areas and every player live (UFieldMapWidget).
 *  While it is open the holder can only walk slowly. Only the holder sees the sheet; others see the map in hand
 */
UCLASS()
class DIMHALLOW_API AMapItem : public AItemBase
{
	GENERATED_BODY()

protected:

	/** If true, the map is open and being read. Synced to all players */
	UPROPERTY(ReplicatedUsing = OnRep_Open, BlueprintReadOnly, Category="Map")
	bool bOpen = false;

	/** Fastest the holder walks while reading the map; running is not possible */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Map", meta = (ClampMin = 0, Units = "cm/s"))
	float ReadingMoveSpeed = 150.0f;

	/** Screen the map is drawn on while open */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Map")
	TSubclassOf<UFieldMapWidget> MapWidgetClass;

	/** Layer of the map screen among the other screens: above the HUD, below the Tab and Esc menus */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Map", meta = (ClampMin = 0))
	int32 MapWidgetZOrder = 40;

	/** Heard by the reader alone as the map is unfolded */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Map|Sound")
	TObjectPtr<class USoundBase> OpenSound;

	/** The open map screen on the holder's computer, or null */
	UPROPERTY(Transient)
	TObjectPtr<UFieldMapWidget> MapWidget;

	/** Material of the sheet in hand and on the ground. Its texture parameter "Sheet" gets the live map on the holder's computer */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Map|Sheet")
	TObjectPtr<class UMaterialInterface> SheetMaterial;

	/** Width in pixels of the live map drawn on the sheet in hand; the height follows the sheet's shape */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Map|Sheet", meta = (ClampMin = 128, ClampMax = 2048))
	int32 SheetResolution = 1024;

	/** How much the sheet glows on its own, so the map can be read in the dark without a light. 0 shows it only where light falls */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Map|Sheet", meta = (ClampMin = 0, ClampMax = 2))
	float SheetGlow = 0.08f;

	/** How often the live map on the sheet in hand is redrawn */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Map|Sheet", meta = (ClampMin = 0.02, Units = "s"))
	float SheetRefreshInterval = 0.2f;

	/** Sheet material with the live map, the picture it shows, the widget that draws it and what draws the widget into the picture.
	 *  Only made on the holder's computer; everyone else sees blank paper in the holder's hand */
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> SheetMaterialInstance;

	/** Sheet material for the map in someone else's hand: blank paper that does not glow, so it only shows where light falls */
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> UnlitSheetMaterialInstance;

	UPROPERTY(Transient)
	TObjectPtr<class UTextureRenderTarget2D> SheetTarget;

	UPROPERTY(Transient)
	TObjectPtr<UFieldMapWidget> SheetWidget;

	TSharedPtr<class FWidgetRenderer> SheetRenderer;

	/** Time until the sheet in hand is redrawn */
	float SheetRefreshTimer = 0.0f;

public:

	/** Constructor */
	AMapItem();

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Returns true while the map is open */
	UFUNCTION(BlueprintPure, Category="Map")
	bool IsOpen() const { return bOpen; }

	/** Returns the fastest the holder walks while reading */
	float GetReadingMoveSpeed() const { return ReadingMoveSpeed; }

	/** Adds "펼침" to the slot label while the map is open */
	virtual FText GetSlotLabel() const override;

	/** Server: folds the map away when the holder goes down, escapes or the round ends */
	virtual void Tick(float DeltaSeconds) override;

protected:

	/** Opens the map or folds it away */
	virtual void StartUse() override;

	/** Folds the map when it leaves the holder's hands */
	virtual void ApplyHeldState() override;

	/** Takes the map screen away with the item */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Called on clients when the open state is replicated */
	UFUNCTION()
	void OnRep_Open();

	/** Shows the map screen on the holder's own computer while open, removes it otherwise */
	void UpdateSheet();

	/** Holder's computer: draws the live map onto the sheet in hand. Other computers keep the blank paper */
	void UpdateSheetInHand(float DeltaSeconds);

	/** Other computers: keeps the map in the holder's hand from glowing, so it looks like any other object in the dark */
	void UpdateSheetInOtherHand();

	/** Applies the sheet material to the mesh */
	virtual void BeginPlay() override;
};
