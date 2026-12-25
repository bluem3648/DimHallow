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
	/** Monster remains went down the sell lift. Amount: 1 */
	extern DIMHALLOW_API const FName CorpseSold;
	/** A monster was killed. Source: the monster */
	extern DIMHALLOW_API const FName MonsterKilled;
	/** A generator was repaired. Source: the generator */
	extern DIMHALLOW_API const FName GeneratorRepaired;
	/** Waste was buried in a landfill pit. Source: the waste item (AWasteItem), just before it is destroyed */
	extern DIMHALLOW_API const FName WasteDumped;
	/** A ritual was finished at an altar. Source: the altar (ARitualAltarActor) */
	extern DIMHALLOW_API const FName RitualDone;
	/** A phonograph went down a sell lift. Source: the phonograph (APhonographItem), just before it is destroyed */
	extern DIMHALLOW_API const FName PhonographSent;
}

/** Where one commission of the round stands */
UENUM(BlueprintType)
enum class ESubMissionState : uint8
{
	/** On the commission terminal's list, not taken yet */
	Offered,
	/** Taken: the only one that counts what happens */
	Active,
	/** Completed and paid */
	Done,
	/** Taken and given up. Cannot be taken again this round */
	Abandoned
};

/** What every machine knows about one commission (sub-mission) of the round, for the terminal and the quota monitor */
USTRUCT(BlueprintType)
struct FSubMissionStatus
{
	GENERATED_BODY()

	/** Text shown on the terminal and the monitor */
	UPROPERTY(BlueprintReadOnly, Category="Sub Mission")
	FString Title;

	/** What to do and what taking it brings, shown on the terminal */
	UPROPERTY(BlueprintReadOnly, Category="Sub Mission")
	FString Description;

	/** How far along it is */
	UPROPERTY(BlueprintReadOnly, Category="Sub Mission")
	int32 Progress = 0;

	/** Progress needed to complete it */
	UPROPERTY(BlueprintReadOnly, Category="Sub Mission")
	int32 Target = 1;

	/** Money it pays towards the quota when completed */
	UPROPERTY(BlueprintReadOnly, Category="Sub Mission")
	int32 Reward = 0;

	/** Offered, taken, done or given up */
	UPROPERTY(BlueprintReadOnly, Category="Sub Mission")
	ESubMissionState State = ESubMissionState::Offered;

	/** Returns true once completed and paid */
	bool IsDone() const { return State == ESubMissionState::Done; }
};

/**
 *  One commission of a round. Each round offers a few at random on the shelter's commission terminal; the team takes one at a time
 *  and completing it pays Reward into the room money at once, like a sale (it counts towards the quota too).
 *  To add a mission: make a subclass that sets Title, Description, Target and Reward and calls AddProgress when its condition happens
 *  (from OnEvent, TickMission or anything set up in Begin), then add the class to the list under Project Settings > Game > Shop > Sub Missions.
 *  Missions only run on the server
 */
UCLASS(Abstract, Blueprintable)
class DIMHALLOW_API USubMission : public UObject
{
	GENERATED_BODY()

public:

	/** Text shown on the terminal and the quota monitor, for example "Sell 3 valuables" */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Sub Mission")
	FString Title;

	/** What to do and what taking it brings, shown on the terminal */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Sub Mission")
	FString Description;

	/** Progress needed to complete it */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Sub Mission", meta = (ClampMin = 1))
	int32 Target = 1;

	/** Money it pays into the room (and towards the quota) when completed */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Sub Mission", meta = (ClampMin = 0))
	int32 Reward = 50;

	/** Server: reports Event to the round's commission in progress */
	static void Notify(const UObject* WorldContext, FName Event, AActor* Source = nullptr, int32 Amount = 1);

	/** Server: called when the round puts it on the terminal's list, after Round and Index are set. Fills in Target and texts that depend on the map. Returns false if it makes no sense on this map, and then it is not offered */
	virtual bool PrepareOffer() { return true; }

	/** Server: called once when the team takes it */
	virtual void Begin() {}

	/** Server: called once when the team gives it up */
	virtual void End() {}

	/** Server: something happened in the round. See SubMissionEvents */
	virtual void OnEvent(FName Event, AActor* Source, int32 Amount) {}

	/** Server: called every round update (a few times a second) while the mission is taken and not done */
	virtual void TickMission(float DeltaSeconds) {}

	/** Server: moves the mission along. Completing it pays the reward once */
	void AddProgress(int32 Amount = 1);

	/** Returns the round the mission belongs to */
	ARoundState* GetRound() const { return Round; }

	/** Returns true once completed */
	bool IsDone() const { return State == ESubMissionState::Done; }

	/** Returns true while taken and not done */
	bool IsActive() const { return State == ESubMissionState::Active; }

	/** Returns where it stands */
	ESubMissionState GetState() const { return State; }

	/** Server: the team takes it. Calls Begin. Use ARoundState::AcceptSubMission */
	void Accept();

	/** Server: the team gives it up. Calls End. Use ARoundState::AbandonSubMission */
	void Abandon();

	/** Returns the progress */
	int32 GetProgress() const { return Progress; }

	/** Set by the round when the mission is offered */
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

	/** Offered, taken, done or given up */
	ESubMissionState State = ESubMissionState::Offered;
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
