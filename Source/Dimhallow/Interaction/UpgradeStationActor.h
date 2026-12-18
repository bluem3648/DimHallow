#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "UpgradeStationActor.generated.h"

class ADimhallowCharacter;
class AItemBase;

/**
 *  Upgrade machine in the lobby. Interacting with an item in hand pays the room's money and raises that one item a level.
 *  Each item keeps its own level (AItemBase::GetUpgradeLevel). Items that can't be upgraded, or are maxed out, are refused
 */
UCLASS()
class DIMHALLOW_API AUpgradeStationActor : public AActor, public IInteractable
{
	GENERATED_BODY()

	/** The machine */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<class UStaticMeshComponent> Mesh;

	/** Lamp on top that flashes when an upgrade goes through */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<class UPointLightComponent> Lamp;

public:

	/** Constructor */
	AUpgradeStationActor();

	/** Prompt for the local player's item in hand, with the price */
	virtual FText GetInteractionText_Implementation() const override;

	/** Server: upgrades the item the player holds if the room can pay. Returns true on success */
	bool HandleInteractionRequest(ADimhallowCharacter* Player);

	/** Returns the price of taking Item one level up, or -1 when it can't go up */
	int32 GetUpgradePrice(const AItemBase* Item) const;

protected:

	/** Price of each upgrade: the first entry takes level 1 to 2, the next level 2 to 3 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Upgrade")
	TArray<int32> UpgradePrices = { 50, 100 };

	/** Farthest the player can stand from the machine */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Upgrade", meta = (ClampMin = 0, Units = "cm"))
	float UseDistance = 250.0f;

	/** Played when an upgrade goes through */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Upgrade|Sound")
	TObjectPtr<class USoundBase> UpgradeSound;

	/** Played when the machine refuses, such as when there isn't enough money */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Upgrade|Sound")
	TObjectPtr<class USoundBase> RefuseSound;

	/** Lamp brightness while idle and while flashing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Upgrade|Lamp", meta = (ClampMin = 0, Units = "Candela"))
	float LampIdle = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Upgrade|Lamp", meta = (ClampMin = 0, Units = "Candela"))
	float LampFlash = 25.0f;

	/** Time the lamp stays bright after an upgrade */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Upgrade|Lamp", meta = (ClampMin = 0, Units = "s"))
	float LampFlashTime = 0.6f;

	/** Dims the lamp back after a flash */
	FTimerHandle LampTimer;

	/** Plays the result for everyone: sound and, on success, the lamp flash */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastResult(bool bUpgraded);
};
