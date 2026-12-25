#pragma once

#include "CoreMinimal.h"
#include "Items/MusicBoxItem.h"
#include "PhonographItem.generated.h"

/** Server: the phonograph was taken from where it had been playing */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnPhonographTaken, class APhonographItem*);

/**
 *  Wind-up phonograph from the sound seekers' nest (ASoundSeekerNestActor), wanted by the phonograph commission.
 *  In the nest it plays without running down and keeps the spiders calm (PlayUntilTaken). Picking it up cuts the music for good.
 *  From then on it works like the music box: holding the mouse button winds it, letting go plays it and calms monsters around it. It is
 *  carried in both arms, and unlike the music box its worn ratchet is loud enough for monsters to hear while it is wound
 */
UCLASS()
class DIMHALLOW_API APhonographItem : public AMusicBoxItem
{
	GENERATED_BODY()
	friend class FSoundNestTest;

public:

	/** Constructor */
	APhonographItem();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Name and state for the slot, without the seconds while it plays by itself */
	virtual FText GetSlotLabel() const override;

	/** Turn of the crank (0) on the side of the box and of the record (1) on top */
	virtual FQuat GetMovingPartTurn(int32 PartIndex) const override;

	/** Not something the upgrade station takes */
	virtual int32 GetMaxUpgradeLevel() const override { return 1; }

	/** Server: plays without running down, standing fast where it is, until someone picks it up */
	void PlayUntilTaken();

	/** Whether it is still playing by itself in the nest */
	bool IsPlayingUntilTaken() const { return bPlayingUntilTaken; }

	/** Server: cuts the music if it was playing by itself */
	virtual void OnPickedUp(APawn* NewHolder) override;

	/** Server: puts it down with a thud that monsters hear */
	virtual void OnDropped(const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator) override;

	/** Server: fires once, when it is taken from where it had been playing */
	FOnPhonographTaken OnTaken;

protected:

	/** Playing by itself changes nothing over the network, so only a wound one stays awake */
	virtual bool IsBusyOnFloor() const override { return !bPlayingUntilTaken && Super::IsBusyOnFloor(); }

	/** How fast the record turns while the music plays */
	UPROPERTY(EditAnywhere, Category="Item|Phonograph", meta = (ClampMin = 0, Units = "deg/s"))
	float RecordTurnSpeed = 468.0f;

	/** How far monsters hear the ratchet while it is being wound. 0 winds in silence. Sound seekers ignore anything below their QuietestHeardRadius */
	UPROPERTY(EditAnywhere, Category="Item|Phonograph", meta = (ClampMin = 0, Units = "cm"))
	float WindNoiseRadius = 1200.0f;

	/** Time between the ratchet noises monsters hear */
	UPROPERTY(EditAnywhere, Category="Item|Phonograph", meta = (ClampMin = 0.05, Units = "s"))
	float WindNoiseInterval = 0.5f;

	/** Heavy thud of the box hitting the ground */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Phonograph")
	TObjectPtr<USoundBase> DropSound;

	/** How far monsters hear it being put down */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Phonograph", meta = (ClampMin = 0, Units = "cm"))
	float DropNoiseRadius = 1500.0f;

	/** Needle torn off the record as it is taken from the nest. Everyone hears it */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Phonograph")
	TObjectPtr<USoundBase> NeedleSound;

	/** True while it plays by itself in the nest */
	UPROPERTY(Replicated)
	bool bPlayingUntilTaken = false;

	/** Server: world time of the next ratchet noise */
	double NextWindNoiseTime = 0.0;
};
