#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "FlashlightItem.generated.h"

class USpotLightComponent;
class ULightSourceComponent;

/**
 *  Flashlight item. Clicking turns it on or off.
 *  It shines while in the holder's hands or lying on the floor, and goes dark while carried in another slot.
 *  Monsters perceive it through its light source component
 */
UCLASS()
class DIMHALLOW_API AFlashlightItem : public AItemBase
{
	GENERATED_BODY()

	/** Beam of the flashlight. Points along the item's forward axis */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpotLightComponent> SpotLight;

	/** Lets monsters perceive the beam */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<ULightSourceComponent> LightSource;

protected:

	/** If true, the flashlight is switched on. Kept when dropped. Synced to all players */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_On, Category="Flashlight")
	bool bOn = false;

	/** Switch clicks played when the flashlight is turned on and off */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Flashlight|Sound")
	TObjectPtr<class USoundBase> SwitchOnSound;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Flashlight|Sound")
	TObjectPtr<class USoundBase> SwitchOffSound;

public:

	/** Constructor */
	AFlashlightItem();

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Returns true if the flashlight is switched on */
	UFUNCTION(BlueprintPure, Category="Flashlight")
	bool IsOn() const { return bOn; }

	/** Server: switches the flashlight off, such as when its holder goes down. Does nothing if it's already off */
	void SwitchOffOnServer();

	/** Adds the on/off state to the slot label */
	virtual FText GetSlotLabel() const override;

	/**
	 *  Moves the beam's origin to the lens of the flashlight another player sees in the holder's hand.
	 *  The beam keeps pointing where the holder looks. The holder's own view keeps the beam at the first person lens
	 */
	void PlaceBeamAt(const FTransform& HeldMeshTransform);

	/** Puts the beam back where the Blueprint has it, for the holder's own first person view */
	void RestoreBeam();

protected:

	/** Matches the beam to the initial state */
	virtual void BeginPlay() override;

	/** Reach of the beam at upgrade levels 1, 2 and 3, as a multiple of the light's own attenuation radius */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Upgrade")
	TArray<float> UpgradeRangeScale = { 1.0f, 1.35f, 1.7f };

	/** Attenuation radius before any upgrade */
	float BaseBeamRadius = -1.0f;

	/** Lengthens the beam */
	virtual void OnUpgradeChanged() override;

public:
	/** Upgrades this kind of item can take at the station: levels 1 to 3 */
	virtual int32 GetMaxUpgradeLevel() const override { return 3; }

protected:

	/** A flashlight left on can still change on the floor, so it stays awake on the network while it is on */
	virtual bool IsBusyOnFloor() const override { return bOn; }

	/** Toggles the flashlight */
	virtual void StartUse() override;

	/** Updates the beam when the item is picked up, dropped or switched */
	virtual void ApplyHeldState() override;

	/** Flickers while about to short out, dark while shorted */
	virtual void OnShockChanged() override;

	/** Called on clients when the on/off state is replicated */
	UFUNCTION()
	void OnRep_On();

	/** Shows the beam only while switched on and not stowed in another slot */
	void UpdateBeam();

	/** Beam position relative to the item mesh as set in the Blueprint, restored when the beam is not placed in a hand */
	FVector BeamRestLocation = FVector::ZeroVector;
	bool bHasBeamRest = false;

	/** True in the dark moments of the flicker before the flashlight shorts out */
	bool bFlickerDark = false;
	FTimerHandle FlickerTimer;
};
