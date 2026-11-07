#pragma once

#include "CoreMinimal.h"
#include "MonsterBase.h"
#include "ShotFearMonster.generated.h"

/**
 *  Monster that fears gunfire
 *  Chases and attacks the first player it sees until it loses them. It makes no noise of its own.
 *  Any hit, such as a shotgun blast, makes it drop everything and run far away from whoever hit it.
 *  Once it's far enough or has run for long enough it forgets who it was after and goes back to wandering
 */
UCLASS()
class GOGAMESO_API AShotFearMonster : public AMonsterBase
{
	GENERATED_BODY()

public:

	/** The deer body with its walk, run, idle and antler attack. It flinches when hit before running off */
	AShotFearMonster();

protected:

	/** Run speed while fleeing after being hit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, Units = "cm/s"))
	float FleeSpeed = 650.0f;

	/** How far from where we were hit we need to get before we stop fleeing. Lower it on small maps */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, Units = "cm"))
	float FleeDistance = 6000.0f;

	/** Longest time to keep fleeing, in case there's no way to get far enough */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, Units = "s"))
	float FleeMaxDuration = 10.0f;

	/** Length of each leg of the run. A new leg is picked every time one ends, always heading away from whoever hit us */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Flee", meta = (ClampMin = 0, Units = "cm"))
	float FleeStepDistance = 1500.0f;

	/** How long to keep chasing a player we can no longer see */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sight", meta = (ClampMin = 0, Units = "s"))
	float LoseSightTime = 3.0f;

	/** When a player came into sight, and when we last saw them */
	struct FSeenPlayer
	{
		float FirstSeenTime = 0.0f;
		float LastSeenTime = 0.0f;
	};

	/** Player currently being chased. Kept until we lose them, even if other players are closer */
	TWeakObjectPtr<APawn> ChaseTarget;

	/** Players seen within the last LoseSightTime. The one that came into sight first wins when picking a target */
	TMap<TWeakObjectPtr<APawn>, FSeenPlayer> SeenPlayers;

	/** Where whoever hit us was standing. We flee away from it */
	FVector FleeOrigin = FVector::ZeroVector;

	/** World time at which we started fleeing */
	float FleeStartTime = 0.0f;

	/** Runs the first leg of the flight once the flinch is over */
	FTimerHandle FleeStartTimer;

	/** Thin glowing shell over the body: green haze rising off it while hunting, brightest around the eyes. Follows the body's pose */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Monster|Aura")
	TObjectPtr<USkeletalMeshComponent> AuraMesh;

	/** Glow around the eyes while hunting, on the aura material's HaloIntensity */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0))
	float AuraHalo = 6.0f;

	/** Aura material made in BeginPlay. It fades in with the eyes when the hunt starts and out when it ends */
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> AuraMaterial;

	/** Material of the green smoke puffs rising from the eyes and the mouth while hunting. It needs Fade, Frame (cell of an 8x8 smoke flipbook) and Rotation scalars */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura")
	TObjectPtr<class UMaterialInterface> WispMaterial;

	/** Where the smoke comes from, on the body in its rest pose (+Y ahead, feet at 0). They move with the head */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura")
	TArray<FVector> WispSources;

	/** Puffs per second at the height of the hunt, from all the sources together */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0, Units = "Hz"))
	float WispRate = 30.0f;

	/** How long each puff lasts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0.1, Units = "s"))
	float WispLifetime = 1.3f;

	/** Size of a puff when it leaves the face, and when it fades out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0, Units = "cm"))
	float WispStartSize = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0, Units = "cm"))
	float WispEndSize = 18.0f;

	/** How fast puffs rise, and how fast they drift off to the side at random */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0, Units = "cm/s"))
	float WispRiseSpeed = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0, Units = "cm/s"))
	float WispDriftSpeed = 12.0f;

	/** How much the puffs move along with the head. 1 keeps them on the face, 0 leaves them behind in the air as the deer runs on */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0, ClampMax = 1))
	float WispFollow = 0.95f;

	/** Where the head was last frame and how it was turned, to carry the puffs along with it */
	FTransform LastWispHead = FTransform::Identity;
	bool bHasWispHeadLocation = false;

	/** Flipbook cells per second each puff's smoke plays at */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 0, Units = "Hz"))
	float WispFrameRate = 24.0f;

	/** Most puffs alive at once */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Aura", meta = (ClampMin = 1, ClampMax = 128))
	int32 WispMaxCount = 64;

	/** One smoke puff: a camera facing sprite left behind in the world, rising and fading */
	struct FWisp
	{
		TObjectPtr<class UMaterialBillboardComponent> Sprite;
		TObjectPtr<UMaterialInstanceDynamic> Material;
		FVector Velocity = FVector::ZeroVector;
		float Age = 0.0f;
		float StartFrame = 0.0f;
		bool bAlive = false;
	};

	/** Pool of puffs, made in BeginPlay on machines that draw */
	TArray<FWisp> Wisps;

	/** Keeps the pooled sprites and materials from being collected */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> WispObjects;

	/** Puffs owed by the spawn rate, carried from frame to frame */
	float WispSpawnDebt = 0.0f;

	/** Spawns, moves, grows and fades the puffs */
	void UpdateWisps(float DeltaTime);

protected:

	//~Begin AActor interface
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	//~End AActor interface

	//~Begin AMonsterBase interface
	virtual void UpdateState() override;
	virtual void OnHit(float Damage, AController* EventInstigator, AActor* DamageCauser) override;

public:

	/** Gunshots send this monster fleeing */
	virtual bool ReactsToShots() const override { return true; }

protected:
	//~End AMonsterBase interface

	/** Updates the record of which players are in sight and since when */
	void UpdateSeenPlayers();

	/** Starts the next leg of the run, heading away from the flee origin */
	void FleeStep();
};
