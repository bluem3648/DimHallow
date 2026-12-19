#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NavScoutActor.generated.h"

class UNavigationInvokerComponent;

/**
 *  Invisible point that only makes the navigation build around itself. A monster running fast with someone on its
 *  shoulder pushes one ahead of itself, so the way ahead is built before it gets there. Server only
 */
UCLASS(NotBlueprintable)
class DIMHALLOW_API ANavScoutActor : public AActor
{
	GENERATED_BODY()

public:

	/** Sets up the invoker */
	ANavScoutActor();

protected:

	/** Builds the navigation around this point */
	UPROPERTY(VisibleAnywhere, Category="Navigation")
	TObjectPtr<UNavigationInvokerComponent> Invoker;
};
