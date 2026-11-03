#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "ShotgunItem.generated.h"

/** Pellets of one shot that hit the same actor */
struct FShotgunPelletHits
{
	/** First pellet hit on the actor */
	FHitResult FirstHit;

	/** Number of pellets that hit the actor */
	int32 Count = 0;
};

/**
 *  Shotgun item. Clicking fires a cone of hitscan pellets where the holder is looking, R reloads from the holder's spare shells.
 *  Loaded shells stay in the gun when it's dropped. Spare shells belong to the player's inventory.
 *  Pellets that hit the same actor are merged into one point damage event with the holder's controller as instigator,
 *  so shot-fearing monsters react once per shot and flee from the shooter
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

	/** Damage per pellet. An actor hit by several pellets takes the sum in one event. Monsters only check that it's above zero */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun", meta = (ClampMin = 0))
	float Damage = 1.0f;

	/** Pellets fired per shot. One flies straight at the crosshair, the rest form a ring around it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun", meta = (ClampMin = 1))
	int32 PelletCount = 8;

	/** Half angle of the cone the ring pellets spread over */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun", meta = (ClampMin = 0, ClampMax = 45, Units = "deg"))
	float SpreadAngle = 6.0f;

	/** How much each ring pellet strays from its even spot, as a fraction of the spread. 0 fires the same pattern every time */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun", meta = (ClampMin = 0, ClampMax = 1))
	float SpreadJitter = 0.5f;

	/** Minimum time between shots */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun", meta = (ClampMin = 0, Units = "s"))
	float FireInterval = 0.5f;

	/** How far monsters hear the shot */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun", meta = (ClampMin = 0, Units = "cm"))
	float NoiseRadius = 3000.0f;

	/** Audible shot asset, replaceable in the shotgun Blueprint. */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects") TObjectPtr<class USoundBase> FireSound;
	/** Click when the trigger is pulled with no shells loaded. */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects") TObjectPtr<class USoundBase> DryFireSound;
	/** Shell going in and the pump being worked. */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects") TObjectPtr<class USoundBase> ReloadSound;
	/** Radius at which players stop hearing the gun. */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects", meta=(ClampMin="1", Units="cm")) float FireSoundRadius = 3000.f;
	/** Brief lifetime makes the instantaneous hitscan shot visible. */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects", meta=(ClampMin="0.01", Units="s")) float TrailLifetime = 0.15f;
	/** Visible pellet trail width. */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects", meta=(ClampMin="0.1", Units="cm")) float TrailWidth = 1.5f;
	/** Plays cosmetic effects using the server's actual trace endpoints, without retracing or damage. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastShotEffects(FVector_NetQuantize Start, const TArray<FVector_NetQuantize>& Ends);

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

	/** Returns the direction of every pellet in one shot, spread around Direction */
	TArray<FVector> MakePelletDirections(const FVector& Direction) const;

	/** Traces every pellet from Start and groups the hits by actor */
	TMap<AActor*, FShotgunPelletHits> TracePellets(const FVector& Start, const FVector& Direction, TArray<FVector_NetQuantize>* OutEnds = nullptr) const;

	/** Loads shells from the holder's spare shells */
	virtual void Reload() override;
};
