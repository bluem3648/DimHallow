#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "VendingMachineActor.generated.h"

class AItemBase;
class ADimhallowCharacter;
class UMaterialInterface;
class UBoxComponent;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UWidgetComponent;

/**
 *  Shop machine that sells one kind of item. Set the item class and price on each placed machine.
 *  The item's mesh turns slowly in the window and the sign above shows its name and price.
 *  Each player pays from the money saved on their own computer (UWalletSubsystem), then the server only records
 *  the bought item in the buyer's bought items. Nothing goes into the inventory: bought items are laid out in
 *  front of the player at the start of the next round.
 *  The cabinet is a model with an open window (CabinetModel). Without a model it is built from basic shapes
 */
UCLASS(Blueprintable)
class DIMHALLOW_API AVendingMachineActor : public AActor, public IInteractable
{
	GENERATED_BODY()
	friend class FVendingMachineTest;

protected:

	/** Item this machine sells */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop")
	TSubclassOf<AItemBase> ItemClass;

	/** Money taken from the buyer for one item */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop", meta = (ClampMin = 0))
	int32 Price = 50;

	/**
	 *  Sells inside a round and hands the item over at once, laid on the floor in front of the machine,
	 *  instead of saving it for the start of the next round. The shelter module's machines are set this way
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop")
	bool bDeliverNow = false;

	/**
	 *  Buys instead of sells: takes the item in the player's hands and pays the room the price the other machines
	 *  in this level sell it for. Stacking items (bandages, shells) go one at a time. The window stays empty
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop")
	bool bBuysFromPlayers = false;

	/** How far in front of the buyer the item is laid down when it is handed over at once */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop", meta = (EditCondition = "bDeliverNow", ClampMin = 0, Units = "cm"))
	float DeliverDistance = 60.0f;

	/** Coins dropping when the local player pays. Only the buyer hears it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<class USoundBase> PurchaseSound;

	/** How loud the purchase sound is */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shop|Sound", meta = (ClampMin = 0))
	float PurchaseSoundVolume = 2.0f;

	/** Longest side of the item shown in the window. The item's mesh is scaled to fit it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Display", meta = (ClampMin = 1, Units = "cm"))
	float DisplaySize = 40.0f;

	/** How fast the item in the window turns */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Display", meta = (Units = "deg/s"))
	float DisplaySpinSpeed = 45.0f;

	/** Color of the cabinet */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Look")
	FLinearColor CabinetColor = FLinearColor(0.16f, 0.42f, 0.44f);

	/** Color of the back of the window */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Look")
	FLinearColor WindowColor = FLinearColor(0.02f, 0.05f, 0.07f);

	/** Material the placeholder cabinet is painted with. Needs a "Color" vector parameter */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Look")
	TObjectPtr<UMaterialInterface> ShapeMaterial;

	/**
	 *  Cabinet model. Its front faces +Y and it stands on its own bounds' bottom. When set, the placeholder boxes
	 *  are hidden and the window, sign and glass below are placed on the model. Clear it to go back to the boxes
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Look")
	TObjectPtr<UStaticMesh> CabinetModel;

	/** Scale of the cabinet model */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Look", meta = (ClampMin = 0.01))
	float CabinetModelScale = 2.0f;

	/** Center of the model's window opening on its front face, from the actor's floor center (front is +X) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Look", meta = (Units = "cm"))
	FVector WindowCenter = FVector(47.0f, 12.2f, 108.4f);

	/** Depth (X), width (Y) and height (Z) of the space behind the model's window */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Look", meta = (Units = "cm"))
	FVector WindowSize = FVector(60.0f, 80.0f, 92.0f);

	/** Center of the blank panel on the model where the name and price are written (front is +X) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Look", meta = (Units = "cm"))
	FVector SignCenter = FVector(47.6f, 1.0f, 183.0f);

	/** Width and height of the blank panel the name and price are written on */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Look", meta = (Units = "cm"))
	FVector2D SignSize = FVector2D(108.0f, 19.0f);

	/** See-through pane over the model's window */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Look")
	TObjectPtr<UMaterialInterface> GlassMaterial;

	/** Floor of the actor, at the bottom center of the cabinet */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<USceneComponent> Root;

	/** Placeholder cabinet pieces around the open window */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TArray<TObjectPtr<UStaticMeshComponent>> CabinetParts;

	/** Back of the window, behind the item */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UStaticMeshComponent> WindowBack;

	/** Cabinet model. Only for looks, the box below blocks players */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UStaticMeshComponent> CabinetMesh;

	/** Blocks players and interaction traces around the cabinet model */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UBoxComponent> CabinetCollision;

	/** Glass over the model's window */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UStaticMeshComponent> Glass;

	/** Round stand the item turns above */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UStaticMeshComponent> Pedestal;

	/** Turns in place so the item spins around its own center */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<USceneComponent> DisplayPivot;

	/** Copy of the sold item's mesh. Only for looks, so it has no collision */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UStaticMeshComponent> DisplayMesh;

	/** Copies of the other meshes attached to the sold item's mesh, such as a shotgun's barrels. Made again on every rebuild */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> DisplayParts;

	/** Glow under the item */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UPointLightComponent> DisplayLight;

	/** Name and price above the window */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UWidgetComponent> Sign;

	/** Bright flash out of the window when something is bought */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UPointLightComponent> PurchaseFlash;

	/** Peak brightness of the purchase flash, how long it lasts, and its colour */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Purchase Effect", meta = (ClampMin = 0, Units = "cd"))
	float PurchaseFlashIntensity = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Purchase Effect", meta = (ClampMin = 0.05, Units = "s"))
	float PurchaseFlashTime = 2.0f;

	/** How far the purchase flash reaches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Purchase Effect", meta = (ClampMin = 0, Units = "cm"))
	float PurchaseFlashRadius = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Purchase Effect")
	FLinearColor PurchaseFlashColor = FLinearColor(1.0f, 0.85f, 0.45f);

	/** How much faster the item on show spins for a moment after a purchase */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Purchase Effect", meta = (ClampMin = 1))
	float PurchaseSpinBoost = 8.0f;

	/** Local time of the last purchase on this machine, for the flash; negative before any */
	mutable float PurchaseFlashStart = -100.0f;

public:

	/** Constructor */
	AVendingMachineActor();

	/** Shows the sold item and its sign, also while editing the level */
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Fills the sign once the game starts */
	virtual void BeginPlay() override;

	/** Turns the item in the window */
	virtual void Tick(float DeltaSeconds) override;

	/** Returns the buy prompt with the item's name and price */
	virtual FText GetInteractionText_Implementation() const override;

	/**
	 *  Local: whether the room looks able to pay for one item, so a purchase the team cannot afford is not sent.
	 *  The server checks the money again when the request arrives
	 */
	bool CanBuyLocally() const;

	/**
	 *  Server: takes the price from the room money and records one bought item for the team, or hands it over at once
	 *  when bDeliverNow is set. Returns false and takes nothing if the room cannot afford it or the buyer got nothing
	 */
	bool TryPurchase(ADimhallowCharacter* Buyer);

	/**
	 *  Server: spawns one item and lays it on the floor between the buyer and the machine.
	 *  Returns null when there was no room for it, in which case nothing was spawned
	 */
	AItemBase* DeliverItem(ADimhallowCharacter* Buyer);

	/** Everyone, once the server took the money: plays the purchase flash and sound */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPurchaseEffect(APawn* Buyer);

	/** Returns the item this machine sells */
	TSubclassOf<AItemBase> GetItemClass() const { return ItemClass; }

	/** Returns the price of one item */
	int32 GetPrice() const { return Price; }

	/** Returns true for the machine that buys what players hold instead of selling */
	bool BuysFromPlayers() const { return bBuysFromPlayers; }

	/** Returns what the buying machine pays for one of this kind of item: the price another machine in the level sells it for, or -1 */
	int32 GetSellPrice(const AItemBase* Item) const;

	/** Server: the buying machine takes one of the seller's held item and pays the room. Returns false if it can't be sold */
	bool TrySell(ADimhallowCharacter* Seller);

protected:

	/** Returns the sold item's default object, or null when no item is set */
	const AItemBase* GetItemDefaults() const;

	/** Returns true in the lobby, where bought items go straight into the buyer's inventory */
	bool IsInLobby() const;

	/** Copies the sold item's mesh into the window, scaled to fit */
	void RefreshDisplay();

	/** Writes the sold item's name and price on the sign */
	void RefreshSign();

	/** Colors the placeholder cabinet */
	void RefreshColors();

	/** Shows the cabinet model and moves the window, sign and glass onto it, or shows the placeholder boxes */
	void RefreshCabinet();
};
