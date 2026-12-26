#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EncounterZoneGraph.h"
#include "EncounterDirector.generated.h"

class AMonsterBase;
class ADimhallowCharacter;
class ACameraActor;
class UMonsterManager;

/**
 *  What the director remembers about one monster.
 *
 *  The anchor is set once, when the monster arrives, and is never moved again: that is what makes
 *  "there was a spider by the church" stay true (Docs/MonsterEncounter.md section 10)
 */
USTRUCT()
struct FEncounterMonsterState
{
	GENERATED_BODY()

	/** The monster this is about */
	TWeakObjectPtr<AMonsterBase> Monster;

	/** Point its wandering is centred on */
	FVector Anchor = FVector::ZeroVector;

	/** World time it was put on the map */
	float ArrivedTime = 0.0f;

	/** World time residency ends. Until then it is never the one removed to make room */
	float LingerUntil = -1.0f;

	/** True once somebody has seen it and the residency window still has to start */
	bool bLingerPending = false;

	/** True if the ring put it there, false if it was already on the map when the round began */
	bool bFromRing = false;
};

/**
 *  What the director remembers about one player (or test dummy)
 */
USTRUCT()
struct FEncounterPlayerState
{
	GENERATED_BODY()

	/** The character this is about */
	TWeakObjectPtr<ADimhallowCharacter> Player;

	/** World time of the last encounter anyone in their group had. Negative until the first one */
	float LastEncounterTime = -1.0f;

	/** Encounters so far this round */
	int32 EncounterCount = 0;

	/** Longest stretch this round with nothing met, for the end of round report */
	float LongestGap = 0.0f;

	/** How long each monster has been in view, kept per monster so looking through trees still adds up */
	TMap<TWeakObjectPtr<AMonsterBase>, float> Exposure;

	/** Monsters counted as encountered recently, so one sighting is not counted twice */
	TMap<TWeakObjectPtr<AMonsterBase>, float> LastSeenTime;

	/** Smoothed direction they have been travelling in, for the forward arc toggle */
	FVector Heading = FVector::ZeroVector;

	/** Where they were at the previous think, for working out the heading */
	FVector LastLocation = FVector::ZeroVector;

	/** False until LastLocation means anything */
	bool bHasLastLocation = false;

	/** Group they belong to this cycle, or INDEX_NONE */
	int32 GroupIndex = INDEX_NONE;
};

/**
 *  A cluster of players standing close enough to share one ring. Rebuilt every operate cycle,
 *  so merging and splitting needs no state of its own
 */
struct FEncounterGroup
{
	/** Indices into PlayerStates */
	TArray<int32> Members;

	/** Where the ring is centred */
	FVector Centre = FVector::ZeroVector;

	/** Average travel direction of the members, for the forward arc toggle */
	FVector Heading = FVector::ZeroVector;

	/** Seconds since the most recent encounter any member had */
	float Drought = 0.0f;

	/** Monsters within DensityRange of the centre, whatever they are doing */
	int32 Nearby = 0;
};

/**
 *  Server side population manager for monsters (see Docs/MonsterEncounter.md).
 *
 *  It does two things and nothing else: it puts a monster on the ring around a player group when
 *  they have gone too long without meeting anything, and it removes the furthest monster to make
 *  room. Between those two it never moves a monster: closing the last distance is the player's
 *  own walking, which is what keeps avoidance working
 */
UCLASS()
class DIMHALLOW_API AEncounterDirector : public AActor
{
	GENERATED_BODY()

public:
	AEncounterDirector();

	/** Starts tracking and builds the measuring grid. Safe to call again */
	UFUNCTION(BlueprintCallable, Category="Encounter")
	void StartDirecting();

	/** Half size of the area monsters may be placed in. Called by the map generator before play begins */
	UFUNCTION(BlueprintCallable, Category="Encounter")
	void SetPlayArea(const FVector2D& HalfSize);

	/** The numbers this round runs on: the monster manager asset, held for as long as the director lives */
	const UMonsterManager& Tuning() const;

	/** Turns the ring on or off for this round, over the monster manager. Off leaves everything already on the map alone */
	UFUNCTION(BlueprintCallable, Category="Encounter")
	void SetSpawning(bool bEnable) { SpawningOverride = bEnable; }

	/** Spawn only in the arc the group is walking into, instead of all the way round. For this round, over the monster manager */
	UFUNCTION(BlueprintCallable, Category="Encounter")
	void SetForwardArc(bool bEnable) { ForwardArcOverride = bEnable; }

	/** Half the arc used while the forward arc is on, for this round. Narrow is nearly certain but
	 *  reads as placed, wide is a passing chance */
	void SetForwardArcHalfAngle(float Degrees) { ForwardArcHalfAngleOverride = FMath::Clamp(Degrees, 5.0f, 180.0f); }

	/** How many monsters the map holds at once, for this round, over the monster manager */
	UFUNCTION(BlueprintCallable, Category="Encounter")
	void SetCap(int32 Count) { CapOverride = FMath::Max(Count, 0); }

	/** Whether the ring places monsters: the console's word if it had one, otherwise the monster manager's */
	bool IsSpawning() const;

	/** Whether monsters are placed only in the arc the group is walking into */
	bool IsForwardArc() const;

	/** Half the arc used while the forward arc is on */
	float GetForwardArcHalfAngle() const;

	/** How many monsters the map holds at once */
	int32 GetCap() const;

	/** How many monsters take up that room now. Those that belong to a place, such as a nest, do not */
	int32 CountTowardCap() const;

	/** Draw the groups, the rings and the numbers */
	UFUNCTION(BlueprintCallable, Category="Encounter")
	void SetShowDebug(bool bEnable) { bShowDebug = bEnable; }

	/** Spawns Count dummies spread over the map, replacing any the director spawned before */
	UFUNCTION(BlueprintCallable, Category="Encounter")
	void SpawnDummies(int32 Count);

	/** Removes the dummies the director spawned */
	UFUNCTION(BlueprintCallable, Category="Encounter")
	void ClearDummies();

	/** Turns the orthographic view from above on or off for the local player. Width is the span in metres */
	UFUNCTION(BlueprintCallable, Category="Encounter")
	void SetTopDownView(bool bEnable, float WidthMetres = 1000.0f);

	/** The measuring grid, for tests and reports to read */
	const FEncounterZoneGraph& GetZones() const { return Zones; }

protected:
	// ---------------------------------------------------------------- think rates

	/** How often sighting is worked out. Cheap: a dot product per monster per player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Rates", meta = (ClampMin = 0.01, Units = "s"))
	float SightInterval = 0.1f;

	/** How often grouping, the gates, the candidate checks and removal run. The drought is measured
	 *  in minutes, so this does not need to be fast */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Rates", meta = (ClampMin = 0.1, Units = "s"))
	float OperateInterval = 1.5f;

	// ---------------------------------------------------------------- measuring grid

	/** Columns of measuring zones. These do not affect play: they only say where things happened */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Measuring", meta = (ClampMin = 1))
	int32 GridColumns = 5;

	/** Rows of measuring zones */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Measuring", meta = (ClampMin = 1))
	int32 GridRows = 5;

	/** Side of one measuring zone */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Measuring", meta = (ClampMin = 100, Units = "cm"))
	float ZoneSize = 18000.0f;

	// ---------------------------------------------------------------- dummies

	/** Character used for test dummies. Falls back to the game mode's default pawn when empty */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Dummies")
	TSubclassOf<ADimhallowCharacter> DummyClass;

	/** Dummies spawned when the director starts. Zero for a real round */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Dummies", meta = (ClampMin = 0))
	int32 StartingDummies = 0;

	// ---------------------------------------------------------------- debug view

	/** Draw the groups, the rings, the squares and the numbers. Off in a real round */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Debug")
	bool bShowDebug = false;

	/** Draw zone names and the per group numbers */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Debug")
	bool bShowLabels = true;

	/** Side of the squares standing for monsters and players */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Debug", meta = (ClampMin = 10, Units = "cm"))
	float SquareSize = 500.0f;

	/** Width of the zone borders. Drawn as thin solid strips because plain debug lines are too fine to read from above */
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

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;

private:
	/** The monster manager asset, kept alive for the round. The numbers are read from it every cycle,
	 *  so editing the asset during play in the editor takes effect straight away */
	UPROPERTY(Transient)
	TObjectPtr<UMonsterManager> Manager;

	/** Console settings for this round, over the monster manager's. Unset follows the asset */
	TOptional<bool> SpawningOverride;
	TOptional<bool> ForwardArcOverride;
	TOptional<float> ForwardArcHalfAngleOverride;
	TOptional<int32> CapOverride;

	/** The measuring grid this round */
	FEncounterZoneGraph Zones;

	/** Monsters the director knows about */
	TArray<FEncounterMonsterState> MonsterStates;

	/** Players and dummies the director knows about */
	TArray<FEncounterPlayerState> PlayerStates;

	/** Player clusters as of the last operate cycle */
	TArray<FEncounterGroup> Groups;

	/** Dummies this director spawned, removed with it */
	TArray<TWeakObjectPtr<ADimhallowCharacter>> Dummies;

	/** Camera used by the view from above */
	TWeakObjectPtr<ACameraActor> TopDownCamera;

	/** Half size of the area monsters may be placed in */
	FVector2D PlayAreaHalfSize = FVector2D(46000.0f, 46000.0f);

	/** Time left over since the last sighting pass and the last operate cycle */
	float SightAccumulator = 0.0f;
	float OperateAccumulator = 0.0f;

	/** True once the view from above has been turned on for the local player */
	bool bTopDownApplied = false;

	// ---------------------------------------------------------------- round report
	int32 RingSpawns = 0;
	int32 Removals = 0;
	int32 SkippedNoRoom = 0;
	int32 SkippedNoSpot = 0;
	int32 LingersStarted = 0;

	/** Monsters not building navmesh right now, for the debug view */
	int32 NavSleeping = 0;

	/** Picks up monsters and characters that appeared, drops the ones that went away */
	void RefreshTracking();

	/** Counts time in view and records encounters */
	void UpdateEncounters(float DeltaTime);

	/** Books one encounter: resets the whole group's clock and puts the monster's residency on order */
	void RecordEncounter(FEncounterPlayerState& Seer, AMonsterBase* Monster, float Now);

	/** Starts the residency window once a monster somebody met is free again */
	void UpdateLinger();

	/** Clusters players by distance and works out each group's drought and crowding */
	void BuildGroups();

	/** Decides whether each group gets a monster, and removes one to make room */
	void UpdateSpawning();

	/** Turns navmesh building off for roaming monsters far from everybody and back on as players come near */
	void UpdateNavigationSleep();

	/** A point on the ring that passes every check, or false if there is none this cycle */
	bool FindSpawnPoint(const FEncounterGroup& Group, FVector& OutLocation, float HalfHeight, float Radius) const;

	/** True if a world light shines on the point. Carried lights, the flashlight above all, do not count */
	bool IsInWorldLight(const FVector& Point) const;

	/** True if nobody could see the point from where they stand */
	bool IsHiddenFromEveryone(const FVector& Point) const;

	/** Monsters within Range of the point, whatever they are doing */
	int32 CountMonstersNear(const FVector& Point, float Range) const;

	/** Distance from the monster to the nearest player, or a huge number if there are none */
	float DistanceToNearestPlayer(const FVector& Point) const;

	/** Index of the monster furthest from everyone that may be removed, or INDEX_NONE */
	int32 FindMonsterToRemove() const;

	/** Puts one monster on the map and pins its wandering there */
	bool PlaceMonster(const FVector& Location, const TSubclassOf<AMonsterBase>& Kind);

	/** A kind to place, from this director's list or the map generator's */
	TSubclassOf<AMonsterBase> PickMonsterClass() const;

	/** True if this player can see the monster right now: range, view, line of sight and light */
	bool CanSeeMonster(const ADimhallowCharacter* Player, const AMonsterBase* Monster) const;

	/** Sends idle dummies off to a new spot, so they cross the map the way players do */
	void UpdateDummies();

	/** Draws the groups, the rings, the squares and the numbers */
	void DrawDebugView() const;

	/** What happened this round, once, on the way out */
	void ReportRound() const;

	/** The state for this monster, added if new */
	FEncounterMonsterState& FindOrAddMonster(AMonsterBase* Monster);

	/** The state for this monster, or null if the director does not know it */
	FEncounterMonsterState* FindMonster(const AMonsterBase* Monster);

	/** The state for this character, added if new */
	FEncounterPlayerState& FindOrAddPlayer(ADimhallowCharacter* Player);
};
