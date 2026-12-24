// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MapGenAnchorSlot.h"
#include "MapGenModuleSet.generated.h"

class AItemBase;

/** What a module is used for when assigning slots */
UENUM(BlueprintType)
enum class EMapGenModuleRole : uint8
{
	/** Optional area (cabin, junkyard, ...). Fills the slots left after required modules */
	Normal,
	/** Escape exit. Placed first, always present */
	Exit,
	/** Generator the players must power up. Placed first, always present */
	Generator,
	/** Where the players begin the round. Placed right after the exit, away from it. Holds AMapGenStartPoint actors */
	Start,
	/** Shop and safe zone. Placed after the generators: shelters keep away from each other and stay near a generator */
	Shelter,
	/** Corpse lift standing on its own out in the woods. Placed after the shelters, far from them and from each other, only while the room turns it on in the lobby */
	CorpseLift
};

/** One hand-made module that the map generator can place in a slot */
USTRUCT(BlueprintType)
struct FMapGenModuleEntry
{
	GENERATED_BODY()

	/** Unique name used in assignment results and the map UI */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Module")
	FName Id;

	/** Level Instance source level */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Module")
	TSoftObjectPtr<UWorld> Level;

	/** Only slots of the same grade can hold this module */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Module")
	EMapGenSlotSize Size = EMapGenSlotSize::S;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Module")
	EMapGenModuleRole Role = EMapGenModuleRole::Normal;

	/** How many times a Normal module may appear in one map. Ignored for required roles */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Module", meta = (ClampMin = 1))
	int32 MaxCount = 2;

	/** Relative chance when several modules fit the same slot */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Module", meta = (ClampMin = 0))
	float Weight = 1.0f;

	/**
	 *  Name written beside the module on the field map, such as "오두막". Empty uses a name picked from the level's folder
	 *  (Cabin, Barn, ...); forest and clearing modules, and folders without a known name, are left off the map
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Module")
	FText MapLabel;

	/**
	 *  Weights used in this module's item areas instead of the ones in the director's ItemTable, for an area known for an item
	 *  (shells at the hunter's workshop). Items left out keep their ItemTable weight
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Module")
	TMap<TSubclassOf<AItemBase>, float> ItemWeights;

	/** If true, one of the generator batteries is always left in this module */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Module")
	bool bAlwaysHasBattery = false;
};

/**
 *  Pool of modules the map generator chooses from
 */
UCLASS(BlueprintType)
class DIMHALLOW_API UMapGenModuleSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Modules")
	TArray<FMapGenModuleEntry> Modules;
};
