// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MapGenItemArea.generated.h"

class AItemBase;
class UStaticMesh;
class UBillboardComponent;
class UBoxComponent;
class UTextRenderComponent;

/**
 *  Box inside a module level where an item may be left lying around. When the map is ready, the server rolls
 *  the director's item table (which includes a weight for nothing) for every area of the placed modules and puts the item on a floor
 *  inside the box. The box is drawn in the editor only.
 */
UCLASS()
class DIMHALLOW_API AMapGenItemArea : public AActor
{
	GENERATED_BODY()

	/** Area the item may appear in. Drawn in the editor, no collision */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UBoxComponent* Area;

	/** Editor-only label marking the area */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UTextRenderComponent* Label;

#if WITH_EDITORONLY_DATA
	/** Editor icon so the area can be clicked even when the box is large */
	UPROPERTY()
	UBillboardComponent* Sprite;
#endif

public:

	/** If true the item faces a random direction, otherwise it keeps the area's yaw */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item Area")
	bool bRandomYaw = true;

	/** If true this area holds the team's starting equipment (AMapGenDirector::StartingItems) instead of a random draw */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item Area")
	bool bStartingItems = false;

	/**
	 *  If true this area is one player's table for the items they bought at the shop. The game mode gives each player
	 *  the next free one by TableOrder, puts TableMesh on the ground under it and lays their items on top.
	 *  Skipped by the random draw
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item Area")
	bool bBoughtItems = false;

	/** Order in which bought item tables are handed out to players */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item Area", meta = (EditCondition = "bBoughtItems"))
	int32 TableOrder = 0;

	/** Table put on the ground under this area when a player gets it. None leaves the area as it is */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item Area", meta = (EditCondition = "bBoughtItems"))
	TObjectPtr<UStaticMesh> TableMesh;

	/** Scale of the table put under this area */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item Area", meta = (EditCondition = "bBoughtItems"))
	FVector TableScale = FVector::OneVector;

	/** Random spots tried before giving up when there is no free floor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item Area", meta = (ClampMin = 1))
	int32 MaxTries = 8;

	/** Constructor */
	AMapGenItemArea();

	/**
	 *  Server: moves a freshly spawned item onto a free spot of floor inside the box.
	 *  Uses the same rules as dropping an item (flat floor, no overlap). Returns false if no spot was found
	 */
	bool PlaceItem(AItemBase* Item, const FRandomStream& Rng) const;

	/** Half size of the box, scaled */
	FVector GetAreaExtent() const;

	/**
	 *  Server: adds another bought item table area like this one, moved by Step, with the next TableOrder.
	 *  For when the team bought more than the tables placed in the level can hold
	 */
	AMapGenItemArea* SpawnNextTableArea(const FVector& Step) const;

	/** Stable key used to seed this area's roll. Same on every run for the same module and slot */
	FString GetSeedKey() const;

protected:

	/** Keeps the label above the box */
	virtual void OnConstruction(const FTransform& Transform) override;
};
