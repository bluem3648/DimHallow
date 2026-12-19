#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "FlareItem.generated.h"

class UPointLightComponent;
class ULightSourceComponent;

/**
 *  Flare item. Clicking lights it and throws it along the holder's aim in one go.
 *  A thrown flare burns for a while, draws light-reactive monsters, and is gone when it burns out.
 *  An unlit flare can be dropped and picked up like any other item. Each flare takes one slot
 */
UCLASS()
class DIMHALLOW_API AFlareItem : public AItemBase
{
	GENERATED_BODY()

	/** Glow of the burning flare */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPointLightComponent> PointLight;

	/** Lets monsters perceive the glow */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<ULightSourceComponent> LightSource;

protected:

	/** Time a thrown flare keeps burning before it disappears */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Flare", meta = (ClampMin = 0.1, Units = "s"))
	float BurnDuration = 30.0f;

	/** Speed the flare leaves the holder's hand at */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Flare", meta = (ClampMin = 0, Units = "cm/s"))
	float ThrowSpeed = 1200.0f;

	/** Extra upward pitch added to the aim so the flare flies in an arc */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Flare", meta = (ClampMin = 0, ClampMax = 60, Units = "deg"))
	float ThrowUpAngle = 10.0f;

	/** Distance in front of the holder's eyes the flare is released from */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Flare", meta = (ClampMin = 0, Units = "cm"))
	float ThrowStartDistance = 50.0f;

	/** If true, the flare has been lit and thrown. Synced to all players */
	UPROPERTY(ReplicatedUsing = OnRep_Lit)
	bool bLit = false;

	/** How much a thrown flare bounces off the ground. 0 stops dead, 1 bounces back as fast as it hit */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Flare", meta = (ClampMin = 0, ClampMax = 1))
	float BounceRestitution = 0.1f;

	/** How much a thrown flare grips the ground instead of sliding along it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Flare", meta = (ClampMin = 0))
	float GroundFriction = 1.2f;

	/** How fast a thrown flare stops rolling once on the ground */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Flare", meta = (ClampMin = 0))
	float RollDamping = 2.0f;

	/** Smoke rising from a burning flare. Seen on every machine; monsters don't perceive it */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<class UNiagaraComponent> Smoke;

	/** Sparks spitting from a burning flare */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<class UNiagaraComponent> Sparks;

	/** Strike and hiss played where the flare is lit and thrown */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Flare|Sound")
	TObjectPtr<class USoundBase> IgniteSound;

	/** Hiss looped for as long as the flare burns, fading in under the end of the ignition */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Flare|Sound")
	TObjectPtr<class USoundBase> BurnSound;

	/** How loud the hiss is */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Flare|Sound", meta = (ClampMin = 0))
	float BurnSoundVolume = 0.6f;

	/** Plays the hiss on this machine while the flare burns */
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> BurnAudio;

	/** Destroys the flare once it burns out */
	FTimerHandle BurnOutTimer;

	/** Burn time at upgrade levels 1, 2 and 3, as a multiple of BurnDuration */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Upgrade")
	TArray<float> UpgradeBurnScale = { 1.0f, 1.4f, 1.8f };

	/** Light reach at upgrade levels 1, 2 and 3, as a multiple of the light's own attenuation radius */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Upgrade")
	TArray<float> UpgradeRangeScale = { 1.0f, 1.3f, 1.6f };

	/** Attenuation radius before any upgrade */
	float BaseLightRadius = -1.0f;

	/** Widens the light */
	virtual void OnUpgradeChanged() override;

public:

	/** Upgrades this kind of item can take at the station: levels 1 to 3 */
	virtual int32 GetMaxUpgradeLevel() const override { return 3; }

	/** Seconds it burns after the upgrade */
	float GetBurnDuration() const { return BurnDuration * ForUpgrade(UpgradeBurnScale); }

	/** Constructor */
	AFlareItem();

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Returns true once the flare has been lit and thrown */
	UFUNCTION(BlueprintPure, Category="Item|Flare")
	bool IsLit() const { return bLit; }

protected:

	/** A burning flare goes out by itself on the floor, so it stays awake on the network until then */
	virtual bool IsBusyOnFloor() const override { return bLit; }

	/** Lights the flare and throws it */
	virtual void StartUse() override;

	/** Called on clients when the lit state is replicated */
	UFUNCTION()
	void OnRep_Lit();

	/** Shows the glow and switches the mesh to thrown collision while lit */
	void ApplyLitState();

	/** Server: removes the burnt out flare */
	void BurnOut();
};
