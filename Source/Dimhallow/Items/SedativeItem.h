#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "SedativeItem.generated.h"

/**
 *  Bottle of sedatives. Holding the mouse button for a moment takes one and gives back some of the holder's sanity
 *  (UFearComponent::SedativeRecovery). One bottle is used up at once. Can't be taken while already calm
 */
UCLASS()
class DIMHALLOW_API ASedativeItem : public AItemBase
{
	GENERATED_BODY()
	friend class FFearTest;

public:

	/** Constructor */
	ASedativeItem();

	/** Adds the taking state to the slot label */
	virtual FText GetSlotLabel() const override;

protected:

	/** Time the mouse button must be held to open the bottle and take one */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Sedative", meta = (ClampMin = 0, Units = "s"))
	float TakeDuration = 1.2f;

	/** Cap twisted off and pills rattled, played when the holder starts taking one */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Sedative|Sound")
	TObjectPtr<class USoundBase> TakeSound;

	/** Whether the holder is taking one right now */
	UPROPERTY(Replicated)
	bool bTaking = false;

	/** Finishes taking one */
	FTimerHandle TakeTimer;

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Starts taking one, unless the holder is already calm */
	virtual void StartUse() override;

	/** Stops taking it */
	virtual void StopUse() override;

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Server: gives the holder their sanity back and uses up the bottle */
	void FinishTake();
};
