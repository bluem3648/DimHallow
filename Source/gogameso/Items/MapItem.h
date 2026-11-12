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
class GOGAMESO_API AMapItem : public AItemBase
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

	/** The open map screen on the holder's computer, or null */
	UPROPERTY(Transient)
	TObjectPtr<UFieldMapWidget> MapWidget;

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
};
