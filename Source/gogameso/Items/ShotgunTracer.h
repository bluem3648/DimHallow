#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShotgunTracer.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;

/**
 *  Local, cosmetic streak of one shotgun pellet. A trail effect that draws as it moves is carried from the muzzle to where the server's trace stopped.
 *  Spawned on every machine from the shot multicast; never replicated and never collides
 */
UCLASS(NotBlueprintable, Transient)
class AShotgunTracer : public AActor
{
	GENERATED_BODY()

public:

	/** Ticks to move the trail */
	AShotgunTracer();

	/** Starts flying the trail from Start to End at Speed in cm/s */
	void Launch(UNiagaraSystem* Trail, const FVector& Start, const FVector& End, float Speed);

	/** Moves the trail along its path and lets it fade once it arrives */
	virtual void Tick(float DeltaSeconds) override;

protected:

	/** The moving trail effect */
	UPROPERTY()
	TObjectPtr<UNiagaraComponent> TrailComponent;

	/** Path of the pellet */
	FVector StartLocation = FVector::ZeroVector;
	FVector EndLocation = FVector::ZeroVector;

	/** Flying speed of the trail */
	float FlySpeed = 1.0f;

	/** Distance flown so far */
	float Travelled = 0.0f;

	/** True once the trail has spent a frame at the muzzle and started flying */
	bool bStarted = false;

	/** True once the trail has reached the end and is fading */
	bool bArrived = false;
};
