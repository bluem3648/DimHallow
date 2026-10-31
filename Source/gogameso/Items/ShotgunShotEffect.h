#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShotgunShotEffect.generated.h"

/** Short-lived local geometry for server-confirmed hitscan trails, including packaged builds. */
UCLASS(NotBlueprintable, Transient)
class AShotgunShotEffect : public AActor
{
	GENERATED_BODY()
public:
	/** Creates non-colliding emissive trail instances. */
	AShotgunShotEffect();
	/** Draws each pellet only as far as its authoritative impact point. */
	void Initialize(const FVector& Start, const TArray<FVector_NetQuantize>& Ends, float Width, float Lifetime);
private:
	/** One instanced mesh batches the pellets of this shot. */
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Trails;
};
