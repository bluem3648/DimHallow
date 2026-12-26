#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "MedkitItem.generated.h"

class ADimhallowCharacter;

/**
 *  Medkit item. Holding the mouse button while looking at a downed teammate revives them after a while.
 *  Releasing, switching items, moving out of reach or losing sight cancels it. One medkit revives one teammate
 */
UCLASS()
class DIMHALLOW_API AMedkitItem : public AItemBase
{
	GENERATED_BODY()
	friend class FMedkitTest;

protected:

	/** Time the mouse button must be held to revive */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Medkit", meta = (ClampMin = 0.1, Units = "s"))
	float ReviveDuration = 5.0f;

	/** Revive time at upgrade levels 1, 2 and 3, as a multiple of ReviveDuration */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Upgrade")
	TArray<float> UpgradeReviveTimeScale = { 1.0f, 0.75f, 0.5f };

	/** Time a revive takes after the upgrade */
	float GetReviveDuration() const { return ReviveDuration * ForUpgrade(UpgradeReviveTimeScale); }

	/** Maximum distance between the healer and the downed teammate */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Medkit", meta = (ClampMin = 0, Units = "cm"))
	float ReviveDistance = 200.0f;

	/** Maximum angle between the healer's aim and the downed teammate when starting */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Medkit", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float ReviveAngle = 35.0f;

	/** Time between server checks for cancelling or finishing the revive */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Medkit", meta = (ClampMin = 0.02, ClampMax = 1, Units = "s"))
	float ReviveCheckInterval = 0.1f;

	/** Teammate being revived. Null when not in use */
	UPROPERTY(ReplicatedUsing = OnRep_ReviveTarget)
	TObjectPtr<ADimhallowCharacter> ReviveTarget;

	/** Bandage being wrapped, looped for as long as the revive lasts */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Medkit|Sound")
	TObjectPtr<class USoundBase> BandageSound;

	/** Plays the bandage loop while a revive is in progress. Created on demand on each machine */
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> BandageAudio;

	/** Server world time the revive started at, used by both players' progress bars */
	UPROPERTY(Replicated)
	double ReviveStartTime = 0.0;

	/** Checks the revive while it's in progress */
	FTimerHandle ReviveCheckTimer;

	/** Fastest the healer may move while reviving */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Medkit", meta = (ClampMin = 0, Units = "cm/s"))
	float ReviveMoveSpeed = 120.0f;

public:

	/** Constructor */
	AMedkitItem();

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Adds the reviving state to the slot label */
	virtual FText GetSlotLabel() const override;

	/** Upgrades this kind of item can take at the station: levels 1 to 3 */
	virtual int32 GetMaxUpgradeLevel() const override { return 3; }

	/** A downed holder can use it on themselves */
	virtual bool CanUseWhileDowned() const override { return true; }

	/** Slows the healer while reviving */
	virtual float GetUseMoveSpeed() const override { return ReviveTarget ? ReviveMoveSpeed : -1.0f; }

	/** Returns the teammate being revived, or null */
	UFUNCTION(BlueprintPure, Category="Item|Medkit")
	ADimhallowCharacter* GetReviveTarget() const { return ReviveTarget; }

	/** Returns the revive progress from 0 to 1. Zero when not in use */
	UFUNCTION(BlueprintPure, Category="Item|Medkit")
	float GetReviveProgress() const;

	/** Returns the downed teammate (or the holder, if downed) the holder could start reviving right now, or null. Works on any machine */
	ADimhallowCharacter* FindReviveTarget() const;

protected:

	/** Starts reviving the downed teammate in front of the holder */
	virtual void StartUse() override;

	/** Cancels the revive */
	virtual void StopUse() override;

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Returns true if the target is close enough and not behind a wall */
	bool IsInReach(const ADimhallowCharacter* Target) const;

	/** Returns the server world time on any machine */
	double GetServerTime() const;

	/** Server: cancels or finishes the revive */
	void TickRevive();

	/** Server: stops the revive without reviving */
	void CancelRevive();

	/** Server: revives the target and uses up the medkit */
	void FinishRevive();

	/** Starts or stops the bandage loop when the revive starts or ends on a client */
	UFUNCTION()
	void OnRep_ReviveTarget();

	/** Starts the bandage loop while reviving and stops it otherwise */
	void UpdateBandageSound();
};
