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

	/** Raises the bottle to the mouth, tips it back and shakes the pills out */
	virtual bool GetUseHandMotion(FVector& OutShift, FRotator& OutTilt) const override;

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

	/** Server world time the taking started at */
	UPROPERTY(Replicated)
	double TakeStartTime = 0.0;

	/** How far the hand comes back toward the mouth with the bottle, from where it holds it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Sedative|Motion", meta = (Units = "cm"))
	FVector TakeHandShift = FVector(-12.0f, -14.0f, -1.0f);

	/** How far the bottle is tipped back toward the mouth */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Sedative|Motion", meta = (ClampMin = 0, ClampMax = 120, Units = "deg"))
	float TakeTipAngle = 50.0f;

	/** Share of the taking time spent raising the bottle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Sedative|Motion", meta = (ClampMin = 0.05, ClampMax = 0.9))
	float TakeRaiseShare = 0.35f;

	/** How hard the bottle is shaken to get the pills out */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Sedative|Motion", meta = (ClampMin = 0, Units = "deg"))
	float TakeShakeAngle = 7.0f;

	/** Returns the server world time, the same on every machine */
	double GetServerTime() const;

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
