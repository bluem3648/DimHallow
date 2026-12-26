#pragma once

#include "CoreMinimal.h"
#include "Match/RoundState.h"
#include "Templates/SubclassOf.h"

class AItemBase;
class ADimhallowCharacter;
class UWorld;

/** Item counts by kind */
using FItemCounts = TMap<TSubclassOf<AItemBase>, int32>;

/** What one player brings to the end of a round */
struct FRoundCarry
{
	/** Whether the player escaped */
	bool bEscaped = false;

	/** Items the player had bought before the round. When a kind is carried by several players, those who bought more of it keep it first */
	FItemCounts Purchased;

	/** Items the player carried out, counted by kind */
	FItemCounts Carried;
};

/**
 *  Shop rules for bought items and money that do not belong to one actor.
 *  The server runs all of them
 */
struct DIMHALLOW_API FShopRules
{
	/**
	 *  Money the start lift pays for the item, stack included, from the sell price table (Project Settings > Game > Shop).
	 *  The closest row up the item's class tree wins. Missing from the table: a valuable keeps its own price, anything else
	 *  gets UnlistedSellPrice. 0 means it isn't sold
	 */
	static int32 GetSellPrice(const AItemBase* Item);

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
	static FItemCounts CountCarriedItems(const ADimhallowCharacter* Character);

	/** Returns the team's starting items from the shop settings, loading the item classes */
	static FItemCounts GetTeamStartingItems();

	/** Returns the items each player gets at the start of a round, from the shop settings, loading the item classes */
	static FItemCounts GetPlayerStartingItems();

	/** Returns the room's quota: FirstQuota, plus everything it has grown by so far (ARoomBank::GetQuota passes the room's own) */
	static int32 GetQuota(int32 Growth);

	/** Picks how much the quota grows after being filled: a random multiple of 10 from QuotaIncreaseMin to QuotaIncreaseMax */
	static int32 RollQuotaIncrease();

	/** Returns how much of a quota must be earned within one round before the keycard is printed (UShopSettings::KeycardShare, rounded up) */
	static int32 GetKeycardTarget(int32 Quota);

	/**
	 *  Counts money earned this round towards the quota: what still fits under the quota is added to InOutProgress and returned.
	 *  The money itself all goes into the room money as it is earned; the quota decides whether the room goes on after UShopSettings::QuotaRounds rounds
	 */
	static int32 CountTowardsQuota(int32 Amount, int32 Quota, int32& InOutProgress);

	/**
	 *  Every starting item handed out in this world: what the map generator laid out in the start module (or GetTeamStartingItems()
	 *  on maps without one), plus each player's own starting items for every player in the round
	 */
	static FItemCounts GetTeamStartingItems(const UWorld* World);

	/**
	 *  Server: settles a decided round. The team keeps what the escaped players carried out, less the team's starting
	 *  items, as its bought items for the next round; a lost round keeps nothing. Escaping itself pays
	 *  nothing: money only comes from sales and commissions, which went in as they were earned. Saves the room afterwards.
	 *  Call once when the round result is decided
	 */
	static void SettleRound(UWorld* World, ERoundOutcome Outcome);

	/**
	 *  Server: settles a round the host left before it was decided, such as by going back to the lobby mid-game.
	 *  The round counts for nothing: the room's money and bought items go back to how they were saved before it.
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

	/** Returns the key the room save keeps a player's items under: the online id, or the player name when there is none */
	static FString GetPlayerKey(const class APlayerState* State);

	/** Returns the items a player keeps between rounds: everything in their slots but this round's urns, keycards and batteries,
	 *  with spare shells over the starting amount as a box of shells */
	static TArray<struct FSavedItem> CaptureLoadout(const ADimhallowCharacter* Character);

	/** Items a player starts the room with, and gets again after the team is wiped out: the player starting items (a flashlight) */
	static TArray<struct FSavedItem> GetStartingLoadout();

	/** Server: gives a player their kept items back, into their inventory, laying out in front of them what doesn't fit */
	static void RestoreLoadout(ADimhallowCharacter* Character, const TArray<struct FSavedItem>& Items);

	/** Server: records what every listed player holds in the open room. With bEscapedOnly, players who did not escape keep nothing */
	static void RecordLoadouts(UWorld* World, const TSet<TWeakObjectPtr<class APlayerState>>& Players, bool bEscapedOnly);
};
