#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "BatteryItem.generated.h"

/**
 *  Heavy battery that a generator needs before it can be repaired. Carried in both hands: while it is held the holder
 *  can only walk, cannot switch to or use another item and cannot pick anything up, and has to put it down (G) to do so.
 *  Goes into a generator's control box (AGeneratorBatteryBox). Falls from the holder's hands when they go down or are grabbed
 */
UCLASS()
class DIMHALLOW_API ABatteryItem : public AItemBase
{
	GENERATED_BODY()

public:

	/** Sets up the battery's mesh, name and two-handed grip */
	ABatteryItem();

	/** Fastest the holder can move while carrying it */
	float GetCarryMoveSpeed() const { return CarryMoveSpeed; }

	/** Server: puts it down where it is, played with a heavy thud that monsters hear */
	virtual void OnDropped(const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator) override;

protected:

	/** Heavy thud of the battery hitting the ground */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Battery")
	TObjectPtr<class USoundBase> DropSound;

	/** How far monsters hear the battery being put down */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Battery", meta = (ClampMin = 0, Units = "cm"))
	float DropNoiseRadius = 1500.0f;

	/** Fastest the holder can move while carrying it. 0 sets no limit: they walk and run as usual, only other items are off */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Battery", meta = (ClampMin = 0, Units = "cm/s"))
	float CarryMoveSpeed = 0.0f;
};
