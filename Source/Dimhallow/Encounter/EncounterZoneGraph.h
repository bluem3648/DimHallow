#pragma once

#include "CoreMinimal.h"
#include "EncounterZoneGraph.generated.h"

/**
 *  One zone of the encounter graph: a patch of the map that players remember as a place.
 *  Zones come from the map layout in the real game and from a plain grid in the test level
 */
USTRUCT()
struct FEncounterZone
{
	GENERATED_BODY()

	/** Index of this zone in the graph */
	int32 Index = INDEX_NONE;

	/** Middle of the zone on the ground */
	FVector Centre = FVector::ZeroVector;

	/** Half width and half depth of the zone */
	FVector2D HalfSize = FVector2D::ZeroVector;

	/** Zones that a monster can walk to from here in one hop */
	TArray<int32> Neighbours;

	/** Short name shown in the debug view */
	FString Label;
};

/**
 *  The zone graph the encounter director works on.
 *  Holds the zones, who neighbours whom, and a baked table of hop counts between every pair,
 *  so steering never has to run a path search. Build it once a round, then only read it
 */
class DIMHALLOW_API FEncounterZoneGraph
{
public:
	/** Lays out Columns x Rows square zones of ZoneSize, centred on Origin, joined to their four neighbours */
	void BuildGrid(const FVector& Origin, int32 Columns, int32 Rows, float ZoneSize);

	/** Throws the graph away */
	void Reset();

	/** True once a graph has been built */
	bool IsBuilt() const { return Zones.Num() > 0; }

	/** The zones, in index order */
	const TArray<FEncounterZone>& GetZones() const { return Zones; }

	/** Number of zones */
	int32 Num() const { return Zones.Num(); }

	/** True if Index names a zone of this graph */
	bool IsValidZone(int32 Index) const { return Zones.IsValidIndex(Index); }

	/** The zone, or nullptr when Index names none */
	const FEncounterZone* GetZone(int32 Index) const { return Zones.IsValidIndex(Index) ? &Zones[Index] : nullptr; }

	/** The zone holding this point, or INDEX_NONE when it is outside every zone */
	int32 FindZone(const FVector& Location) const;

	/** Hops from one zone to the other, or INDEX_NONE when either index is bad or they are not connected */
	int32 GetHops(int32 From, int32 To) const;

private:
	/** The zones of this graph */
	TArray<FEncounterZone> Zones;

	/** Hop counts for every pair, Zones.Num() x Zones.Num(), row major. -1 where no path exists */
	TArray<int32> HopTable;

	/** Columns and rows when the graph came from BuildGrid, 0 otherwise */
	int32 GridColumns = 0;
	int32 GridRows = 0;

	/** Size of one grid zone and the bottom left corner of the grid, used by FindZone */
	float GridZoneSize = 0.0f;
	FVector2D GridMin = FVector2D::ZeroVector;

	/** Runs a breadth first search from every zone and fills HopTable */
	void BuildHopTable();
};
