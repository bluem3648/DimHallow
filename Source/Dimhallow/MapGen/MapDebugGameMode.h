#pragma once

#include "CoreMinimal.h"
#include "DimhallowGameMode.h"
#include "MapGen/MapGenDirector.h"
#include "MapDebugGameMode.generated.h"

/**
 *  Temporary game mode for testing the generated map. Same as the default game mode (BP_MultiplayerTestGameMode),
 *  plus a fixed seed, modules forced into chosen slots, slot labels standing above every slot and an option for no monsters.
 *  Started with the MapDebug.Start console command, or by opening a generated map with ?game=MapDebug.
 *  Its settings travel in the map URL (MapSeed, MapSlots, NoMonsters, Batteries), so every change reloads the map with them.
 *  The MapDebug.* console commands run on the host
 */
UCLASS()
class DIMHALLOW_API AMapDebugGameMode : public ADimhallowGameMode
{
	GENERATED_BODY()

public:

	/** Takes the pawn and controller classes of the default game mode */
	AMapDebugGameMode();

	/** Reads the debug settings from the map URL */
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;

	/** Hands the debug settings to the map director before it generates */
	virtual void StartPlay() override;

	/** Seed the map is generated with. 0 picks a random one */
	int32 DebugSeed = 0;

	/** Modules forced into slots */
	TArray<FMapGenSlotOverride> Overrides;

	/** If true, no monsters are placed */
	bool bNoMonsters = false;

	/** If true, every generator starts with its battery in */
	bool bBatteries = false;

	/** Server: puts the battery into every generator that has none yet. Returns how many got one */
	int32 InstallAllBatteries() const;

	/** Server: reloads the generated map with the current debug settings */
	void Reload() const;

	/** URL that opens the given map in this mode with the given settings */
	static FString MakeURL(const FString& MapPath, int32 InSeed, const TArray<FMapGenSlotOverride>& InOverrides, bool bInNoMonsters, bool bInBatteries);

	/** Reads "3~Cabin,5~-" (ServerTravel refuses a colon in the URL) into overrides. "-" leaves a slot empty */
	static TArray<FMapGenSlotOverride> ParseSlots(const FString& Text);

	/** Writes overrides as "3~Cabin,5~-" (ServerTravel refuses a colon in the URL) */
	static FString WriteSlots(const TArray<FMapGenSlotOverride>& InOverrides);

protected:

	/** Prints the layout to the console and the log once the map is built */
	UFUNCTION()
	void HandleMapReady(int32 Seed);
};
