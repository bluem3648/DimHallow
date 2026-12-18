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
class DIMHALLOW_API AAmmoItem : public AItemBase
{
	GENERATED_BODY()

protected:

	/** Shells this pickup holds. Synced to all players so the slot label shows the right count after boxes are merged */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_ShellCount, Category="Item|Ammo", meta = (ClampMin = 1))
	int32 ShellCount = 1;

	/** Refreshes the holder's inventory display when the count changes */
	UFUNCTION()
	void OnRep_ShellCount();

public:

	/** Constructor */
	AAmmoItem();

	/** Returns the number of shells this pickup holds */
	UFUNCTION(BlueprintPure, Category="Item|Ammo")
	int32 GetShellCount() const { return ShellCount; }

	/** Adds the shell count to the slot label */
	virtual FText GetSlotLabel() const override;

	/** Adds the shell count to the pick up prompt, such as "샷건탄 (3발) 줍기" */
	virtual FText GetInteractionText_Implementation() const override;

	/** Server: adds shells to this pickup, such as when another box is merged into it */
	void AddShells(int32 Count);

	/** Server: sets how many shells this pickup holds, at least one */
	void SetShellCount(int32 Count);

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
