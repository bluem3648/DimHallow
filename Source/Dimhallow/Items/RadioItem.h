#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "RadioItem.generated.h"

class USoundBase;

/**
 *  Radio item. Transmits the holder's voice while they keep the mouse button pressed.
 *  Players carrying a radio anywhere in their inventory hear the transmission through a radio effect
 *  once they are too far away to hear the voice itself. The voice playback is done by UVoiceChatComponent
 */
UCLASS()
class DIMHALLOW_API ARadioItem : public AItemBase
{
	GENERATED_BODY()

public:

	/** How far monsters can hear the voice coming out of the other players' radios while this one transmits. 0 keeps receiving radios silent to monsters */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item|Radio", meta = (ClampMin = 0, Units = "cm"))
	float ReceiverNoiseRadius = 0.0f;

	/** Time interval between noises reported at the receiving radios while the holder keeps talking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item|Radio", meta = (ClampMin = 0.05, Units = "s"))
	float ReceiverNoiseInterval = 0.5f;

	/** Sound played to players carrying a radio when a transmission starts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item|Radio")
	USoundBase* TransmitStartSound;

	/** Sound played to players carrying a radio when a transmission ends */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item|Radio")
	USoundBase* TransmitEndSound;

	/** How loud the start and end beeps are */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Radio", meta = (ClampMin = 0))
	float TransmitBeepVolume = 0.6f;

	/** Sound played over and over to players carrying a radio for as long as the holder keeps transmitting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item|Radio")
	USoundBase* TransmitLoopSound;

	/** Volume of the loop sound, kept low so the voice coming through stays clear */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item|Radio", meta = (ClampMin = 0, ClampMax = 1))
	float TransmitLoopVolume = 0.55f;

	/** How far monsters hear the holder's own voice while they transmit, at upgrade levels 1, 2 and 3 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item|Upgrade")
	TArray<float> UpgradeTransmitNoiseScale = { 1.0f, 0.6f, 0.3f };

	/** Static heard through this radio at upgrade levels 1, 2 and 3, as a multiple of TransmitLoopVolume */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Item|Upgrade")
	TArray<float> UpgradeStaticScale = { 1.0f, 0.6f, 0.3f };

protected:

	/** If true, the holder is transmitting on this radio */
	UPROPERTY(ReplicatedUsing = OnRep_Transmitting)
	bool bTransmitting = false;

	/** Plays the loop sound on this machine, made the first time it is needed */
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> TransmitLoopAudio;

	/** Timer for the next noise reported at the receiving radios */
	FTimerHandle ReceiverNoiseTimer;

public:

	/** Constructor */
	ARadioItem();

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Adds the transmitting state to the slot label */
	virtual FText GetSlotLabel() const override;

	/** Returns true if the holder is transmitting on this radio */
	bool IsTransmitting() const { return bTransmitting; }

	/** How far monsters hear the holder's voice while transmitting, as a multiple of the usual distance */
	float GetTransmitNoiseScale() const { return ForUpgrade(UpgradeTransmitNoiseScale); }

	/** Upgrades this kind of item can take at the station: levels 1 to 3 */
	virtual int32 GetMaxUpgradeLevel() const override { return 3; }


	/** Returns true if the pawn is transmitting on a radio. Works on every machine */
	static bool IsPawnTransmitting(const APawn* Pawn);

	/** Returns true if the pawn carries a radio in any slot. Works on every machine */
	static bool DoesPawnCarryRadio(const APawn* Pawn);

protected:

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Starts transmitting */
	virtual void StartUse() override;

	/** Stops transmitting */
	virtual void StopUse() override;

	/** Server: changes the transmitting state */
	void SetTransmitting(bool bNewTransmitting);

	/** Called on clients when the transmitting state is replicated */
	UFUNCTION()
	void OnRep_Transmitting();

	/** Plays the start or end sound and starts or stops the loop sound, if this machine's player carries a radio */
	void PlayTransmitSound();

	/** Plays the loop sound again from the start while the holder keeps transmitting, so the sound need not be a looping asset */
	UFUNCTION()
	void OnTransmitLoopFinished();

	/** Server: lets monsters hear the voice at the other players' radios while the holder is talking */
	void ReportReceiverNoise();
};
