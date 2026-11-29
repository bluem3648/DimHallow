// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WellHauntActor.generated.h"

class AWellGhost;
class AWellWinchActor;
struct FMonsterSound;

/**
 *  Placed at a well's origin in the well module. Fills a hidden gauge from the noise made near the well and,
 *  when it is full, wakes the well's ghost once. Server only: nothing here is drawn or replicated.
 *  Quiet players can wind the treasure up and leave; talking, running or shooting while they do brings the ghost
 */
UCLASS()
class DIMHALLOW_API AWellHauntActor : public AActor
{
	GENERATED_BODY()

#if WITH_EDITORONLY_DATA
	/** Editor icon so the actor can be clicked */
	UPROPERTY()
	TObjectPtr<class UBillboardComponent> Sprite;
#endif

public:

	/** Constructor */
	AWellHauntActor();

	/** Noises within this distance of the well count toward the gauge */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Haunt", meta = (ClampMin = 0, Units = "cm"))
	float GaugeRadius = 1200.0f;

	/** Gauge value that wakes the ghost */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Haunt", meta = (ClampMin = 1))
	float GaugeMax = 100.0f;

	/** How fast the gauge empties, per second, once it has been quiet for DecayDelay */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Haunt", meta = (ClampMin = 0))
	float GaugeDecayPerSecond = 3.0f;

	/** Seconds of quiet after the last noise before the gauge starts to empty. Longer than the gap between crank creaks, so winding never lets it fall */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Haunt", meta = (ClampMin = 0, Units = "s"))
	float DecayDelay = 2.5f;

	/** Gauge added by each voice chat noise. Talking reports every 0.5 s, so 4 is 8 a second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Haunt", meta = (ClampMin = 0))
	float VoiceGauge = 4.0f;

	/** Gauge added by each running footstep */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Haunt", meta = (ClampMin = 0))
	float FootstepGauge = 3.0f;

	/** Gauge added by a gunshot */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Haunt", meta = (ClampMin = 0))
	float GunshotGauge = 60.0f;

	/** Gauge added by one crank creak, picked at random in this range. About 7 creaks wind the rope all the way, about 50 in all */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Haunt", meta = (ClampMin = 0))
	FVector2D CreakGauge = FVector2D(3.0f, 11.0f);

	/** Gauge added by any other noise, such as a dropped battery */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Haunt", meta = (ClampMin = 0))
	float OtherGauge = 5.0f;

	/** Ghost spawned when the well wakes */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Well|Haunt")
	TSubclassOf<AWellGhost> GhostClass;

	/** Current gauge. Server only */
	float GetGauge() const { return Gauge; }

	/** True once the ghost has woken here. It wakes once per well */
	bool HasWoken() const { return bWoken; }

	/** Server: fills the gauge to the top at once, for testing */
	void FillGaugeOnServer() { AddGauge(GaugeMax, TEXT("test")); }

	virtual void Tick(float DeltaSeconds) override;

protected:

	/** Hidden gauge, 0 to GaugeMax */
	float Gauge = 0.0f;

	/** Seconds since a noise last added to the gauge */
	float QuietTime = 0.0f;

	/** Set when the ghost has woken */
	bool bWoken = false;

	/** This well's rope gear, found next to the actor on BeginPlay */
	UPROPERTY(Transient)
	TObjectPtr<AWellWinchActor> Winch;

	/** Handle of the noise listener */
	FDelegateHandle SoundHandle;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Weighs a noise made anywhere and adds it if it was near the well */
	void OnSound(const FMonsterSound& Sound);

	/** Adds to the gauge and wakes the ghost when it is full */
	void AddGauge(float Amount, const TCHAR* Why);

	/** The gauge is full: wakes the ghost. Spawns the ghost, which takes it from there */
	void Wake();
};
