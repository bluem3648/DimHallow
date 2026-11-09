#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "SellMachineActor.generated.h"

class AgogamesoCharacter;
class AValuableItem;
class UMaterialInterface;
class UStaticMeshComponent;
class UWidgetComponent;

/**
 *  Shop machine that buys valuables, such as skulls and totems, from players.
 *  Any item made from AValuableItem can be sold. The player sells the item in their hands and gets its price.
 *  Selling runs on the server: the item is taken out of the seller's inventory and destroyed, and its price
 *  is sent to the seller's own computer and added to their saved money (AgogamesoPlayerState::GiveMoneyOnServer).
 *  The cabinet is built from basic shapes as a placeholder until a real model is made
 */
UCLASS(Blueprintable)
class GOGAMESO_API ASellMachineActor : public AActor, public IInteractable
{
	GENERATED_BODY()

protected:

	/** Color of the cabinet */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Look")
	FLinearColor CabinetColor = FLinearColor(0.45f, 0.18f, 0.10f);

	/** Color of the slot items are put into */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Look")
	FLinearColor SlotColor = FLinearColor(0.02f, 0.02f, 0.02f);

	/** Material the placeholder cabinet is painted with. Needs a "Color" vector parameter */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Look")
	TObjectPtr<UMaterialInterface> ShapeMaterial;

	/** Floor of the actor, at the bottom center of the cabinet */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<USceneComponent> Root;

	/** Placeholder cabinet */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UStaticMeshComponent> Cabinet;

	/** Dark slot on the front of the cabinet */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UStaticMeshComponent> SlotPanel;

	/** Sign above the slot that tells players what the machine does */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UWidgetComponent> Sign;

public:

	/** Constructor */
	ASellMachineActor();

	/** Colors the cabinet and fills the sign, also while editing the level */
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Fills the sign once the game starts */
	virtual void BeginPlay() override;

	/** Returns the name of the item in the local player's hands and the money it sells for */
	virtual FText GetInteractionText_Implementation() const override;

	/** Server: buys the valuable in the character's hands. Returns false if nothing was sold */
	bool TrySell(AgogamesoCharacter* Seller);

	/** Returns the valuable in the character's hands, or null when they hold nothing that can be sold */
	static AValuableItem* GetSellableItem(const AgogamesoCharacter* Character);

protected:

	/** Writes what the machine does on the sign */
	void RefreshSign();

	/** Colors the placeholder cabinet */
	void RefreshColors();
};
