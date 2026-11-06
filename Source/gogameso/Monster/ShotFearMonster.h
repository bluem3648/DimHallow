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
