#pragma once

#include "CoreMinimal.h"
#include "Match/SubMission.h"
#include "RitualMission.generated.h"

/**
 *  Commission "Perform the ritual": taking it sends an offering (a bound deer carcass, AOfferingItem) up the shelter's start lift and
 *  marks the ritual altar on the field map. The team carries it to the altar module, lays it on the altar (ARitualAltarActor) and holds
 *  E there until the ritual is done, while the candles and the chant draw monsters in. Only offered on maps with a ritual altar
 */
UCLASS()
class DIMHALLOW_API URitualMission : public USubMission
{
	GENERATED_BODY()

public:

	/** Constructor */
	URitualMission();

	/** Not offered on a map without a ritual altar, or when every altar already had its ritual */
	virtual bool PrepareOffer() override;

	/** Sends the offering up the start lift and marks the altar on the map */
	virtual void Begin() override;

	/** Takes the altar off the map again */
	virtual void End() override;

	/** Counts a finished ritual */
	virtual void OnEvent(FName Event, AActor* Source, int32 Amount) override;
};
