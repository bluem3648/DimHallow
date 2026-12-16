#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "BandageItem.generated.h"

/**
 *  Roll of bandage. Holding the mouse button wraps it round the holder for a while, slowing them to a walk,
 *  then gives back some health. Letting go early wastes nothing. One roll is used up at once. Can't be used at full health
 */
UCLASS()
class DIMHALLOW_API ABandageItem : public AItemBase
{
	GENERATED_BODY()

public:

	/** Constructor */
	ABandageItem();

	/** Adds the wrapping state to the slot label */
	virtual FText GetSlotLabel() const override;

	/** Slows the holder while wrapping */
	virtual float GetUseMoveSpeed() const override { return bWrapping ? WrapMoveSpeed : -1.0f; }

	/** Returns the wrapping progress from 0 to 1. Zero when not wrapping */
	UFUNCTION(BlueprintPure, Category="Item|Bandage")
	float GetWrapProgress() const;

	/** Brings the roll down in front of the body and winds it round and round */
	virtual bool GetUseHandMotion(FVector& OutShift, FRotator& OutTilt) const override;

protected:

	/** Time the mouse button must be held to finish wrapping */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Bandage", meta = (ClampMin = 0.1, Units = "s"))
	float WrapDuration = 3.0f;

	/** Health given back once wrapped */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Bandage", meta = (ClampMin = 0))
	float HealAmount = 40.0f;

	/** Fastest the holder may move while wrapping */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Bandage", meta = (ClampMin = 0, Units = "cm/s"))
	float WrapMoveSpeed = 120.0f;

	/** Where the hand goes to wind the bandage, from where it holds the roll: down and toward the middle of the body */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Bandage|Motion", meta = (Units = "cm"))
	FVector WrapHandShift = FVector(-2.0f, -12.0f, -1.0f);

	/** Size of the circles the hand draws while winding */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Bandage|Motion", meta = (ClampMin = 0, Units = "cm"))
	float WrapCircleRadius = 3.5f;

	/** How many circles the hand draws a second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Bandage|Motion", meta = (ClampMin = 0))
	float WrapCirclesPerSecond = 1.4f;

	/** How far the wrist rolls back and forth with each circle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Bandage|Motion", meta = (ClampMin = 0, Units = "deg"))
	float WrapWristRoll = 22.0f;

	/** Bandage being wrapped, looped while wrapping */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Bandage|Sound")
	TObjectPtr<class USoundBase> WrapSound;

	/** Plays the wrap loop. Created on demand on each machine */
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> WrapAudio;

	/** Whether the holder is wrapping it right now */
	UPROPERTY(ReplicatedUsing = OnRep_Wrapping)
	bool bWrapping = false;

	/** Server world time the wrapping started at */
	UPROPERTY(Replicated)
	double WrapStartTime = 0.0;

	/** Finishes wrapping */
	FTimerHandle WrapTimer;

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Starts wrapping, unless the holder is at full health */
	virtual void StartUse() override;

	/** Stops wrapping */
	virtual void StopUse() override;

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Server: heals the holder and uses up the roll */
	void FinishWrap();

	/** Starts or stops the wrap loop on clients */
	UFUNCTION()
	void OnRep_Wrapping();

	/** Plays the wrap loop while wrapping and stops it otherwise */
	void UpdateWrapSound();

	/** Returns the server world time on any machine */
	double GetServerTime() const;
};
