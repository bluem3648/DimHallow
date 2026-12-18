#include "EncounterZoneGraph.h"

void FEncounterZoneGraph::Reset()
{
	Zones.Reset();
	HopTable.Reset();
	GridColumns = 0;
	GridRows = 0;
	GridZoneSize = 0.0f;
	GridMin = FVector2D::ZeroVector;
}

void FEncounterZoneGraph::BuildGrid(const FVector& Origin, int32 Columns, int32 Rows, float ZoneSize)
{
	Reset();

	Columns = FMath::Max(Columns, 1);
	Rows = FMath::Max(Rows, 1);
	ZoneSize = FMath::Max(ZoneSize, 100.0f);

	GridColumns = Columns;
	GridRows = Rows;
	GridZoneSize = ZoneSize;

	// the grid is centred on Origin, so the bottom left corner sits half the grid away
	GridMin = FVector2D(Origin.X - Columns * ZoneSize * 0.5f, Origin.Y - Rows * ZoneSize * 0.5f);

	Zones.Reserve(Columns * Rows);

	for (int32 Row = 0; Row < Rows; ++Row)
	{
		for (int32 Column = 0; Column < Columns; ++Column)
		{
			FEncounterZone& Zone = Zones.AddDefaulted_GetRef();
			Zone.Index = Zones.Num() - 1;
			Zone.Centre = FVector(GridMin.X + (Column + 0.5f) * ZoneSize, GridMin.Y + (Row + 0.5f) * ZoneSize, Origin.Z);
			Zone.HalfSize = FVector2D(ZoneSize * 0.5f, ZoneSize * 0.5f);
			// A1, B1, ... so a zone can be named out loud while testing
			Zone.Label = FString::Printf(TEXT("%c%d"), TCHAR('A' + Column), Row + 1);
		}
	}

	// four way neighbours: the diagonals are left out so hop counts read like city blocks
	for (int32 Row = 0; Row < Rows; ++Row)
	{
		for (int32 Column = 0; Column < Columns; ++Column)
		{
			FEncounterZone& Zone = Zones[Row * Columns + Column];

			if (Column > 0)           Zone.Neighbours.Add(Row * Columns + Column - 1);
			if (Column < Columns - 1) Zone.Neighbours.Add(Row * Columns + Column + 1);
			if (Row > 0)              Zone.Neighbours.Add((Row - 1) * Columns + Column);
			if (Row < Rows - 1)       Zone.Neighbours.Add((Row + 1) * Columns + Column);
		}
	}

	BuildHopTable();
}

void FEncounterZoneGraph::BuildHopTable()
{
	const int32 Count = Zones.Num();

	HopTable.Init(INDEX_NONE, Count * Count);

	TArray<int32> Queue;
	Queue.Reserve(Count);

	for (int32 Start = 0; Start < Count; ++Start)
	{
		int32* Row = HopTable.GetData() + Start * Count;

		Row[Start] = 0;
		Queue.Reset();
		Queue.Add(Start);

		for (int32 Read = 0; Read < Queue.Num(); ++Read)
		{
			const int32 Current = Queue[Read];

			for (const int32 Neighbour : Zones[Current].Neighbours)
			{
				if (Row[Neighbour] == INDEX_NONE)
				{
					Row[Neighbour] = Row[Current] + 1;
					Queue.Add(Neighbour);
				}
			}
		}
	}
}

int32 FEncounterZoneGraph::FindZone(const FVector& Location) const
{
	// a grid is a lookup, so skip the search
	if (GridColumns > 0 && GridZoneSize > 0.0f)
	{
		const int32 Column = FMath::FloorToInt((Location.X - GridMin.X) / GridZoneSize);
		const int32 Row = FMath::FloorToInt((Location.Y - GridMin.Y) / GridZoneSize);

		if (Column < 0 || Column >= GridColumns || Row < 0 || Row >= GridRows)
		{
			return INDEX_NONE;
		}

		return Row * GridColumns + Column;
	}

	for (const FEncounterZone& Zone : Zones)
	{
		if (FMath::Abs(Location.X - Zone.Centre.X) <= Zone.HalfSize.X && FMath::Abs(Location.Y - Zone.Centre.Y) <= Zone.HalfSize.Y)
		{
			return Zone.Index;
		}
	}

	return INDEX_NONE;
}

int32 FEncounterZoneGraph::GetHops(int32 From, int32 To) const
{
	if (!Zones.IsValidIndex(From) || !Zones.IsValidIndex(To))
	{
		return INDEX_NONE;
	}

	return HopTable[From * Zones.Num() + To];
}
