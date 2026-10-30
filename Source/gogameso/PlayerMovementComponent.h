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
};
