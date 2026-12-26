#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "RitualAltarActor.generated.h"

class AAltarDiggerMonster;
class ADimhallowCharacter;
class UBoxComponent;
class ULightSourceComponent;
class UPointLightComponent;
class USoundSourceComponent;
class UStaticMeshComponent;

/**
 *  Stone altar of the altar module (Lv_Altar_S01), for the ritual commission. A player carrying the offering (AOfferingItem) presses E
 *  to lay it on the altar; then players hold E in front of it to perform the ritual. While anyone performs it the altar's candles burn
 *  and the chant carries far, so monsters nearby come to it, and small diggers (AAltarDiggerMonster) keep climbing out of the ground
 *  around it; they dig themselves back in once the ritual is finished. Letting go keeps what was done so far. When it is finished the candles
 *  flare up and go out and the ritual commission counts it (SubMissionEvents::RitualDone).
 *  Place it at the foot of the altar mesh (the altar slab's centre on the ground), facing the way in
 */
UCLASS()
class DIMHALLOW_API ARitualAltarActor : public AActor, public IInteractable
{
	GENERATED_BODY()
	friend class FAltarDiggerTest;

	/** What the player looks at. Covers the altar slab */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UBoxComponent> HitBox;

	/** The offering lying on the altar, shown once it is laid there */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> OfferingMesh;

	/** Candle flames on the altar, lit while the ritual is performed */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TArray<TObjectPtr<UPointLightComponent>> CandleLights;

	/** Makes the burning candles a light that light-drawn monsters come to */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<ULightSourceComponent> CandleLure;

	/** The chant, heard by sound-drawn monsters far away while the ritual is performed */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USoundSourceComponent> ChantNoise;

public:

	/** Constructor */
	ARitualAltarActor();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual FText GetInteractionText_Implementation() const override;

	/** Returns the prompt for a player looking at it. bOutActionable is true if pressing E does something */
	FText GetPromptFor(const ADimhallowCharacter* Character, bool& bOutActionable) const;

	/** True when the offering lies on the altar and the ritual is not finished: holding E performs it */
	bool IsReadyForRitual() const { return bOffered && !bDone; }

	/** True once the offering lies on the altar */
	bool HasOffering() const { return bOffered; }

	/** True once the ritual is finished */
	bool IsDone() const { return bDone; }

	/** Share of the ritual done, 0 to 1 */
	float GetProgress() const { return Progress; }

	/** True while somebody performs the ritual */
	bool IsChanting() const { return bChanting; }

	/** Server: checks the player really looks at the altar, then lays their offering on it */
	bool HandleInteractionRequest(ADimhallowCharacter* Character);

	/** Server: takes the offering out of the player's arms and lays it on the altar. False if they carry none or one lies there */
	bool PlaceOffering(ADimhallowCharacter* Character);

	/** Server: the player starts performing the ritual. False if they are too far or it cannot be performed */
	bool StartChantOnServer(ADimhallowCharacter* Character);

	/** Server: the player lets go */
	void StopChantOnServer(ADimhallowCharacter* Character);

	/** Server, for tests: the offering lies on the altar at once */
	void DebugPlaceOffering();

	/** Server, for tests: advances the ritual as if somebody performed it for this long */
	void DebugAdvance(float Seconds);

protected:

	/** Time one player takes to perform the whole ritual. More players do not make it faster */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ritual", meta = (ClampMin = 1, Units = "s"))
	float RitualSeconds = 20.0f;

	/** How close to the altar a player has to stay while performing the ritual */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ritual", meta = (ClampMin = 50, Units = "cm"))
	float ChantReach = 280.0f;

	/** How far sound-drawn monsters hear the chant */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ritual", meta = (ClampMin = 0, Units = "cm"))
	float ChantNoiseRadius = 6000.0f;

	/** How far light-drawn monsters see the candles */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ritual", meta = (ClampMin = 0, Units = "cm"))
	float CandleLureRadius = 3000.0f;

	/** Brightness of each candle while the ritual is performed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ritual", meta = (ClampMin = 0, Units = "cd"))
	float CandleIntensity = 30.0f;

	/** How long the candles flare and die down once the ritual is finished */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ritual", meta = (ClampMin = 0, Units = "s"))
	float FlareTime = 3.0f;

	/** Monster that keeps climbing out of the ground around the altar while the ritual is performed. None sends nothing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ritual|Diggers")
	TSubclassOf<AAltarDiggerMonster> DiggerClass;

	/** Time from the start of the ritual to the first digger */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ritual|Diggers", meta = (ClampMin = 0, Units = "s"))
	float FirstDiggerDelay = 1.0f;

	/** Time between one digger and the next. Only runs while the ritual is performed and fewer than MaxDiggers are alive */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ritual|Diggers", meta = (ClampMin = 0.1, Units = "s"))
	float DiggerInterval = 3.0f;

	/** Most diggers alive around the altar at once */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ritual|Diggers", meta = (ClampMin = 0))
	int32 MaxDiggers = 4;

	/** Closest to the altar a digger comes out */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ritual|Diggers", meta = (ClampMin = 0, Units = "cm"))
	float DiggerMinDistance = 250.0f;

	/** Farthest from the altar a digger comes out */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ritual|Diggers", meta = (ClampMin = 0, Units = "cm"))
	float DiggerMaxDistance = 600.0f;

	/** How far above or below the foot of the altar the ground may be where a digger comes out. Keeps them off boulders and roots */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ritual|Diggers", meta = (ClampMin = 0, Units = "cm"))
	float DiggerMaxHeightDifference = 40.0f;

	/** Looping chant played at the altar while the ritual is performed. None plays nothing */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ritual")
	TObjectPtr<class USoundBase> ChantSound;

	/** Played once when the ritual is finished */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ritual")
	TObjectPtr<class USoundBase> FinishSound;

	/** Played when the offering is laid on the altar */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ritual")
	TObjectPtr<class USoundBase> OfferingSound;

	/** Played as the candles catch fire each time the ritual is taken up */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Ritual")
	TObjectPtr<class USoundBase> CandleSound;

	/** How far players hear the offering, the candles and, twice as far, the end of the ritual */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ritual", meta = (ClampMin = 1, Units = "cm"))
	float EffectSoundRadius = 3000.0f;

	/** Every machine: plays a one-shot sound at the altar */
	void PlayAltarSound(class USoundBase* Sound, float Radius) const;

	/** What this machine has already shown, so each sound plays once */
	bool bShownOffering = false;
	bool bShownChanting = false;

	/** Plays ChantSound while the ritual is performed */
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> ChantAudio;

	/** Whether the offering lies on the altar */
	UPROPERTY(ReplicatedUsing=OnRep_State)
	bool bOffered = false;

	/** Whether the ritual is finished */
	UPROPERTY(ReplicatedUsing=OnRep_State)
	bool bDone = false;

	/** Whether somebody performs the ritual right now */
	UPROPERTY(ReplicatedUsing=OnRep_State)
	bool bChanting = false;

	/** Share of the ritual done */
	UPROPERTY(Replicated)
	float Progress = 0.0f;

	/** Players performing the ritual */
	UPROPERTY(Transient)
	TArray<TObjectPtr<ADimhallowCharacter>> Chanters;

	/** Every machine: shows the offering and lights or puts out the candles */
	UFUNCTION()
	void OnRep_State();

	/** Server: sets the chanting state from Chanters */
	void RefreshChanting();

	/** Server: the ritual is finished */
	void Finish();

	/** Server: sends the next digger once it is due */
	void TickDiggers(float DeltaSeconds);

	/** Server: returns how many of the diggers sent are still alive */
	int32 CountDiggers();

	/** Server: picks open ground around the altar, not right under a player. False if none was found */
	bool FindDiggerSpot(FVector& OutGround) const;

	/** Server: diggers sent that are still there */
	TArray<TWeakObjectPtr<AAltarDiggerMonster>> Diggers;

	/** Server: time left until the next digger, or negative before the ritual was first performed */
	float DiggerCountdown = -1.0f;

	/** World time the ritual finished on this machine, or negative */
	double FinishedTime = -1.0;
};
