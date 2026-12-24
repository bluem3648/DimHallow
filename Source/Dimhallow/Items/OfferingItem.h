#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "OfferingItem.generated.h"

/**
 *  Offering for the ritual commission: a deer carcass with its legs bound to a pole of rope. Sent up the start lift when the ritual
 *  commission is taken. Carried in both arms like the battery, slowly, and laid on a ritual altar (ARitualAltarActor).
 *  Worth nothing at the sell lift and not kept between rounds
 */
UCLASS()
class DIMHALLOW_API AOfferingItem : public AItemBase
{
	GENERATED_BODY()

public:

	/** Sets up the carcass's mesh, name and two-armed grip */
	AOfferingItem();

	/** Server: puts it down where it is, with a heavy thud that monsters hear */
	virtual void OnDropped(const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator) override;

protected:

	/** Thud of the carcass hitting the ground */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Offering")
	TObjectPtr<class USoundBase> DropSound;

	/** How far monsters hear the carcass being put down */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Offering", meta = (ClampMin = 0, Units = "cm"))
	float DropNoiseRadius = 1500.0f;
};
