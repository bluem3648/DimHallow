#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "AmmoItem.generated.h"

/**
 *  Shotgun shells found in the field. Picking them up while carrying a shotgun adds them to the spare shells
 *  without taking a slot. Without a shotgun they take a slot like any other item and are moved into the spare shells
 *  as soon as a shotgun is picked up. Clicking does nothing
 */
UCLASS()
class GOGAMESO_API AAmmoItem : public AItemBase
{
	GENERATED_BODY()

protected:

	/** Shells this pickup holds */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Ammo", meta = (ClampMin = 1))
	int32 ShellCount = 1;

public:

	/** Constructor */
	AAmmoItem();

	/** Returns the number of shells this pickup holds */
	UFUNCTION(BlueprintPure, Category="Item|Ammo")
	int32 GetShellCount() const { return ShellCount; }

	/** Adds the shell count to the slot label */
	virtual FText GetSlotLabel() const override;
};
