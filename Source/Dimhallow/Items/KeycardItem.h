#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "KeycardItem.generated.h"

/**
 *  Escape keycard. It comes up the shelter's sell lift once the round's quota is filled (ARoundState::AddQuotaProgress),
 *  and goes into the exit's control box (AExitKeySlot): the exit opens only with every generator running and the card in.
 *  It is an ordinary item otherwise: it takes a slot, and whoever carries it drops it when they go down. Never kept for the next round
 */
UCLASS()
class DIMHALLOW_API AKeycardItem : public AItemBase
{
	GENERATED_BODY()

public:

	/** Sets up the card's mesh, icon and how it is held */
	AKeycardItem();

	/** Path of the card's mesh, also shown sticking out of the exit's control box once it is in */
	static const TCHAR* MeshPath;
};
