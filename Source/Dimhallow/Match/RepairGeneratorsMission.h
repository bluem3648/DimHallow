#pragma once

#include "CoreMinimal.h"
#include "Match/SubMission.h"
#include "RepairGeneratorsMission.generated.h"

/**
 *  Commission "Run the generators": power every generator on the map. Taking it marks the generators on the field map
 *  and sends the batteries they still need up the shelter's start lift. Generators are no longer needed to escape
 */
UCLASS()
class DIMHALLOW_API URepairGeneratorsMission : public USubMission
{
	GENERATED_BODY()

public:

	/** Constructor */
	URepairGeneratorsMission();

	/** Sets Target to the number of generators on the map. Not offered on a map without generators */
	virtual bool PrepareOffer() override;

	/** Counts the generators already running, marks them on the map and orders the missing batteries */
	virtual void Begin() override;

	/** Takes the generators off the map again */
	virtual void End() override;

	/** Counts each generator that comes on */
	virtual void OnEvent(FName Event, AActor* Source, int32 Amount) override;

	/** Batteries sent up per generator that still lacks one. 1 brings exactly what is needed */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Sub Mission", meta = (ClampMin = 0))
	int32 BatteriesPerGenerator = 1;

	/** Extra batteries sent up on top of the needed ones, in case one is lost */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Sub Mission", meta = (ClampMin = 0))
	int32 SpareBatteries = 0;

private:

	/** Generators already counted, so one that reports again is not counted twice */
	TSet<TWeakObjectPtr<AActor>> Counted;
};
