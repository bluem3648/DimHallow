#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "MultiplayerMapSettings.generated.h"

/** Which map the party travels to when the host starts the game, under Project Settings > Game > Multiplayer Maps. */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Multiplayer Maps"))
class DIMHALLOW_API UMultiplayerMapSettings : public UDeveloperSettings
{
	GENERATED_BODY()
public:
	/** Shows the settings under the Game category. */
	UMultiplayerMapSettings() { CategoryName = TEXT("Game"); }

	/** Map loaded with seamless travel when the host starts the game. Empty uses the multiplayer test map. */
	UPROPERTY(Config, EditAnywhere, Category="Maps")
	TSoftObjectPtr<UWorld> GameMap;
};
