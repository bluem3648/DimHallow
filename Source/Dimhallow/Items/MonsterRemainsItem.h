#pragma once

#include "CoreMinimal.h"
#include "Items/ValuableItem.h"
#include "MonsterRemainsItem.generated.h"

/**
 *  What a dead monster leaves behind once its body is gone (AMonsterBase::CorpseLifetime after it dies).
 *  Picked up and carried like any valuable and sold on the shelter's start lift. Its price is the monster's
 *  CorpseValue, so it has no row in the sell price table (a row would give every monster's remains the same price).
 *  For now it is a plain 30 cm ball (SourceArt/Items/MonsterRemains/build_remains.py)
 */
UCLASS()
class DIMHALLOW_API AMonsterRemainsItem : public AValuableItem
{
	GENERATED_BODY()

public:

	/** Constructor */
	AMonsterRemainsItem();

	/** Server: sets what the remains sell for, from the monster that left them */
	void SetRemainsPrice(int32 NewPrice);
};
