#pragma once

#include "CoreMinimal.h"
#include "Items/ValuableItem.h"
#include "MonsterDropItem.generated.h"

/**
 *  Trophy a monster leaves where it dies (AMonsterBase::DropItemClass). It sells at the shelter's sell lift like any other valuable.
 *  One subclass per monster so each kind keeps its own class for saving and carrying over. Art is in SourceArt/Items/MonsterDrops
 */
UCLASS(Abstract)
class DIMHALLOW_API AMonsterDropItem : public AValuableItem
{
	GENERATED_BODY()

public:

	/** Sets the price and how the trophy is held */
	AMonsterDropItem();

protected:

	/** Constructor helper: loads /Game/Items/Meshes/MonsterDrops/<AssetName>/SM_Drop_<AssetName> and its icon, and sets the names */
	void SetUpDrop(const TCHAR* AssetName, const FText& Name);
};

/** Glowing red eye of the light seeker (ALightSeekerMonster) */
UCLASS()
class DIMHALLOW_API ALightSeekerEyeItem : public AMonsterDropItem
{
	GENERATED_BODY()

public:

	/** Sets the mesh, icon and name */
	ALightSeekerEyeItem();
};

/** Milky eye of the light fearer (ALightFearMonster) */
UCLASS()
class DIMHALLOW_API ALightFearEyeItem : public AMonsterDropItem
{
	GENERATED_BODY()

public:

	/** Sets the mesh, icon and name */
	ALightFearEyeItem();
};

/** Torn ear of the sound seeker spider (ASoundSeekerMonster) */
UCLASS()
class DIMHALLOW_API ASpiderEarItem : public AMonsterDropItem
{
	GENERATED_BODY()

public:

	/** Sets the mesh, icon and name */
	ASpiderEarItem();
};

/** Rotting antler of the deer (AShotFearMonster) */
UCLASS()
class DIMHALLOW_API AShotFearAntlerItem : public AMonsterDropItem
{
	GENERATED_BODY()

public:

	/** Sets the mesh, icon and name */
	AShotFearAntlerItem();
};

/** Shard of the face clinger's mask. The mask can't be killed yet, so nothing drops this for now */
UCLASS()
class DIMHALLOW_API AFaceClingerShardItem : public AMonsterDropItem
{
	GENERATED_BODY()

public:

	/** Sets the mesh, icon and name */
	AFaceClingerShardItem();
};

/** Old santa hat of the kidnapper (AKidnapperMonster) */
UCLASS()
class DIMHALLOW_API AKidnapperHatItem : public AMonsterDropItem
{
	GENERATED_BODY()

public:

	/** Sets the mesh, icon and name */
	AKidnapperHatItem();
};
