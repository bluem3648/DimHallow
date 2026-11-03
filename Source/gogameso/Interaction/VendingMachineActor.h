#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "VendingMachineActor.generated.h"

class AItemBase;
class AgogamesoCharacter;
class UMaterialInterface;
class UPointLightComponent;
class UStaticMeshComponent;
class UWidgetComponent;

/**
 *  Shop machine that sells one kind of item. Set the item class and price on each placed machine.
 *  The item's mesh turns slowly in the window and the sign above shows its name and price.
 *  Buying runs on the server: the price is taken from the buyer's money and a new item goes straight into
 *  their inventory, or is left in front of the machine when the inventory is full.
 *  The cabinet is built from basic shapes as a placeholder until a real model is made
 */
UCLASS(Blueprintable)
class GOGAMESO_API AVendingMachineActor : public AActor, public IInteractable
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

	/** Where a bought item is left when the buyer's inventory is full, from the machine's origin on the floor. X points out of the front */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop", meta = (Units = "cm", MakeEditWidget))
	FVector DispenseOffset = FVector(75.0f, 0.0f, 5.0f);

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

	/** Floor of the actor, at the bottom center of the cabinet */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<USceneComponent> Root;

	/** Placeholder cabinet pieces around the open window */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TArray<TObjectPtr<UStaticMeshComponent>> CabinetParts;

	/** Back of the window, behind the item */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UStaticMeshComponent> WindowBack;

	/** Round stand the item turns above */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UStaticMeshComponent> Pedestal;

	/** Turns in place so the item spins around its own center */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<USceneComponent> DisplayPivot;

	/** Copy of the sold item's mesh. Only for looks, so it has no collision */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UStaticMeshComponent> DisplayMesh;

	/** Glow under the item */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UPointLightComponent> DisplayLight;

	/** Name and price above the window */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UWidgetComponent> Sign;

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

	/** Server: sells one item to the character. Returns false if nothing was sold */
	bool TryPurchase(AgogamesoCharacter* Buyer);

	/** Returns the item this machine sells */
	TSubclassOf<AItemBase> GetItemClass() const { return ItemClass; }

	/** Returns the price of one item */
	int32 GetPrice() const { return Price; }

protected:

	/** Returns the sold item's default object, or null when no item is set */
	const AItemBase* GetItemDefaults() const;

	/** Copies the sold item's mesh into the window, scaled to fit */
	void RefreshDisplay();

	/** Writes the sold item's name and price on the sign */
	void RefreshSign();

	/** Colors the placeholder cabinet */
	void RefreshColors();
};
