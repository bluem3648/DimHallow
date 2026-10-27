#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "ShotgunItem.generated.h"

/**
 *  Shotgun item. Clicking fires a hitscan shot where the holder is looking, R reloads from the holder's spare shells.
 *  Loaded shells stay in the gun when it's dropped. Spare shells belong to the player's inventory.
 *  Hits apply point damage with the holder's controller as instigator, so shot-fearing monsters flee from the shooter
 */
UCLASS()
class GOGAMESO_API AShotgunItem : public AItemBase
{
	GENERATED_BODY()
	friend class FItemUseTest;

protected:

	/** Shells the gun holds when fully loaded */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun", meta = (ClampMin = 1))
	int32 MaxLoadedShells = 2;

	/** Shells currently loaded. Synced to all players so whoever picks the gun up sees it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="Shotgun", meta = (ClampMin = 0))
	int32 LoadedShells = 2;

	/** How far a shot reaches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun", meta = (ClampMin = 0, Units = "cm"))
	float Range = 5000.0f;

	/** Damage applied to what the shot hits. Monsters only check that it's above zero */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun", meta = (ClampMin = 0))
	float Damage = 1.0f;

	/** Minimum time between shots */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun", meta = (ClampMin = 0, Units = "s"))
	float FireInterval = 0.5f;

	/** How far monsters hear the shot */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun", meta = (ClampMin = 0, Units = "cm"))
	float NoiseRadius = 3000.0f;

	/** Server time of the last shot */
	double LastFireTime = -1000.0;

public:

	/** Constructor */
	AShotgunItem();

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Returns the number of loaded shells */
	UFUNCTION(BlueprintPure, Category="Shotgun")
	int32 GetLoadedShells() const { return LoadedShells; }

	/** Adds loaded and spare shells to the slot label */
	virtual FText GetSlotLabel() const override;

protected:

	/** Fires one shot if a shell is loaded */
	virtual void StartUse() override;

	/** Loads shells from the holder's spare shells */
	virtual void Reload() override;
};
