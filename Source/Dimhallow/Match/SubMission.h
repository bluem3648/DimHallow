#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "SubMission.generated.h"

class ARoundState;

/** Things that happen in a round which sub-missions can count. Game code reports them with USubMission::Notify */
namespace SubMissionEvents
{
	/** A valuable went down the sell lift. Amount: 1 */
	extern DIMHALLOW_API const FName ItemSold;
	/** Monster bodies went down the corpse lift. Amount: number of bodies */
	extern DIMHALLOW_API const FName CorpseSold;
	/** A monster was killed. Source: the monster */
	extern DIMHALLOW_API const FName MonsterKilled;
	/** A generator was repaired. Source: the generator */
	extern DIMHALLOW_API const FName GeneratorRepaired;
}

/** What every machine knows about one sub-mission of the round, for the quota monitor */
USTRUCT(BlueprintType)
struct FSubMissionStatus
{
	GENERATED_BODY()

	/** Text shown on the monitor */
	UPROPERTY(BlueprintReadOnly, Category="Sub Mission")
	FString Title;

	/** How far along it is */
	UPROPERTY(BlueprintReadOnly, Category="Sub Mission")
	int32 Progress = 0;

	/** Progress needed to complete it */
	UPROPERTY(BlueprintReadOnly, Category="Sub Mission")
	int32 Target = 1;

	/** Money it pays towards the quota when completed */
	UPROPERTY(BlueprintReadOnly, Category="Sub Mission")
	int32 Reward = 0;

	/** If true, it is completed and paid */
	UPROPERTY(BlueprintReadOnly, Category="Sub Mission")
	bool bDone = false;
};

/**
 *  One optional task of a round. Completing it pays Reward towards the quota, like a sale (the part past the quota goes to the room money).
 *  To add a mission: make a subclass that sets Title, Target and Reward and calls AddProgress when its condition happens
 *  (from OnEvent, TickMission or anything set up in Begin), then add the class to the list under Project Settings > Game > Shop > Sub Missions.
 *  Missions only run on the server
 */
UCLASS(Abstract, Blueprintable)
class DIMHALLOW_API USubMission : public UObject
{
	GENERATED_BODY()

public:

	/** Text shown on the quota monitor, for example "Sell 3 valuables" */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Sub Mission")
	FString Title;

	/** Progress needed to complete it */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Sub Mission", meta = (ClampMin = 1))
	int32 Target = 1;

	/** Money it pays towards the quota when completed */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Sub Mission", meta = (ClampMin = 0))
	int32 Reward = 50;

	/** Server: reports Event to every running sub-mission of the round */
	static void Notify(const UObject* WorldContext, FName Event, AActor* Source = nullptr, int32 Amount = 1);

	/** Server: called once when the round starts, after Round and Index are set */
	virtual void Begin() {}

	/** Server: something happened in the round. See SubMissionEvents */
	virtual void OnEvent(FName Event, AActor* Source, int32 Amount) {}

	/** Server: called every round update (a few times a second) while the mission isn't done */
	virtual void TickMission(float DeltaSeconds) {}

	/** Server: moves the mission along. Completing it pays the reward once */
	void AddProgress(int32 Amount = 1);

	/** Returns the round the mission belongs to */
	ARoundState* GetRound() const { return Round; }

	/** Returns true once completed */
	bool IsDone() const { return bDone; }

	/** Returns the progress */
	int32 GetProgress() const { return Progress; }

	/** Set by the round when the mission is picked */
	void Setup(ARoundState* InRound, int32 InIndex) { Round = InRound; Index = InIndex; }

	/** Returns what the monitors show */
	FSubMissionStatus MakeStatus() const;

	virtual UWorld* GetWorld() const override;

private:

	/** Round the mission belongs to */
	UPROPERTY(Transient)
	TObjectPtr<ARoundState> Round;

	/** Place in the round's list */
	int32 Index = INDEX_NONE;

	/** Progress so far */
	int32 Progress = 0;

	/** If true, completed and paid */
	bool bDone = false;
};

/** Temporary mission for testing the system: sell a number of valuables down the sell lift */
UCLASS()
class DIMHALLOW_API USellValuablesMission : public USubMission
{
	GENERATED_BODY()

public:

	/** Constructor */
	USellValuablesMission();

	virtual void OnEvent(FName Event, AActor* Source, int32 Amount) override;
};
