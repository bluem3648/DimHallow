#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InventoryComponent.generated.h"

class AItemBase;
class APawn;
class UTexture2D;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FInventoryChangedDelegate);

/**
 *  Server-authoritative slot inventory for a player pawn.
 *  Slots hold the picked up item actors themselves, so each item keeps its own state.
 *  Slots are replicated to the owning client only, the equipped item to everyone.
 *  Also holds the player's spare shotgun shells
 */
UCLASS(ClassGroup=(Inventory), meta=(BlueprintSpawnableComponent))
class DIMHALLOW_API UInventoryComponent : public UActorComponent
{
	GENERATED_BODY()
	friend class FDisconnectInventoryTest;
	friend class FHolsterTest;
	friend class FGeneratorInteractionTest;
	friend class FItemUseTest;
	friend class FVendingMachineTest;

public:

	/** Number of item slots the owner can carry */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory", meta = (ClampMin = 1))
	int32 MaxSlots = 4;

	/** Maximum distance below the owner's eyes to search for a floor when dropping an item */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory|Drop", meta = (ClampMin = 0, Units = "cm"))
	float DropFloorSearchDistance = 300.0f;

	/** Steepest floor an item can be dropped on. The item is tilted to lie along the floor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory|Drop", meta = (ClampMin = 0, ClampMax = 89, Units = "deg"))
	float DropMaxFloorAngle = 50.0f;

	/** How far above an uneven floor the item may be lifted when it would otherwise sink into it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inventory|Drop", meta = (ClampMin = 0, Units = "cm"))
	float DropMaxLift = 25.0f;

	/** Called when the slots, the selected slot, the equipped item or the spare shells change */
	UPROPERTY(BlueprintAssignable, Category="Inventory")
	FInventoryChangedDelegate OnInventoryChanged;

protected:

	/** Item carried in each slot. Empty slots are null */
	UPROPERTY(ReplicatedUsing = OnRep_Slots)
	TArray<TObjectPtr<AItemBase>> Slots;

	/** Index of the selected slot. Only the server changes it */
	UPROPERTY(Replicated)
	int32 SelectedSlotIndex = 0;

	/** Item in the owner's hands. Derived from the selected slot on the server */
	UPROPERTY(ReplicatedUsing = OnRep_EquippedItem)
	TObjectPtr<AItemBase> EquippedItem;

	/** Spare shotgun shells. The value set here is what the player starts with (2 here + 2 in the gun = 4). Only the server changes it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Slots, Category="Inventory|Ammo", meta = (ClampMin = 0))
	int32 ReserveShells = 2;

	/** Server only. While locked, client requests are rejected (escaped or leaving the game) */
	bool bLocked = false;

	/** Server only. While locked, still lets the owner pick a slot and drop items, but not pick anything up (a downed player) */
	bool bDropWhileLocked = false;

public:

	/** Constructor */
	UInventoryComponent();

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Sizes the slot array from MaxSlots */
	virtual void InitializeComponent() override;

	/**
	 *  Server: puts the item in the first empty slot. Returns the slot index or INDEX_NONE.
	 *  Shells picked up while carrying a shotgun go to the spare shells instead and return the shotgun's slot.
	 *  Picking up a shotgun first moves the shells held in slots to the spare shells
	 */
	int32 TryAddItem(AItemBase* Item);

	/** Server: places every held item under the owner. Returns true when all slots are empty */
	bool DropAllItems();

	/** Server: empties the slot holding the item without placing it anywhere, such as a thrown flare. Returns true if it was found */
	bool RemoveItem(AItemBase* Item);

	/** Server: puts this one carried item down at the owner's feet. False if it is not carried or there is no room */
	bool DropItem(AItemBase* Item);

	/** True if the item in hand is carried in both arms (the battery): nothing else can be picked up, chosen or used until it is put down */
	UFUNCTION(BlueprintPure, Category="Inventory")
	bool IsHoldingHeavyItem() const;

	/** Server: puts the item in hand away so both hands are empty. It stays in its slot */
	void HolsterOnServer();

	/** Server: blocks or allows client requests. bInDropOnly keeps slot picking and dropping open while locked */
	void SetLocked(bool bInLocked, bool bInDropOnly = false) { bLocked = bInLocked; bDropWhileLocked = bInLocked && bInDropOnly; }

	/** Server: places every held item, and the spare shells as a box of shells, on the floor around the owner, spread out so they don't
	 *  stack. Used when the owner dies. Returns true when everything was placed */
	bool DropAllItemsAround();

	/** Returns true while client requests are blocked */
	bool IsLocked() const { return bLocked; }

	/** Server: removes up to Count spare shells and returns how many were taken */
	int32 TakeReserveShells(int32 Count);

	/** Server: adds spare shells, such as ones found in the field */
	void AddReserveShells(int32 Count);

	/** Local: asks the server to select a slot */
	void RequestSelectSlot(int32 SlotIndex);

	/** Local: a slot's number key. Selects that slot, or puts the item away (bare hands) if it is already in hand */
	void RequestToggleSlot(int32 SlotIndex);

	/** Local: asks the server to move the selection by Step slots, wrapping around at either end */
	void RequestCycleSlot(int32 Step);

	/** Local: asks the server to drop the selected item */
	void RequestDropSelected();

	/**
	 *  Shells that can be dropped a few at a time from what is in hand: the spare shells while holding the shotgun,
	 *  or the shells in the box while holding shells. 0 for anything else
	 */
	int32 GetDroppableShells() const;

	/** Local: asks the server to drop Count shells from what is in hand as one shell box, keeping the rest */
	void RequestDropShells(int32 Count);

	/** Returns the slot label shown by the inventory widget */
	UFUNCTION(BlueprintPure, Category="Inventory")
	FText GetSlotText(int32 SlotIndex) const;

	/** Returns the item's own label in a slot, such as its name and ammo count. Empty for an empty slot */
	UFUNCTION(BlueprintPure, Category="Inventory")
	FText GetSlotItemLabel(int32 SlotIndex) const;

	/** Returns the picture of the item in a slot, or null */
	UFUNCTION(BlueprintPure, Category="Inventory")
	UTexture2D* GetSlotIcon(int32 SlotIndex) const;

	/** Returns true if the slot is the selected one */
	UFUNCTION(BlueprintPure, Category="Inventory")
	bool IsSlotSelected(int32 SlotIndex) const;

	/** Returns the item in a slot, or null */
	UFUNCTION(BlueprintPure, Category="Inventory")
	AItemBase* GetSlotItem(int32 SlotIndex) const;

	/** Returns the item in the owner's hands, or null */
	UFUNCTION(BlueprintPure, Category="Inventory")
	AItemBase* GetEquippedItem() const { return EquippedItem; }

	/** Returns the number of spare shotgun shells */
	UFUNCTION(BlueprintPure, Category="Inventory")
	int32 GetReserveShells() const { return ReserveShells; }

	/** Returns the spare shells a player starts with, as set on the component's defaults */
	int32 GetStartingReserveShells() const;

	/**
	 *  Server: lays an item the owner was just handed on the floor beside them, moved by Offset on the ground.
	 *  Used by the shelter vending machines, which drop what was bought instead of saving it for the next round.
	 *  Returns false if there is no room, in which case the caller still owns the item
	 */
	bool GiveItemOnFloor(AItemBase* Item, const FVector2D& Offset = FVector2D::ZeroVector)
	{
		return PlaceOnFloor(Item, true, Offset);
	}

protected:

	/** Server RPC for slot selection */
	UFUNCTION(Server, Reliable)
	void ServerSelectSlot(int32 SlotIndex);

	/** Server RPC for a slot's number key: decided against the server's selection so a quick double press is not lost */
	UFUNCTION(Server, Reliable)
	void ServerToggleSlot(int32 SlotIndex);

	/** Server RPC for moving the selection relative to the current slot */
	UFUNCTION(Server, Reliable)
	void ServerCycleSlot(int32 Step);

	/** Server RPC for dropping the selected item */
	UFUNCTION(Server, Reliable)
	void ServerDropSelected();

	/** Server RPC for dropping some shells */
	UFUNCTION(Server, Reliable)
	void ServerDropShells(int32 Count);

	/** Server: puts an item on the floor below the owner, moved by Offset on the ground, with the same checks as dropping.
	 *  Returns false if there is no room */
	bool PlaceOnFloor(AItemBase* Item, bool bAllowStacking, const FVector2D& Offset = FVector2D::ZeroVector);

	/** Called on the owning client when the slots or spare shells are replicated */
	UFUNCTION()
	void OnRep_Slots();

	/** Called on clients when the equipped item is replicated */
	UFUNCTION()
	void OnRep_EquippedItem();

	/** Returns the owning pawn */
	APawn* GetOwnerPawn() const;

	/** Returns true if the owner is possessed by a player whose input is not blocked by a menu */
	bool CanOwnerUseInventory() const;

	/** Server: places the item in a slot on the floor below the owner and empties the slot */
	bool TryDropSlot(int32 SlotIndex, bool bAllowStacking);

	/** Returns the first slot holding a shotgun, or INDEX_NONE */
	int32 FindShotgunSlot() const;

	/** Server: recomputes the equipped item from the selected slot */
	void UpdateEquipment();

	/** Server: replicates and applies a slot change, including on the listen server's own screen */
	void CommitSlotsChange();
};
