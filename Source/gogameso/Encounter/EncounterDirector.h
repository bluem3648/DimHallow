#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EncounterZoneGraph.h"
#include "EncounterDirector.generated.h"

class AMonsterBase;
class AgogamesoCharacter;
class ACameraActor;

/**
 *  What the director tracks for one monster as it roams the zone graph.
 *  The anchor is the point wandering is centred on: pushing it from zone to zone is the whole
 *  of "travel", so monsters never switch into a movement state that players could read
 */
USTRUCT()
struct FEncounterMonsterState
{
	GENERATED_BODY()

	/** The monster this is about */
	TWeakObjectPtr<AMonsterBase> Monster;

	/** Zone the monster belongs to right now */
	int32 ZoneIndex = INDEX_NONE;

	/** Zone the anchor is drifting toward, or INDEX_NONE while staying put */
	int32 TravelZone = INDEX_NONE;

	/** Zone the monster came from, avoided when picking the next one */
	int32 PreviousZone = INDEX_NONE;

	/** Point the monster wanders around */
	FVector Anchor = FVector::ZeroVector;

	/** World time when staying put ends and the monster picks a new zone */
	float DwellEndTime = 0.0f;

	/** True while the director is pushing this monster's anchor */
	bool bAnchored = false;
};

/**
 *  What the director tracks for one player (or test dummy)
 */
USTRUCT()
struct FEncounterPlayerState
{
	GENERATED_BODY()

	/** The character this is about */
	TWeakObjectPtr<AgogamesoCharacter> Player;

	/** World time of the last encounter. Negative until the first one */
	float LastEncounterTime = -1.0f;

	/** Encounters so far this round */
	int32 EncounterCount = 0;

	/** How long each monster has been in view, kept per monster so looking through trees still adds up */
	TMap<TWeakObjectPtr<AMonsterBase>, float> Exposure;

	/** Monsters counted as encountered recently, so one sighting is not counted twice */
	TMap<TWeakObjectPtr<AMonsterBase>, float> LastSeenTime;
};

/**
 *  Server side harness for the encounter system (see Docs/MonsterEncounter.md).
 *
 *  Three jobs, kept apart on purpose:
 *   - holds the zone graph and walks monsters along it by pushing their wander anchor
 *   - decides whether a player has SEEN a monster, which is what counts as an encounter
 *   - draws the whole thing from above as squares so the rhythm can be watched and explained
 *
 *  Steering (bending the next zone choice toward players) is not in yet: zones are picked evenly.
 *  Spawn it with the TestEncounter console command or place one in a test level
 */
UCLASS()
class GOGAMESO_API AEncounterDirector : public AActor
{
	GENERATED_BODY()

public:
	AEncounterDirector();

	/** Builds the zone graph and starts tracking. Safe to call again to rebuild */
	UFUNCTION(BlueprintCallable, Category="Encounter")
	void StartHarness();

	/** Spawns Count dummies spread over the zones, replacing any the director spawned before */
	UFUNCTION(BlueprintCallable, Category="Encounter")
	void SpawnDummies(int32 Count);

	/** Removes the dummies the director spawned */
	UFUNCTION(BlueprintCallable, Category="Encounter")
	void ClearDummies();

	/** Turns the orthographic view from above on or off for the local player. Width is the span in metres */
	UFUNCTION(BlueprintCallable, Category="Encounter")
	void SetTopDownView(bool bEnable, float WidthMetres = 1000.0f);

	/** The zone graph, for other systems and tests to read */
	const FEncounterZoneGraph& GetZones() const { return Zones; }

protected:
	// ---------------------------------------------------------------- zones

	/** Columns of test zones. The real map will take zones from the generated layout instead */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Zones", meta = (ClampMin = 1))
	int32 GridColumns = 5;

	/** Rows of test zones */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Zones", meta = (ClampMin = 1))
	int32 GridRows = 5;

	/** Side of one zone. Kept at the size of a place players name out loud, not a small cell */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Zones", meta = (ClampMin = 100, Units = "cm"))
	float ZoneSize = 18000.0f;

	// ---------------------------------------------------------------- roaming

	/** Shortest and longest a monster stays in a zone before moving on */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Roaming", meta = (ClampMin = 0, Units = "s"))
	FVector2D DwellTime = FVector2D(20.0f, 60.0f);

	/** How fast the anchor crosses a zone. Kept at or below the walk animation's limit so travel never looks sped up */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Roaming", meta = (ClampMin = 1, Units = "cm/s"))
	float TravelSpeed = 250.0f;

	/** The anchor counts as arrived this close to the zone centre */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Roaming", meta = (ClampMin = 1, Units = "cm"))
	float ArriveDistance = 600.0f;

	/** The anchor is kept on the navigation mesh within this reach, so monsters never chase a point they cannot stand on */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Roaming", meta = (ClampMin = 0, Units = "cm"))
	float AnchorProjectReach = 3000.0f;

	// ---------------------------------------------------------------- encounters

	/** A monster further than this is never seen, whatever the light */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Sighting", meta = (ClampMin = 0, Units = "cm"))
	float SightRange = 6000.0f;

	/** Half the angle of the player's view used for sighting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Sighting", meta = (ClampMin = 1, ClampMax = 90, Units = "deg"))
	float SightHalfAngle = 50.0f;

	/** Time in view that makes an encounter. Short, because walking past one counts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Sighting", meta = (ClampMin = 0, Units = "s"))
	float ExposureTime = 0.4f;

	/** How fast time in view drains once the monster is out of sight again */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Sighting", meta = (ClampMin = 0))
	float ExposureForgetRate = 0.5f;

	/** Require the monster to be lit (or glowing while hunting) to be seen. The dark forest makes this the deciding condition */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Sighting")
	bool bRequireLight = true;

	/** The same monster is not counted again within this time */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Sighting", meta = (ClampMin = 0, Units = "s"))
	float SameMonsterCooldown = 20.0f;

	// ---------------------------------------------------------------- dummies

	/** Character used for test dummies. Falls back to the game mode's default pawn when empty */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Dummies")
	TSubclassOf<AgogamesoCharacter> DummyClass;

	/** Dummies spawned when the harness starts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Dummies", meta = (ClampMin = 0))
	int32 StartingDummies = 2;

	// ---------------------------------------------------------------- debug view

	/** Draw the zones, the squares and the numbers */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Debug")
	bool bShowDebug = true;

	/** Draw zone names and the per player numbers */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Debug")
	bool bShowLabels = true;

	/** Side of the squares standing for monsters and players */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Debug", meta = (ClampMin = 10, Units = "cm"))
	float SquareSize = 500.0f;

	/** Width of the zone borders. They are drawn as thin solid strips because plain debug lines are too fine to read from above */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Debug", meta = (ClampMin = 1, Units = "cm"))
	float GridLineWidth = 120.0f;

	/** Switch the local player to the view from above as soon as the round starts. For test levels */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Debug")
	bool bTopDownOnStart = false;

	/** Span the view from above covers when it turns itself on */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Debug", meta = (ClampMin = 10, Units = "m"))
	float TopDownWidthMetres = 1000.0f;

	/** How high above the ground the debug drawing sits */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Debug", meta = (ClampMin = 0, Units = "cm"))
	float DrawHeight = 150.0f;

	/** How often the director thinks. Drawing still happens every frame */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Debug", meta = (ClampMin = 0.01, Units = "s"))
	float UpdateInterval = 0.1f;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;

private:
	/** The zone graph this round */
	FEncounterZoneGraph Zones;

	/** Monsters the director knows about */
	TArray<FEncounterMonsterState> MonsterStates;

	/** Players and dummies the director knows about */
	TArray<FEncounterPlayerState> PlayerStates;

	/** Dummies this director spawned, removed with it */
	TArray<TWeakObjectPtr<AgogamesoCharacter>> Dummies;

	/** Camera used by the view from above */
	TWeakObjectPtr<ACameraActor> TopDownCamera;

	/** Time left over since the last think */
	float UpdateAccumulator = 0.0f;

	/** True once the view from above has been turned on for the local player */
	bool bTopDownApplied = false;

	/** Picks up monsters and characters that appeared, drops the ones that went away */
	void RefreshTracking();

	/** Walks every monster along the graph by pushing its anchor */
	void UpdateRoaming(float DeltaTime);

	/** Moves one monster on to its next zone */
	void PickNextZone(FEncounterMonsterState& State);

	/** Counts time in view and records encounters */
	void UpdateEncounters(float DeltaTime);

	/** Sends idle dummies off to a new spot, so they cross the map the way players do */
	void UpdateDummies();

	/** True if this player can see the monster right now: range, view, line of sight and light */
	bool CanSeeMonster(const AgogamesoCharacter* Player, const AMonsterBase* Monster) const;

	/** Draws the zones, the squares and the numbers */
	void DrawDebugView() const;

	/** The state for this monster, added if new */
	FEncounterMonsterState& FindOrAddMonster(AMonsterBase* Monster);

	/** The state for this character, added if new */
	FEncounterPlayerState& FindOrAddPlayer(AgogamesoCharacter* Player);
};
