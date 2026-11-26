#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "ShopBoothActor.generated.h"

class AItemBase;
class AgogamesoCharacter;
class UBoxComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/** One spot on the counter: what stands there and what it costs */
USTRUCT(BlueprintType)
struct FShopBoothSlot
{
	GENERATED_BODY()

	/** Item sold from this spot. Leave it empty and the spot stays bare */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop")
	TSubclassOf<AItemBase> ItemClass;

	/** Money taken from the buyer for one of them */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop", meta = (ClampMin = 0))
	int32 Price = 50;
};

/**
 *  The shop front built into the shelter's far wall, with goods laid out on the counter in front of it.
 *  Each spot on the counter sells one kind of item for its own price, and holds exactly one of them: once
 *  it is bought the spot is bare for everyone, and nothing is ever restocked.
 *
 *  What stands on the counter is **not** an item: it is a copy of the item's mesh with no collision and no
 *  pickup, so nobody can walk off with the display. Buying spawns a real AItemBase, and that is the only
 *  item actor this shop ever makes. Keeping the two apart is what lets the goods sit out in the open.
 *
 *  Each buyer pays from the money saved on their own computer (UWalletSubsystem) before the request even
 *  reaches the server, exactly like AVendingMachineActor, and the server pays them back if it turns the
 *  purchase down. The item is handed over at once, during the round: it goes into the buyer's inventory,
 *  or, when that is full, is laid on the counter right in front of the spot it was bought from.
 */
UCLASS(Blueprintable)
class GOGAMESO_API AShopBoothActor : public AActor, public IInteractable
{
	GENERATED_BODY()
	friend class FShopBoothTest;
	friend class FShopBoothStockTest;

public:

	/** Spots on the counter. Fixed, because one set of components is built for each of them */
	static constexpr int32 SlotCount = 6;

protected:

	/**
	 *  What each spot on the counter sells, left to right along +Y. Sized to SlotCount. The server fills this
	 *  from UShopSettings::ShelterStock when the round starts and the others are told, so what is laid out by
	 *  hand here is only what a level with no stock table shows
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Slots, Category="Shop")
	TArray<FShopBoothSlot> Slots;

	/** Coins dropping when the local player pays. Only the buyer hears it at that moment */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<USoundBase> PurchaseSound;

	/** How loud the purchase sound is */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shop|Sound", meta = (ClampMin = 0))
	float PurchaseSoundVolume = 2.0f;

	/** Middle of the row of goods on the counter top, from the actor's floor origin. The front is +X */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Display", meta = (Units = "cm"))
	FVector CounterSpot = FVector(94.0f, 0.0f, 88.0f);

	/** Gap between one spot on the counter and the next */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Display", meta = (ClampMin = 10, Units = "cm"))
	float SlotSpacing = 70.0f;

	/** Longest side a displayed item may have. Anything bigger is scaled down; smaller items are left alone */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Display", meta = (ClampMin = 1, Units = "cm"))
	float DisplayMaxSize = 56.0f;

	/** How far each displayed item is turned, so the row does not look stamped out */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Display", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float DisplayYawSpread = 16.0f;

	/**
	 *  How much wider than the goods themselves the box that takes the player's aim is. The box hugs the
	 *  display mesh, so aiming beside the goods sells nothing: buying out of thin air is what a loose box does
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Display", meta = (ClampMin = 0, Units = "cm"))
	float ReachMargin = 5.0f;

	/** Smallest that box ever gets, so a small thing such as a box of shells is still easy to point at */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Display", meta = (ClampMin = 1, Units = "cm"))
	float ReachMinSize = 24.0f;

	/** How far toward the buyer a bought item is laid when their inventory is full */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop", meta = (ClampMin = 0, Units = "cm"))
	float HandOverForward = 24.0f;

	/** How far sideways the next try is when the spot in front of the goods is already taken */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop", meta = (ClampMin = 0, Units = "cm"))
	float HandOverSideStep = 20.0f;

	/** Floor of the actor, at the bottom of the wall panel's front face */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<USceneComponent> Root;

	/** The shop front itself: wall, window, counter and the stall table */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UStaticMeshComponent> Booth;

	/** Copy of each sold item's mesh, standing on the counter. For looks only, so none of them has collision */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TArray<TObjectPtr<UStaticMeshComponent>> Displays;

	/** What the player's aim has to land on to buy from a spot */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TArray<TObjectPtr<UBoxComponent>> Reaches;

	/** Copies of the other meshes hanging off a sold item's mesh, such as a shotgun's barrels. Made again on every rebuild */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> DisplayParts;

	/** One bit per spot, set the moment that spot's goods are bought. A sold spot shows nothing and sells nothing */
	UPROPERTY(ReplicatedUsing = OnRep_Sold)
	int32 SoldSlots = 0;

	/** The spot the local player last paid for, so a refund gives back what they actually spent */
	mutable int32 LastPaidSlot = INDEX_NONE;

	/** The spot whose goods the local player's outline is on right now, or INDEX_NONE */
	mutable int32 OutlinedSlot = INDEX_NONE;

public:

	/** Constructor */
	AShopBoothActor();

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Lays the goods out on the counter, also while editing the level */
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Server: picks what this shop carries this round */
	virtual void BeginPlay() override;

	/** Returns the buy prompt for the spot the local player is looking at, or nothing */
	virtual FText GetInteractionText_Implementation() const override;

	/**
	 *  Local: pays for whatever the local player is aiming at, out of the money on their own computer.
	 *  Returns false and pays nothing when they aim at no spot or cannot afford it
	 */
	bool TryPayLocally() const;

	/** Local: gives back what TryPayLocally took, for when the server turns the purchase down */
	void RefundLocally() const;

	/**
	 *  Server: sells the buyer whatever they are aiming at. Returns false if they aim at no spot, the spot
	 *  is empty or there was nowhere to put the item, in which case their own computer pays them back
	 */
	bool HandleInteractionRequest(AgogamesoCharacter* Buyer);

	/** Returns the spot the player is aiming at, or INDEX_NONE */
	int32 FindAimedSlot(const AgogamesoCharacter* Player) const;

	/** Returns true once this spot's goods have been bought and taken away */
	bool IsSlotSold(int32 SlotIndex) const;

	/**
	 *  Local: outlines the goods the player is aiming at and takes the outline off the rest, using the
	 *  stencil the player's own outline post process watches. A null player clears every spot
	 */
	void ShowAimedOutline(const AgogamesoCharacter* Player, int32 StencilValue) const;

	/** Returns what the spot sells, or null for a spot that is empty or out of range */
	TSubclassOf<AItemBase> GetSlotItemClass(int32 SlotIndex) const;

	/** Returns what the spot costs, or 0 */
	int32 GetSlotPrice(int32 SlotIndex) const;

	/** Returns where the goods on a spot stand, in the actor's own space */
	FVector GetSlotLocation(int32 SlotIndex) const;

	/** Everyone but the buyer, who heard it the moment they paid: plays the purchase sound so the others notice */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPurchaseSound(APawn* Buyer);

protected:

	/** Clears the goods that were just bought off the counter on every machine that heard about it */
	UFUNCTION()
	void OnRep_Sold();

	/** Lays out the goods the server picked, on everyone else's machine */
	UFUNCTION()
	void OnRep_Slots();

	/**
	 *  Server: fills the counter from UShopSettings::ShelterStock. Rows are weighted, a row takes at most
	 *  its MaxCount spots and one kind of item at most MaxSameItemPerBooth, counting all of its prices.
	 *  Spots are left bare when the table runs out of rows that may still be used. Does nothing without a table
	 */
	void FillSlotsFromStock();

	/** Returns true for a spot that exists, has something to sell and has not been bought out */
	bool IsSellingSlot(int32 SlotIndex) const;

	/** Local: turns the outline on or off for one spot's display mesh and everything hanging off it */
	void SetSlotOutline(int32 SlotIndex, bool bOutlined, int32 StencilValue) const;

	/** Returns the default object of what the spot sells, or null */
	const AItemBase* GetSlotDefaults(int32 SlotIndex) const;

	/**
	 *  Server: spawns one item and gives it to the buyer, laying it on the counter when their inventory is full.
	 *  Returns null when it could not be handed over at all, in which case nothing was spawned
	 */
	AItemBase* DeliverItem(AgogamesoCharacter* Buyer, int32 SlotIndex);

	/** Server: stands the item on the counter near the spot it was bought from. Returns false when there is no room */
	bool PlaceOnCounter(AItemBase* Item, int32 SlotIndex) const;

	/** Copies each sold item's mesh onto its spot on the counter */
	void RefreshDisplays();

	/** Copies one item's mesh onto one spot, scaled to fit and standing on the counter top */
	void RefreshOneDisplay(int32 SlotIndex);
};
