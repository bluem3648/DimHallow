// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MapGenItemArea.generated.h"

class AItemBase;
class UBillboardComponent;
class UBoxComponent;
class UTextRenderComponent;

/**
 *  Box inside a module level where an item may be left lying around. When the map is ready, the server rolls
 *  SpawnChance for every area of the placed modules and puts one item from the director's item table on a floor
 *  inside the box. The box is drawn in the editor only.
 */
UCLASS()
class GOGAMESO_API AMapGenItemArea : public AActor
{
	GENERATED_BODY()

	/** Area the item may appear in. Drawn in the editor, no collision */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UBoxComponent* Area;

	/** Editor-only label showing the spawn chance */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UTextRenderComponent* Label;

#if WITH_EDITORONLY_DATA
	/** Editor icon so the area can be clicked even when the box is large */
	UPROPERTY()
	UBillboardComponent* Sprite;
#endif

public:

	/** Chance that an item appears in this area in one game */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item Area", meta = (ClampMin = 0, ClampMax = 1))
	float SpawnChance = 0.5f;

	/** If true the item faces a random direction, otherwise it keeps the area's yaw */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item Area")
	bool bRandomYaw = true;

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

	/** Stable key used to seed this area's roll. Same on every run for the same module and slot */
	FString GetSeedKey() const;

protected:

	/** Keeps the label in sync with the properties */
	virtual void OnConstruction(const FTransform& Transform) override;
};
