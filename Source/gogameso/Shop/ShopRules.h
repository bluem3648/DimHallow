#pragma once

#include "CoreMinimal.h"
#include "Match/RoundState.h"
#include "Templates/SubclassOf.h"

class AItemBase;
class AgogamesoCharacter;
class UWorld;

/** Item counts by kind */
using FItemCounts = TMap<TSubclassOf<AItemBase>, int32>;

/** What one player brings to the end of a round */
struct FRoundCarry
{
	/** Whether the player escaped */
	bool bEscaped = false;

	/** Items the player had bought before the round */
	FItemCounts Purchased;

	/** Items the player carried out, counted by kind */
	FItemCounts Carried;
};

/**
 *  Shop rules for bought items and money that do not belong to one actor.
 *  The server runs all of them
 */
struct GOGAMESO_API FShopRules
{
	/**
	 *  Works out each player's bought items for the next round, in the same order as Players.
	 *  Defeat: everyone loses every bought item.
	 *  Victory: players who did not escape lose everything. For each item kind, the team's starting count is taken
	 *  off what the escaped players carried, first from players who bought fewer of that kind, so buyers keep theirs.
	 *  Whatever is left stays with whoever carried it
	 */
	static TArray<FItemCounts> ComputeNextPurchases(ERoundOutcome Outcome, const TArray<FRoundCarry>& Players, const FItemCounts& TeamStartingItems);

	/**
	 *  Counts the items the character carries by kind. Spare shells over the inventory's starting amount count as
	 *  shell items (rounded down), so bought shells that were picked up into the spare shells are kept too
	 */
	static FItemCounts CountCarriedItems(const AgogamesoCharacter* Character);

	/** Returns the team's starting items from the shop settings, loading the item classes */
	static FItemCounts GetTeamStartingItems();

	/** The team's starting items in this world: what the map generator laid out in the start module, or GetTeamStartingItems() on maps without one */
	static FItemCounts GetTeamStartingItems(const UWorld* World);

	/**
	 *  Server: settles a finished round. Replaces every player's bought items by the round's result, and on a victory
	 *  gives every player who escaped the victory reward plus everything the team sold to the sell machine this round.
	 *  Call once when the round result is decided
	 */
	static void SettleRound(UWorld* World, ERoundOutcome Outcome);

	/**
	 *  Server: settles a round the host left before it was decided, such as by going back to the lobby mid-game.
	 *  Players who are downed or dead at that moment lose every bought item; everyone else keeps theirs.
	 *  Does nothing once the round is decided, since SettleRound has already run
	 */
	static void SettleAbandonedRound(UWorld* World);

	/**
	 *  Server: spawns items on the floor in rows in front of a transform, such as a player's start.
	 *  Returns the spawned items
	 */
	static TArray<AItemBase*> SpawnItemsInFront(UWorld* World, const FTransform& Start, const TArray<TSubclassOf<AItemBase>>& Items);

	/** Server: moves already spawned items onto the floor in rows in front of a transform, the same way as SpawnItemsInFront */
	static void LayOutItemsInFront(UWorld* World, const FTransform& Start, const TArray<AItemBase*>& Items);

	/**
	 *  Server: spawns items, but all shotgun shells as one box holding every shell, so a big ammo order takes one spot.
	 *  Items are spawned at Where and still need to be laid out
	 */
	static TArray<AItemBase*> SpawnMergingAmmo(UWorld* World, const FTransform& Where, const TArray<TSubclassOf<AItemBase>>& Items);

	/** Expands item counts into one entry per item, such as for SpawnItemsInFront */
	static TArray<TSubclassOf<AItemBase>> ExpandCounts(const FItemCounts& Counts);
};
