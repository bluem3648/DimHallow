#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "MultiplayerMapSettings.generated.h"

/** One map the host can pick on the lobby's map monitor. Its name, description and picture come from the loading screen list */
USTRUCT()
struct FSelectableMapInfo
{
	GENERATED_BODY()

	/** Map the party travels to */
	UPROPERTY(EditAnywhere, Category="Maps")
	TSoftObjectPtr<UWorld> Map;

	/** Room money it costs to unlock the map once for the room. 0 keeps it free and always open */
	UPROPERTY(EditAnywhere, Category="Maps", meta = (ClampMin = 0))
	int32 UnlockPrice = 0;

	/** Long package name of the map, such as /Game/MapGen/Level/Lv_MapGen_Main. Empty without a map */
	FString GetPackageName() const { return Map.ToSoftObjectPath().GetLongPackageName(); }
};

/** Which maps the party can travel to, under Project Settings > Game > Multiplayer Maps. */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Multiplayer Maps"))
class DIMHALLOW_API UMultiplayerMapSettings : public UDeveloperSettings
{
	GENERATED_BODY()
public:
	/** Shows the settings under the Game category and lists the forest map as the free first map */
	UMultiplayerMapSettings();

	/** Map loaded with seamless travel when no map is picked or the picked one is gone. Empty uses the multiplayer test map. */
	UPROPERTY(Config, EditAnywhere, Category="Maps")
	TSoftObjectPtr<UWorld> GameMap;

	/**
	 *  Maps listed on the lobby's map monitor, top to bottom. The first free one is picked until the host picks another.
	 *  Every map here is packaged with the game, so adding a map needs only a line here and its name and picture in
	 *  Project Settings > Game > Loading Screen
	 */
	UPROPERTY(Config, EditAnywhere, Category="Maps")
	TArray<FSelectableMapInfo> SelectableMaps;

	/** Returns the list entry of a map by its long package name, or null when the map is not on the list */
	const FSelectableMapInfo* FindSelectable(const FString& PackageName) const;

	/** Returns the map picked when the room has picked nothing: the first free map on the list, else GameMap */
	FString GetDefaultMapPackage() const;
};
