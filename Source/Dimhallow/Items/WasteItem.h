#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "WasteItem.generated.h"

/**
 *  Waste for the landfill commission (UDumpWasteMission). It comes up the shelter's start lift when the commission is taken
 *  and is done with once it lands in a landfill pit (ALandfillPitActor). It is worth nothing: the sell price table lists it at 0,
 *  so the lift will not take it, and it is not kept after the round
 */
UCLASS(Abstract)
class DIMHALLOW_API AWasteItem : public AItemBase
{
	GENERATED_BODY()

public:

	/** Constructor */
	AWasteItem();

	/** Returns true for the heavy kind, carried in both arms */
	bool IsHeavyWaste() const { return bHeavyWaste; }

protected:

	/** Heavy waste counts separately from small waste in the commission */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Waste")
	bool bHeavyWaste = false;
};

/** Small sack of waste, held in one hand */
UCLASS()
class DIMHALLOW_API ASmallWasteItem : public AWasteItem
{
	GENERATED_BODY()

public:

	/** Sets up the sack's mesh, name and grip */
	ASmallWasteItem();
};

/**
 *  Sealed drum of heavy waste. Carried in both arms like the generator battery (bHeavyCarry): the holder is slowed and cannot use
 *  anything else until they put it down, and putting it down thuds loud enough for monsters to hear
 */
UCLASS()
class DIMHALLOW_API AHeavyWasteItem : public AWasteItem
{
	GENERATED_BODY()

public:

	/** Sets up the drum's mesh, name and two-armed grip */
	AHeavyWasteItem();

	/** Server: puts it down where it is, played with a heavy thud that monsters hear */
	virtual void OnDropped(const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator) override;

protected:

	/** Heavy thud of the drum hitting the ground */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Waste")
	TObjectPtr<class USoundBase> DropSound;

	/** How far monsters hear the drum being put down */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Waste", meta = (ClampMin = 0, Units = "cm"))
	float DropNoiseRadius = 1800.0f;
};
