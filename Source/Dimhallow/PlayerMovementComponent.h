#pragma once
#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "PlayerMovementComponent.generated.h"

/** Applies life-state limits during both server simulation and client movement prediction. */
UCLASS()
class UPlayerMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()
public:
	/** Downed movement cannot be accelerated by sprint speed updates. */
	virtual float GetMaxSpeed() const override;
	/** Bumping into the shopping cart only nudges it, instead of the engine's strong shove. */
	virtual void ApplyImpactPhysicsForces(const FHitResult& Impact, const FVector& ImpactAcceleration, const FVector& ImpactVelocity) override;
	/** The engine shoves loose items away from the body whatever they weigh. Items only take the kick set in AItemBase */
	virtual void ApplyRepulsionForce(float DeltaSeconds) override;
protected:
	/** Same as ApplyRepulsionForce, for the push given on first touch. */
	virtual void CapsuleTouched(UPrimitiveComponent* OverlappedComp, AActor* Other, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult) override;
};
