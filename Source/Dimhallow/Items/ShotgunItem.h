#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "ShotgunItem.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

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
 *  It's a break-action gun held in the right hand: reloading drops the barrels open and throws out whatever is in the chambers,
 *  the left hand pushes in a full set of fresh shells, and a flick of the right hand snaps the barrels shut.
 *  Unfired shells that fly out go back to the spare shells. The new shells count as loaded when the reload ends.
 *  Loaded shells stay in the gun when it's dropped. Spare shells belong to the player's inventory.
 *  Pellets that hit the same actor are merged into one point damage event with the holder's controller as instigator,
 *  so shot-fearing monsters react once per shot and flee from the shooter
 */
UCLASS()
class DIMHALLOW_API AShotgunItem : public AItemBase
{
	GENERATED_BODY()
	friend class FItemUseTest;

protected:

	/** Barrels, a separate part so they can drop open around the hinge pin at the part's pivot */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shotgun")
	TObjectPtr<UStaticMeshComponent> BarrelMesh;

	/** Shells the gun holds when fully loaded */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun", meta = (ClampMin = 1))
	int32 MaxLoadedShells = 2;

	/** Shells currently loaded. Synced to all players so whoever picks the gun up sees it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category="Shotgun", meta = (ClampMin = 0))
	int32 LoadedShells = 2;

	/** How far a shot reaches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun", meta = (ClampMin = 0, Units = "cm"))
	float Range = 5000.0f;

	/** Damage per pellet. An actor hit by several pellets takes the sum in one event: a monster or teammate takes it off their health */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun", meta = (ClampMin = 0))
	float Damage = 10.0f;

	/** Damage at upgrade levels 1, 2 and 3, as a multiple of Damage */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Upgrade")
	TArray<float> UpgradeDamageScale = { 1.0f, 1.3f, 1.6f };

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
	float NoiseRadius = 7000.0f;

	/** Audible shot asset, replaceable in the shotgun Blueprint. */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects") TObjectPtr<class USoundBase> FireSound;
	/** Click when the trigger is pulled with no shells loaded. */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects") TObjectPtr<class USoundBase> DryFireSound;
	/** Shell going in and the pump being worked. */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects") TObjectPtr<class USoundBase> ReloadSound;
	/** Radius at which players stop hearing the gun. */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects", meta=(ClampMin="1", Units="cm")) float FireSoundRadius = 7000.f;
	/** Tip of the barrels, between the two bores, in the barrel part's space. Flash and tracers start here; hits are still traced from the eyes */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects", meta=(Units="cm")) FVector MuzzleOffset = FVector(23.3f, 0.0f, 4.35f);
	/** Fire and smoke burst at the muzzle */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects") TObjectPtr<class UNiagaraSystem> MuzzleFlashEffect;
	/** Size of the muzzle burst, passed to the effect as its global scale */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects", meta=(ClampMin="0.01")) float MuzzleFlashScale = 0.3f;
	/** How fast a tracer streak flies to where its pellet stopped */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects", meta=(ClampMin="100", Units="CentimetersPerSecond")) float TracerSpeed = 15000.0f;
	/** Streak flying from the muzzle to where each pellet stopped */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects") TObjectPtr<class UNiagaraSystem> TracerEffect;
	/** Only this many pellets of a shot draw a tracer, so the cone doesn't look like a fan of lasers */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects", meta=(ClampMin="0")) int32 TracerCount = 4;
	/** Dust and chips where a pellet hits a surface */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects") TObjectPtr<class UNiagaraSystem> ImpactEffect;
	/** Burst where a pellet hits a monster that gunshots hurt, like the one that runs from them */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects") TObjectPtr<class UNiagaraSystem> MonsterHitEffect;
	/** Colour given to the monster hit burst */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects") FLinearColor MonsterHitColor = FLinearColor(0.45f, 0.02f, 0.02f);
	/** Size of the burst where a pellet hits a monster */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects", meta=(ClampMin="0.01")) float MonsterHitScale = 1.2f;
	/** Sparks where a pellet glances off a monster that gunshots do nothing to, so players can tell it's no use */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects") TObjectPtr<class UNiagaraSystem> ImmuneHitEffect;
	/** Size of each pellet's impact */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects", meta=(ClampMin="0.01")) float ImpactScale = 0.5f;
	/** Colour of the short flash of light the shot throws around */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects") FLinearColor MuzzleLightColor = FLinearColor(1.0f, 0.62f, 0.3f);
	/** Brightness of that flash */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects", meta=(ClampMin="0", Units="Candela")) float MuzzleLightIntensity = 60.0f;
	/** How far that flash lights the surroundings */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects", meta=(ClampMin="1", Units="cm")) float MuzzleLightRadius = 700.0f;
	/** How long that flash lasts */
	UPROPERTY(EditAnywhere, Category="Shotgun|Effects", meta=(ClampMin="0.01", Units="s")) float MuzzleLightDuration = 0.06f;
	/** Plays cosmetic effects using the server's actual trace endpoints, without retracing or damage. A zero normal means the pellet hit nothing */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastShotEffects(FVector_NetQuantize Start, const TArray<FVector_NetQuantize>& Ends, const TArray<FVector_NetQuantizeNormal>& Normals, const TArray<uint8>& HitKinds);

	/** What a pellet hit, sent with the shot effects */
	enum class EPelletHit : uint8 { Nothing, Surface, HurtMonster, ImmuneMonster };

	/** How long the break-open reload takes. The shells go in when it ends */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun|Reload", meta = (ClampMin = 0.1, Units = "s"))
	float ReloadDuration = 1.8f;

	/** How far the barrels drop open while reloading */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun|Reload", meta = (ClampMin = 0, ClampMax = 90, Units = "deg"))
	float BreakOpenAngle = 50.0f;

	/** Shell mesh the holder pushes into the chambers while reloading */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Shotgun|Reload")
	TObjectPtr<UStaticMesh> ShellMesh;

	/** Where each loaded shell sits in its chamber, in the barrel part's space. Shell meshes stand along their Z axis */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Shotgun|Reload")
	TArray<FTransform> ChamberShells;

	/** Server time the reload in progress started. Negative while not reloading. Synced so every player sees the same motion */
	UPROPERTY(Replicated)
	double ReloadStartTime = -1.0;

	/** Shells going in with the reload in progress */
	UPROPERTY(Replicated)
	int32 ReloadingShells = 0;

	/** Shells that were in the gun when the reload started, which fly out as the barrels open */
	UPROPERTY(Replicated)
	int32 EjectedShells = 0;

	/** How long before the shells go in the reload sound starts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun|Reload", meta = (ClampMin = 0, Units = "s"))
	float ReloadSoundLeadTime = 0.5f;

	/** Ends the reload in progress */
	FTimerHandle ReloadTimer;

	/** Plays the reload sound shortly before the reload ends */
	FTimerHandle ReloadSoundTimer;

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

	/** Upgrades this kind of item can take at the station: levels 1 to 3 */
	virtual int32 GetMaxUpgradeLevel() const override { return 3; }


	/** Returns the barrels */
	virtual const UStaticMeshComponent* GetMovingPart() const override { return BarrelMesh; }

	/** Returns how far the reload in progress has played, from 0 to 1, or a negative value while not reloading. Works on every machine */
	float GetReloadProgress() const;

	/** Returns how many shells go in with the reload in progress */
	int32 GetReloadingShells() const { return ReloadingShells; }

	/** Returns how many old shells fly out with the reload in progress */
	int32 GetEjectedShells() const { return EjectedShells; }

	/** Returns how long the reload takes */
	float GetReloadDuration() const { return ReloadDuration; }

	/** Returns how far the barrels drop open while reloading */
	float GetBreakOpenAngle() const { return BreakOpenAngle; }

	/** Returns the shell mesh pushed into the chambers while reloading */
	UStaticMesh* GetShellMesh() const { return ShellMesh; }

	/** Returns where each loaded shell sits, in the barrel part's space */
	const TArray<FTransform>& GetChamberShells() const { return ChamberShells; }

protected:

	/** Fires one shot if a shell is loaded */
	virtual void StartUse() override;

	/** Returns the direction of every pellet in one shot, spread around Direction */
	TArray<FVector> MakePelletDirections(const FVector& Direction) const;

	/** Traces every pellet from Start and groups the hits by actor */
	TMap<AActor*, FShotgunPelletHits> TracePellets(const FVector& Start, const FVector& Direction, TArray<FVector_NetQuantize>* OutEnds = nullptr, TArray<FVector_NetQuantizeNormal>* OutNormals = nullptr, TArray<uint8>* OutHitKinds = nullptr) const;

	/** Lights the surroundings for a moment at the muzzle */
	void FlashMuzzleLight(const FVector& Location);

	/** Starts the break-open reload if there's room and spare shells */
	virtual void Reload() override;

	/** Server: puts the shells in once the reload has played out */
	void FinishReload();

	/** Server: plays one of the reload sounds to everyone, a little before the shells go in */
	void PlayReloadSound();

	/** Server: stops the reload in progress without loading anything */
	void CancelReload();

	/** Stops reloading when the gun shorts out */
	virtual void OnShockChanged() override;

	/** Hides the barrels with the rest of the floor mesh, and stops reloading when put away */
	virtual void ApplyHeldState() override;
};
