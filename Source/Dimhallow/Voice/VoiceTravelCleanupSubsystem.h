#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VoiceTravelCleanupSubsystem.generated.h"

/**
 *  Removes the engine's voice playback components from a world before the world goes away.
 *  The engine plays each remote player's voice through a component registered to the world it was first heard in,
 *  and only releases it after the next map has loaded. Seamless travel destroys the old world first,
 *  which leaves the component registered to a deleted scene and crashes the game a few seconds later.
 *  The engine makes a new component in the current world the next time the player talks
 */
UCLASS()
class DIMHALLOW_API UVoiceTravelCleanupSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	/** Starts listening for worlds being cleaned up */
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Stops listening for worlds being cleaned up */
	virtual void Deinitialize() override;

private:

	/** Destroys the voice playback components registered to the world being cleaned up */
	void HandleWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources);

	/** Handle for the world cleanup delegate */
	FDelegateHandle CleanupHandle;
};
