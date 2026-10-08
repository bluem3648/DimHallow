#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LightSourceSubsystem.generated.h"

class ULightSourceComponent;

/**
 *  Keeps track of every light source monsters can perceive in the world
 */
UCLASS()
class GOGAMESO_API ULightSourceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

	/** Light sources currently in play */
	TArray<TWeakObjectPtr<ULightSourceComponent>> LightSources;

public:

	/** Adds a light source to the registry */
	void RegisterLightSource(ULightSourceComponent* LightSource);

	/** Removes a light source from the registry */
	void UnregisterLightSource(ULightSourceComponent* LightSource);

	/** Returns the registered light sources */
	const TArray<TWeakObjectPtr<ULightSourceComponent>>& GetLightSources() const { return LightSources; }

	/** Returns the closest light source currently shining on the actor, or null if it's in the dark */
	ULightSourceComponent* FindLightShiningOn(const AActor* Actor) const;

	/** Returns true if any light source is shining on the point */
	bool IsPointLit(const FVector& Point, const AActor* IgnoreActor = nullptr) const;
};
