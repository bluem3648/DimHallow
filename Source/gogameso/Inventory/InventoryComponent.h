#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InventoryComponent.generated.h"

class AInteractionTestActor;
class APawn;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FInventoryChangedDelegate);

/**
 *  Server-authoritative slot inventory for a player pawn.
 *  Slots are replicated to the owning client only, the equipped item class to everyone.
 */
UCLASS(ClassGroup=(Inventory), meta=(BlueprintSpawnableComponent))
class GOGAMESO_API UInventoryComponent : public UActorComponent
{
	GENERATED_BODY()
	friend class FDisconnectInventoryTest;
	friend class FGeneratorInteractionTest;

public:

	/** Number of item slots the owner can carry */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory", meta = (ClampMin = 1))
	int32 MaxSlots = 2;

	/** Maximum distance below the owner's eyes to search for a floor when dropping an item */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory|Drop", meta = (ClampMin = 0, Units = "cm"))
	float DropFloorSearchDistance = 300.0f;

	/** Called when the slots, the selected slot or the equipped item change */
	UPROPERTY(BlueprintAssignable, Category="Inventory")
	FInventoryChangedDelegate OnInventoryChanged;

protected:

	/** Item class held in each slot. Empty slots are nullptr */
	UPROPERTY(ReplicatedUsing = OnRep_Slots)
	TArray<TSubclassOf<AInteractionTestActor>> Slots;

	/** Index of the selected slot. Only the server changes it */
	UPROPERTY(Replicated)
	int32 SelectedSlotIndex = 0;

	/** Item class shown in the owner's hands. Derived from the selected slot on the server */
	UPROPERTY(ReplicatedUsing = OnRep_EquippedItemClass)
	TSubclassOf<AInteractionTestActor> EquippedItemClass;

	/** Server only. While locked, client requests are rejected (escaped or leaving the game) */
	bool bLocked = false;

public:

	/** Constructor */
	UInventoryComponent();

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Sizes the slot array from MaxSlots */
	virtual void InitializeComponent() override;

	/** Server: stores the item class in the first empty slot. Returns the slot index or INDEX_NONE */
	int32 TryAddItem(TSubclassOf<AInteractionTestActor> ItemClass);

	/** Server: empties a slot that TryAddItem filled (used when removing the world actor fails) */
	void RemoveItemAt(int32 SlotIndex);

	/** Server: spawns every held item under the owner. Returns true when all slots are empty */
	bool DropAllItems();

	/** Server: blocks or allows client requests */
	void SetLocked(bool bInLocked) { bLocked = bInLocked; }

	/** Local: asks the server to select a slot */
	void RequestSelectSlot(int32 SlotIndex);

	/** Local: asks the server to drop the selected item */
	void RequestDropSelected();

	/** Returns the slot label shown by the inventory widget */
	UFUNCTION(BlueprintPure, Category="Inventory")
	FText GetSlotText(int32 SlotIndex) const;

	/** Returns true if the slot is the selected one */
	UFUNCTION(BlueprintPure, Category="Inventory")
	bool IsSlotSelected(int32 SlotIndex) const;

	/** Returns the item class in a slot, or nullptr */
	UFUNCTION(BlueprintPure, Category="Inventory")
	TSubclassOf<AInteractionTestActor> GetSlotItem(int32 SlotIndex) const;

	/** Returns the equipped item class */
	UFUNCTION(BlueprintPure, Category="Inventory")
	TSubclassOf<AInteractionTestActor> GetEquippedItemClass() const { return EquippedItemClass; }

protected:

	/** Server RPC for slot selection */
	UFUNCTION(Server, Reliable)
	void ServerSelectSlot(int32 SlotIndex);

	/** Server RPC for dropping the selected item */
	UFUNCTION(Server, Reliable)
	void ServerDropSelected();

	/** Called on the owning client when the slots are replicated */
	UFUNCTION()
	void OnRep_Slots();

	/** Called on clients when the equipped item is replicated */
	UFUNCTION()
	void OnRep_EquippedItemClass();

	/** Returns the owning pawn */
	APawn* GetOwnerPawn() const;

	/** Returns true if the owner is possessed by a player whose input is not blocked by a menu */
	bool CanOwnerUseInventory() const;

	/** Server: places the item in a slot on the floor below the owner and empties the slot */
	bool TryDropSlot(int32 SlotIndex, bool bAllowStacking);

	/** Server: recomputes the equipped item from the selected slot */
	void UpdateEquipment();

	/** Server: replicates and applies a slot change, including on the listen server's own screen */
	void CommitSlotsChange();
};
