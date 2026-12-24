// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DimhallowGameMode.generated.h"

/**
 *  Simple GameMode for a first person game
 */
UCLASS(abstract)
class ADimhallowGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ADimhallowGameMode();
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

	/** Server: lays out the team's starting and bought items, once per map, when the first player is placed.
	 *  Bought items go on the bought item tables near the start, then in front of that player once the tables are full.
	 *  On a generated map only the bought items, since the map director lays out the starting items on the supply chests */
	void GrantRoundItems(AController* Player);

	/** Server: gives a player the items they kept last time, once per map */
	void GiveBackLoadout(AController* Player);

	/** Server, lobby: records what everyone holds and saves the room when it changed */
	void RecordLobbyLoadouts();

	/** Records a player's items before they leave the lobby */
	virtual void Logout(AController* Exiting) override;

protected:

	/** Written on the front edge of the bought item tables. The items on them belong to the whole team */
	UPROPERTY(EditDefaultsOnly, Category="Shop")
	FText TeamTableLabel = NSLOCTEXT("Shop", "TeamTableLabel", "팀 구매품");

	/** Most tables added next to the level's bought item tables when the team bought more than those hold */
	UPROPERTY(EditDefaultsOnly, Category="Shop", meta = (ClampMin = 0))
	int32 MaxExtraTables = 8;

	/** Gap between an added table and the one before it, when the level has only one table to line up with */
	UPROPERTY(EditDefaultsOnly, Category="Shop", meta = (ClampMin = 0, Units = "cm"))
	float ExtraTableGap = 40.0f;

	/** How often the lobby records what everyone holds */
	UPROPERTY(EditDefaultsOnly, Category="Shop", meta = (ClampMin = 0.1, Units = "s"))
	float LobbyRecordInterval = 1.0f;

	/** Repeats RecordLobbyLoadouts in the lobby */
	FTimerHandle LobbyRecordTimer;

	/** Whether the team's bought items were laid out on this map */
	bool bBoughtItemsGranted = false;

	/** Server: adds a bought item table area after the last one, in the same row. Null if the level has no table to copy */
	class AMapGenItemArea* AddBoughtItemArea();

	/** Players whose bought items were already laid out on this map */
	TSet<TWeakObjectPtr<APlayerState>> ItemsGranted;

	/** Whether the team's starting items were laid out on this map */
	bool bTeamItemsGranted = false;

	/** Bought item tables already handed out on this map */
	TSet<TWeakObjectPtr<class AMapGenItemArea>> UsedTables;

	/** Server: takes the next free bought item table, putting a table with this label on the ground. Null if there is none */
	class AMapGenItemArea* TakeBoughtItemTable(const FString& OwnerName);
};



