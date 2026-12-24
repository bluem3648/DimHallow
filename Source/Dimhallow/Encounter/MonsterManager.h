#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DeveloperSettings.h"
#include "MonsterManager.generated.h"

class AMonsterBase;

/**
 *  Every number that decides how monsters arrive and leave, in one asset (see Docs/MonsterEncounter.md).
 *
 *  The map generator reads the start of round part and the encounter director reads the rest. Both
 *  read it while the round runs, so editing the asset during play in the editor takes effect on the
 *  next cycle. Which asset is used is set in Project Settings > Game > Monster Manager
 */
UCLASS(BlueprintType)
class DIMHALLOW_API UMonsterManager : public UDataAsset
{
	GENERATED_BODY()

public:
	/** The asset Project Settings points at, or the class defaults when there is none. Never null */
	static UMonsterManager* Get();

	// ---------------------------------------------------------------- start of round

	/** Put monsters on the map when the round starts. Off starts empty and lets the ring build the population */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Start")
	bool bSpawnInitialMonsters = true;

	/** Monsters put on the map when the round starts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Start", meta = (ClampMin = 0, EditCondition = "bSpawnInitialMonsters"))
	int32 InitialMonsterCount = 25;

	/** Run the encounter director, which places monsters around players and removes far ones during the round */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Start")
	bool bEncounterDirector = true;

	// ---------------------------------------------------------------- grouping

	/** Players this close to each other count as being in the same place and share one ring */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Grouping", meta = (ClampMin = 0, Units = "cm"))
	float GroupDistance = 3500.0f;

	// ---------------------------------------------------------------- sighting

	/** A monster further than this is never seen, whatever the light. The flashlight only reaches 18 m */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Sighting", meta = (ClampMin = 0, Units = "cm"))
	float SightRange = 2000.0f;

	/** Half the angle of the player's view used for sighting */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Sighting", meta = (ClampMin = 1, ClampMax = 90, Units = "deg"))
	float SightHalfAngle = 50.0f;

	/** Time in view that makes an encounter. Short, because walking past one counts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Sighting", meta = (ClampMin = 0, Units = "s"))
	float ExposureTime = 0.4f;

	/** How fast time in view drains once the monster is out of sight again */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Sighting", meta = (ClampMin = 0))
	float ExposureForgetRate = 0.5f;

	/** Require the monster to be lit (or glowing while hunting) to be seen. The dark forest makes this the deciding condition */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Sighting")
	bool bRequireLight = true;

	/** The same monster is not counted again within this time */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Sighting", meta = (ClampMin = 0, Units = "s"))
	float SameMonsterCooldown = 20.0f;

	// ---------------------------------------------------------------- when to send one

	/** A group that has gone this long without meeting anything may be sent a monster */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Pacing", meta = (ClampMin = 0, Units = "s"))
	float DroughtTime = 120.0f;

	/** The crowding a group puts up with reaches its maximum at this drought */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Pacing", meta = (ClampMin = 0, Units = "s"))
	float DroughtFullTime = 300.0f;

	/** Monsters this close to a group count as supply that could still deliver the encounter.
	 *  Keep it above the far edge of SpawnRange, or a monster just placed is not counted and the ring places another every cycle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Pacing", meta = (ClampMin = 0, Units = "cm"))
	float DensityRange = 5500.0f;

	/** How many nearby monsters a group tolerates, at DroughtTime and at DroughtFullTime.
	 *  A ramp rather than a limit: without it a group with monsters around it that it keeps
	 *  missing would be cut off from new ones for good */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Pacing", meta = (ClampMin = 0))
	FVector2D DensityAllowance = FVector2D(1.0f, 3.0f);

	// ---------------------------------------------------------------- the ring

	/** Whether the ring places monsters at all */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Ring")
	bool bSpawning = true;

	/** Nearest and furthest the ring places a monster. Above the 30 m senses, within a short walk */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Ring", meta = (ClampMin = 0, Units = "cm"))
	FVector2D SpawnRange = FVector2D(4000.0f, 5000.0f);

	/** No monster is ever placed closer than this to anybody, group or not. Must stay above the flashlight's reach */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Ring", meta = (ClampMin = 0, Units = "cm"))
	float MinPlayerDistance = 3000.0f;

	/** Points tried on the ring before giving up for this cycle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Ring", meta = (ClampMin = 1))
	int32 SpawnTries = 24;

	/** How far up the sky has to be clear above a spawn point. This is what keeps monsters out of
	 *  module interiors and off roofs; too high and the forest canopy rejects everything */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Ring", meta = (ClampMin = 0, Units = "cm"))
	float SkyCheckHeight = 2000.0f;

	/** Place monsters on the landscape only, never on a building or a prop */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Ring")
	bool bLandscapeOnly = true;

	/** How far the body is pushed in eight directions to check it is not wedged between trees */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Ring", meta = (ClampMin = 0, Units = "cm"))
	float SpawnClearance = 200.0f;

	/** Spawn only in the arc the group is walking into. Off by default: a miss is not wasted, it
	 *  stays on the map and becomes the danger behind them when they come back this way */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Ring")
	bool bForwardArc = false;

	/** Half the arc used when bForwardArc is on */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Ring", meta = (ClampMin = 5, ClampMax = 180, Units = "deg", EditCondition = "bForwardArc"))
	float ForwardArcHalfAngle = 90.0f;

	/** Kinds the ring picks from. Empty takes the map generator's list */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Ring")
	TArray<TSubclassOf<AMonsterBase>> MonsterClasses;

	// ---------------------------------------------------------------- population

	/** How many monsters the map holds at once. Not scaled by how many players there are */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Population", meta = (ClampMin = 0))
	int32 MonsterCap = 50;

	/** Nothing closer than this to a player is ever removed, even if it is the furthest one there is */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Population", meta = (ClampMin = 0, Units = "cm"))
	float RemoveMinDistance = 9000.0f;

	/** How long a monster somebody met stays protected from being removed. This is how long
	 *  "something was over there" keeps being true */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Population", meta = (ClampMin = 0, Units = "s"))
	FVector2D LingerTime = FVector2D(90.0f, 180.0f);

	// ---------------------------------------------------------------- cost

	/** Stop building navmesh around roaming monsters nobody is near. Every monster is a navigation
	 *  invoker, so with the cap raised most of the navmesh being built is around monsters nobody can see */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Cost")
	bool bSleepDistantNavigation = true;

	/** A roaming monster further than this from every player stops building navmesh, and so stands
	 *  still where it is. Busy monsters always keep theirs */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Cost", meta = (ClampMin = 0, Units = "cm", EditCondition = "bSleepDistantNavigation"))
	float NavSleepDistance = 10000.0f;

	/** A sleeping monster starts building navmesh again once a player is this close. Kept below
	 *  NavSleepDistance so a player at the edge does not flip it every cycle, and well above the 30 m
	 *  senses so the tiles are built before the monster could notice anybody */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Spawn|Cost", meta = (ClampMin = 0, Units = "cm", EditCondition = "bSleepDistantNavigation"))
	float NavWakeDistance = 8000.0f;
};

/** Which monster manager asset the game uses. Project Settings > Game > Monster Manager */
UCLASS(Config=Game, DefaultConfig, meta = (DisplayName="Monster Manager"))
class DIMHALLOW_API UMonsterManagerSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** The asset holding the spawn numbers. Its folder is always cooked, so a packaged game finds it too */
	UPROPERTY(Config, EditAnywhere, Category="Monster Manager")
	TSoftObjectPtr<UMonsterManager> Manager;
};
