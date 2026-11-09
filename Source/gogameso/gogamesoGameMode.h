// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "gogamesoGameMode.generated.h"

/**
 *  Simple GameMode for a first person game
 */
UCLASS(abstract)
class AgogamesoGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AgogamesoGameMode();
	virtual void StartPlay() override;
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual APlayerController* Login(UPlayer* NewPlayer, ENetRole InRemoteRole, const FString& Portal,
		const FString& Options, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void HandleSeamlessTravelPlayer(AController*& C) override;

	/** Spawns the player, then on a game map lays out their bought items (and the team's starting items once) in front of them.
	 *  On a generated map the map director does this instead, once it has moved the player to the start module */
	virtual void RestartPlayer(AController* NewPlayer) override;

	/** Server: lays out the starting and bought items in front of the player's pawn, once per player on a game map.
	 *  On a generated map only the bought items, since the map director lays out the starting items on the supply chests */
	void GrantRoundItems(AController* Player);

protected:

	/** Players whose bought items were already laid out on this map */
	TSet<TWeakObjectPtr<APlayerState>> ItemsGranted;

	/** Whether the team's starting items were laid out on this map */
	bool bTeamItemsGranted = false;

	/** Bought item tables already handed out on this map */
	TSet<TWeakObjectPtr<class AMapGenItemArea>> UsedTables;

	/** Server: gives the player the next free bought item table, putting a table with their name on the ground. Null if there is none */
	class AMapGenItemArea* TakeBoughtItemTable(const FString& OwnerName);
};



