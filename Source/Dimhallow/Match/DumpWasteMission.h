#pragma once

#include "CoreMinimal.h"
#include "Match/SubMission.h"
#include "DumpWasteMission.generated.h"

/**
 *  Commission "Bury the waste": taking it sends small sacks and heavy drums of waste up the shelter's start lift, and marks the
 *  landfill on the field map. The team carries them to the landfill module and drops them into its hollow (ALandfillPitActor).
 *  Only offered on maps with a landfill. Difficulty is set by how many of each kind it asks for; the reward follows from that.
 *  Subclasses below are the easy, normal and hard versions listed under Project Settings > Game > Shop > Sub Missions
 */
UCLASS(Abstract)
class DIMHALLOW_API UDumpWasteMission : public USubMission
{
	GENERATED_BODY()

public:

	/** Constructor */
	UDumpWasteMission();

	/** Works out Target, Reward and the texts from the counts. Not offered on a map without a landfill pit */
	virtual bool PrepareOffer() override;

	/** Sends the waste up the start lift and marks the landfill on the map */
	virtual void Begin() override;

	/** Takes the landfill off the map again */
	virtual void End() override;

	/** Counts each buried sack or drum, up to the number asked for of each kind */
	virtual void OnEvent(FName Event, AActor* Source, int32 Amount) override;

	/** Small sacks of waste to bury */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Sub Mission|Waste", meta = (ClampMin = 0))
	int32 SmallCount = 3;

	/** Heavy drums of waste to bury */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Sub Mission|Waste", meta = (ClampMin = 0))
	int32 HeavyCount = 0;

	/** Money paid for each small sack */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Sub Mission|Waste", meta = (ClampMin = 0))
	int32 SmallReward = 50;

	/** Money paid for each heavy drum */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Sub Mission|Waste", meta = (ClampMin = 0))
	int32 HeavyReward = 150;

	/** Money added on top for the whole job */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Sub Mission|Waste", meta = (ClampMin = 0))
	int32 BonusReward = 50;

	/** Word for the difficulty shown in the title, such as "쉬움" */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Sub Mission|Waste")
	FString DifficultyName;

	/** Returns how many small sacks have been buried for this commission */
	int32 GetSmallBuried() const { return SmallBuried; }

	/** Returns how many heavy drums have been buried for this commission */
	int32 GetHeavyBuried() const { return HeavyBuried; }

private:

	/** Small sacks buried so far */
	int32 SmallBuried = 0;

	/** Heavy drums buried so far */
	int32 HeavyBuried = 0;
};

/** Easy: three small sacks */
UCLASS()
class DIMHALLOW_API UDumpWasteEasyMission : public UDumpWasteMission
{
	GENERATED_BODY()

public:

	/** Constructor */
	UDumpWasteEasyMission();
};

/** Normal: two small sacks and one heavy drum */
UCLASS()
class DIMHALLOW_API UDumpWasteNormalMission : public UDumpWasteMission
{
	GENERATED_BODY()

public:

	/** Constructor */
	UDumpWasteNormalMission();
};

/** Hard: two small sacks and three heavy drums */
UCLASS()
class DIMHALLOW_API UDumpWasteHardMission : public UDumpWasteMission
{
	GENERATED_BODY()

public:

	/** Constructor */
	UDumpWasteHardMission();
};
