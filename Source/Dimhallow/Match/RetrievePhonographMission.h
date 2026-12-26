#pragma once

#include "CoreMinimal.h"
#include "Match/SubMission.h"
#include "RetrievePhonographMission.generated.h"

/**
 *  Commission "Bring back the phonograph": taking it marks the sound seekers' nest (ASoundSeekerNestActor) on the field map. The phonograph
 *  (APhonographItem) plays in the middle of it and keeps the spiders calm; it is done when the phonograph goes down the shelter's lift.
 *  Only offered on maps with a nest
 */
UCLASS()
class DIMHALLOW_API URetrievePhonographMission : public USubMission
{
	GENERATED_BODY()

public:

	/** Constructor */
	URetrievePhonographMission();

	/** Not offered on a map without a nest, or once its phonograph is gone */
	virtual bool PrepareOffer() override;

	/** Marks the nest on the map */
	virtual void Begin() override;

	/** Takes the nest off the map again */
	virtual void End() override;

	/** Counts a phonograph sent down a lift */
	virtual void OnEvent(FName Event, AActor* Source, int32 Amount) override;
};
