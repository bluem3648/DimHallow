#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "SellMachineActor.generated.h"

class AgogamesoCharacter;
class AValuableItem;
class UStaticMeshComponent;
class UWidgetComponent;

/**
 *  Sell hopper by the exit that buys valuables, such as coins (skulls) and totems, from players.
 *  Any item made from AValuableItem can be sold. The player drops the item in their hands into the hopper.
 *  Selling runs on the server: the item is taken out of the seller's inventory and destroyed, and its price is added
 *  to the round's takings (ARoundState::SoldValue). Nobody is paid on the spot: if the round is cleared, every player
 *  who escaped alive gets the whole takings at the settlement, whoever sold. Nothing can be sold outside a round
 */
UCLASS(Blueprintable)
class GOGAMESO_API ASellMachineActor : public AActor, public IInteractable
{
	GENERATED_BODY()

protected:

	/** Floor of the actor, at the bottom center of the hopper. Its front faces +X */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<USceneComponent> Root;

	/** The hopper valuables are dropped into */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UStaticMeshComponent> Hopper;

	/** Sign on the front of the hopper that tells players what it does */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UWidgetComponent> Sign;

public:

	/** Constructor */
	ASellMachineActor();

	/** Fills the sign, also while editing the level */
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Fills the sign once the game starts */
	virtual void BeginPlay() override;

	/** Returns the name of the item in the local player's hands and what it adds to the round's takings */
	virtual FText GetInteractionText_Implementation() const override;

	/** Server: buys the valuable in the character's hands for the round's takings. Returns false if nothing was sold */
	bool TrySell(AgogamesoCharacter* Seller);

	/** Returns the valuable in the character's hands, or null when they hold nothing that can be sold */
	static AValuableItem* GetSellableItem(const AgogamesoCharacter* Character);

	/** Played at the hopper as something is sold */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Shop|Sound")
	TObjectPtr<class USoundBase> SellSound;

protected:

	/** Plays the sale sound at the hopper on every machine */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlaySellSound();

	/** Writes what the machine does on the sign */
	void RefreshSign();
};
