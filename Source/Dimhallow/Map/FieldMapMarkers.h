#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FieldMapMarkers.generated.h"

class APlayerController;

/** What a mark on the field map stands for */
enum class EFieldMapMarkerKind : uint8
{
	/** Generator; Progress 0 to 1, powered at 1 */
	Generator,
	/** Escape exit; bOpen once the keycard is in. Shown once anyone on the team has picked up the keycard */
	Exit,
	/** Shelter, where the team begins the round (drawn like the old starting point). Label holds its name, empty writes "출발" */
	Start,
	/** A named module such as a cabin; Label holds its name */
	Area,
	/** The player looking at the map */
	Self,
	/** Another player standing */
	Teammate,
	/** Another player down, waiting for a medkit */
	DownedTeammate,
	/** Development only: a monster */
	Monster,
	/** Landfill pit to bury waste in, while a landfill commission is taken */
	Landfill,
	/** Ritual altar to make the offering at, while the ritual commission is taken */
	Altar,
	/** Sound seekers' nest to bring the phonograph back from, while the phonograph commission is taken */
	SoundNest
};

/** One mark on the field map, in world space */
struct FFieldMapMarker
{
	EFieldMapMarkerKind Kind = EFieldMapMarkerKind::Area;
	FVector Location = FVector::ZeroVector;
	/** Facing in degrees, for players */
	float Yaw = 0.0f;
	/** Repair progress, for generators */
	float Progress = 0.0f;
	/** Exit open */
	bool bOpen = false;
	/** Player number, 1 to 4, or 0 */
	int32 Number = 0;
	/** Area name */
	FText Label;
	/** Side length of the area or slot on the ground, for sizing its mark */
	float Size = 0.0f;
	/** Which icon to draw (T_MapIcon_<IconKey>): the module kind for areas (Cabin, Clearing...), the monster kind for monsters. None draws the default mark, Unknown a bare question mark (places hidden by the player's options) */
	FName IconKey;
};

/** Play area the field map draws, in world space */
struct FFieldMapArea
{
	FVector2D Center = FVector2D::ZeroVector;
	FVector2D HalfSize = FVector2D(50000.0f, 50000.0f);
	float FieldBand = 4000.0f;
	FText Name;
	/** Seed of the layout, so the paper's stains and torn edge are the same for everyone in a round */
	int32 Seed = 0;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FGatherFieldMapMarkers, const APlayerController* /*Viewer*/, TArray<FFieldMapMarker>& /*Markers*/);

/**
 *  Collects what the field map shows: the play area from the map generator, generators, the exit, named modules,
 *  and the players (from their player states, so far players show too). Runs on the viewing player's computer.
 *  Other systems can add marks through OnGatherMarkers, such as a monster that puts fake players on the map
 */
UCLASS()
class DIMHALLOW_API UFieldMapSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Called after the built-in marks are collected, to add more */
	FGatherFieldMapMarkers OnGatherMarkers;

	/** Returns the play area. Uses the map generator's area if there is one, otherwise a square around the marks */
	FFieldMapArea GetArea(const TArray<FFieldMapMarker>& Markers) const;

	/** Collects every mark the viewer should see right now */
	void GatherMarkers(const APlayerController* Viewer, TArray<FFieldMapMarker>& OutMarkers) const;

private:
	/** Adds every monster this computer knows about, while the settings show monsters on the map (and Dimhallow.Map.ShowMonsters is on in development builds) */
	void GatherDebugMonsters(TArray<FFieldMapMarker>& OutMarkers) const;
};
