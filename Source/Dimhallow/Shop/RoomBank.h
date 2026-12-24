#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Info.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Templates/SubclassOf.h"
#include "RoomBank.generated.h"

/** What a finished round did to the room's quota */
enum class EQuotaResult : uint8
{
	/** There are rounds left, whether it is filled already or not */
	Ongoing,
	/** Filled by its last round: the next quota starts */
	Filled,
	/** Out of rounds: the room started over */
	Failed
};

class AItemBase;

/** One kind of item the team bought and how many */
USTRUCT(BlueprintType)
struct FPurchasedItem
{
	GENERATED_BODY()

	/** Item kind */
	UPROPERTY(BlueprintReadOnly, Category="Shop")
	TSubclassOf<AItemBase> ItemClass;

	/** How many are bought */
	UPROPERTY(BlueprintReadOnly, Category="Shop")
	int32 Count = 0;
};

/** One item a player keeps between rounds */
USTRUCT()
struct FSavedItem
{
	GENERATED_BODY()

	/** Item class path */
	UPROPERTY()
	FString ItemClass;

	/** Upgrade level */
	UPROPERTY()
	int32 Level = 1;

	/** Shells in it, for ammo boxes. 0 for anything else */
	UPROPERTY()
	int32 Shells = 0;

	/** How many of the item one slot held, for stacking items such as sedatives. 1 for anything else */
	UPROPERTY()
	int32 Count = 1;

	/** Blows already landed with it, for crowbars that wear out. 0 for anything else */
	UPROPERTY()
	int32 Wear = 0;
};

/** Items one player keeps between rounds and in the room save */
USTRUCT()
struct FPlayerLoadout
{
	GENERATED_BODY()

	/** Who it belongs to: the online id, or the player name when there is none */
	UPROPERTY()
	FString PlayerKey;

	/** The items, in inventory order */
	UPROPERTY()
	TArray<FSavedItem> Items;
};

/** Save file of one room: the team's money and bought items. Kept on the host's computer only */
UCLASS()
class DIMHALLOW_API URoomSaveGame : public USaveGame
{
	GENERATED_BODY()

public:

	/** Money the team has */
	UPROPERTY()
	int32 Money = 0;

	/** Items the team bought and still has, as class paths, with how many of each (PurchaseCounts, same order) */
	UPROPERTY()
	TArray<FString> PurchaseClasses;

	/** How many of each item in PurchaseClasses */
	UPROPERTY()
	TArray<int32> PurchaseCounts;

	/** Maps the team paid to unlock, as long package names. Free maps are never listed */
	UPROPERTY()
	TArray<FString> UnlockedMaps;

	/** Map the host last picked on the lobby's map monitor, as a long package name. Empty picks the first free map */
	UPROPERTY()
	FString SelectedMap;

	/** Quotas the team has filled. Named after rounds because each quota used to be a single round's */
	UPROPERTY()
	int32 ClearedRounds = 0;

	/** How much the quota has grown in all since the first one */
	UPROPERTY()
	int32 QuotaGrowth = 0;

	/** Money counted towards the current quota so far */
	UPROPERTY()
	int32 QuotaBanked = 0;

	/** Rounds already played for the current quota, lost ones included */
	UPROPERTY()
	int32 QuotaRoundsPlayed = 0;

	/** Whether the host turned on corpse lift modules out in the woods on the lobby's map monitor */
	UPROPERTY()
	bool bCorpseLiftModules = false;

	/** Whether killed monsters drop a sellable item, as the host set it on the lobby's map monitor. Saves from before the setting read as on */
	UPROPERTY()
	bool bMonsterDrops = true;

	/** When the room was last saved, in UTC */
	UPROPERTY()
	FDateTime SavedAt;

	/** Items each player kept */
	UPROPERTY()
	TArray<FPlayerLoadout> Loadouts;
};

/** What the title screen shows for one save slot */
struct FRoomSlotInfo
{
	/** Whether the slot holds a readable save */
	bool bUsed = false;

	/** Money in the save */
	int32 Money = 0;

	/** Bought items in the save, counting every one */
	int32 ItemCount = 0;

	/** When it was last saved, in UTC */
	FDateTime SavedAt;
};

/**
 *  The team's money and bought items while a room is open, with the copy last written to the save file.
 *  Changes during a round stay here unsaved; Commit writes them at a safe point (the lobby or the end of a round),
 *  Revert throws them away when a round is left before it ends
 */
UCLASS()
class DIMHALLOW_API URoomLedger : public UObject
{
	GENERATED_BODY()

public:

	/** Starts over with this money and nothing bought. Saved and live copies are the same afterwards */
	void Reset(int32 StartingMoney, const FString& InSaveSlot);

	/** Loads a save into both copies. Returns false and changes nothing when the save is missing or broken */
	bool Load(const FString& InSaveSlot);

	/** Makes the live copy the saved one and writes it to the save slot, if there is one */
	void Commit();

	/** Throws away the changes since the last commit */
	void Revert();

	/** Save slot written by Commit. Empty for a room that is never written, such as one started in the editor */
	const FString& GetSaveSlot() const { return SaveSlot; }

	/** Money the team has right now */
	UPROPERTY()
	int32 Money = 0;

	/** Items the team has bought right now. A property so the item classes stay loaded after the lobby is left */
	UPROPERTY()
	TArray<FPurchasedItem> Purchases;

	/** Maps the team has paid to unlock, as long package names */
	UPROPERTY()
	TArray<FString> UnlockedMaps;

	/** Map the host picked, as a long package name. Empty picks the first free map */
	UPROPERTY()
	FString SelectedMap;

	/** Temporary, development builds: the host picked the map debug mode in the lobby. Kept while the room is open, never saved */
	UPROPERTY()
	bool bDebugMapMode = false;

	/** Quotas the team has filled */
	UPROPERTY()
	int32 ClearedQuotas = 0;

	/** How much the quota has grown in all since the first one */
	UPROPERTY()
	int32 QuotaGrowth = 0;

	/** Money counted towards the current quota so far */
	UPROPERTY()
	int32 QuotaBanked = 0;

	/** Rounds already played for the current quota, lost ones included */
	UPROPERTY()
	int32 QuotaRoundsPlayed = 0;

	/** Items each player keeps right now */
	UPROPERTY()
	TArray<FPlayerLoadout> Loadouts;

	/** Whether the next maps place corpse lift modules out in the woods, as the host set it on the lobby's map monitor */
	UPROPERTY()
	bool bCorpseLiftModules = false;

	/** Whether killed monsters drop a sellable item, as the host set it on the lobby's map monitor */
	UPROPERTY()
	bool bMonsterDrops = true;

	/** Returns the items a player keeps, or null if none are recorded */
	const FPlayerLoadout* FindLoadout(const FString& PlayerKey) const { return Loadouts.FindByPredicate([&PlayerKey](const FPlayerLoadout& L) { return L.PlayerKey == PlayerKey; }); }

	/** Records the items a player keeps, replacing what was there */
	void SetLoadout(const FString& PlayerKey, const TArray<FSavedItem>& Items);

	/** Returns true if the live loadouts differ from the last commit */
	bool AreLoadoutsChanged() const;

private:

	/** Player items at the last commit */
	UPROPERTY()
	TArray<FPlayerLoadout> SavedLoadouts;


	/** Money at the last commit */
	UPROPERTY()
	int32 SavedMoney = 0;

	/** Bought items at the last commit */
	UPROPERTY()
	TArray<FPurchasedItem> SavedPurchases;

	/** Unlocked maps at the last commit */
	UPROPERTY()
	TArray<FString> SavedUnlockedMaps;

	/** Picked map at the last commit */
	UPROPERTY()
	FString SavedSelectedMap;

	/** Filled quotas at the last commit */
	UPROPERTY()
	int32 SavedClearedQuotas = 0;

	/** Growth of the quota at the last commit */
	UPROPERTY()
	int32 SavedQuotaGrowth = 0;

	/** Money counted towards the quota at the last commit */
	UPROPERTY()
	int32 SavedQuotaBanked = 0;

	/** Rounds played for the quota at the last commit */
	UPROPERTY()
	int32 SavedQuotaRoundsPlayed = 0;

	/** Corpse lift module setting at the last commit */
	UPROPERTY()
	bool bSavedCorpseLiftModules = false;

	/** Monster drop setting at the last commit */
	UPROPERTY()
	bool bSavedMonsterDrops = true;

	/** Save slot written by Commit */
	UPROPERTY()
	FString SaveSlot;
};

/**
 *  Room save slots on this computer. Only the host's copy counts: the host picks a slot on the title screen,
 *  starting it over or continuing it, and the room's money and bought items live here across map changes.
 *  Players who join someone else's room never touch their own slots
 */
UCLASS()
class DIMHALLOW_API URoomSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	/** Number of save slots on the title screen */
	static constexpr int32 NumSlots = 3;

	/** Creates an unsaved room with the starting money, for rooms opened straight from the editor */
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Returns the subsystem of the world's game instance. Null without a game instance */
	static URoomSaveSubsystem* Get(const UObject* WorldContext);

	/** Returns the save slot name of a slot index, such as Room_1 */
	static FString MakeSlotName(int32 SlotIndex);

	/** Reads what a slot holds, for the title screen */
	static FRoomSlotInfo ReadSlotInfo(int32 SlotIndex);

	/** Starts a new room in a slot with the starting money. The slot is overwritten once the lobby opens */
	void StartNewRoom(int32 SlotIndex);

	/** Continues the room saved in a slot. Returns false when the slot is empty or broken */
	bool ContinueRoom(int32 SlotIndex);

	/** Returns the open room's money and bought items */
	URoomLedger* GetLedger() const { return Ledger; }

	/** Writes a room save to a slot. Returns false when it could not be written */
	static bool WriteSave(const FString& Slot, int32 Money, const TArray<FPurchasedItem>& Purchases,
		const TArray<FString>& UnlockedMaps = TArray<FString>(), const FString& SelectedMap = FString(), int32 ClearedQuotas = 0,
		const TArray<FPlayerLoadout>& Loadouts = TArray<FPlayerLoadout>(), bool bCorpseLiftModules = false, bool bMonsterDrops = true,
		int32 QuotaBanked = 0, int32 QuotaRoundsPlayed = 0, int32 QuotaGrowth = 0);

	/**
	 *  Reads a room save from a slot. Returns null when the file is missing, broken or of another kind.
	 *  The save game data is written after a small header (marker, length, CRC) so a broken file is found before
	 *  the engine tries to read it
	 */
	static URoomSaveGame* ReadSave(const FString& Slot);

	/** Turns the class paths and counts of a save into bought items, skipping kinds that no longer exist */
	static TArray<FPurchasedItem> ReadPurchases(const URoomSaveGame& Save);

protected:

	/** The open room */
	UPROPERTY(Transient)
	TObjectPtr<URoomLedger> Ledger;
};

/**
 *  The room's shared money and bought items in one world. Every player sees the same values; only the server
 *  changes them. Anyone may spend the money and sell back anything the team bought.
 *  The server makes one per world when it is first asked for (ARoomBank::Get) and fills it from the host's open
 *  room, so the values carry across map changes. Saved only at safe points: changes in the lobby are written at once,
 *  changes during a round are written when the round is settled
 */
UCLASS(NotPlaceable)
class DIMHALLOW_API ARoomBank : public AInfo
{
	GENERATED_BODY()
	friend class FRoomBankTest;

public:

	/** Constructor */
	ARoomBank();

	/** Called on the server and on every client when the money or the bought items change */
	FSimpleMulticastDelegate OnBankChanged;

	/** Returns the world's bank, or null if there is none yet. Use this on clients and in widgets */
	static ARoomBank* Find(const UObject* WorldContext);

	/** Server: returns the world's bank, making it on first use. Returns Find on clients */
	static ARoomBank* Get(const UObject* WorldContext);

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Money the team has */
	UFUNCTION(BlueprintPure, Category="Shop")
	int32 GetMoney() const { return Money; }

	/** Server: returns the open room, taking it from the game instance or making an unsaved one */
	URoomLedger* GetLedger();

	/** Returns true if the team has at least this much money */
	bool CanAfford(int32 Amount) const { return Amount >= 0 && Money >= Amount; }

	/** Items the team bought, one entry per kind */
	const TArray<FPurchasedItem>& GetPurchases() const { return Purchases; }

	/** Returns how many of the item kind the team bought */
	int32 GetPurchaseCount(TSubclassOf<AItemBase> ItemClass) const;

	/** Server: takes the money if the team has enough. Returns false and changes nothing otherwise */
	bool TrySpend(int32 Amount);

	/**
	 *  Server: adds money, such as a reward or an item sold. Use it whenever the team earns something:
	 *  	if (ARoomBank* Bank = ARoomBank::Get(this)) Bank->AddMoney(Price);
	 */
	void AddMoney(int32 Amount);

	/** Server: adds bought items of a kind, handed out at the start of the next round */
	void AddPurchase(TSubclassOf<AItemBase> ItemClass, int32 Count = 1);

	/** Server: takes back bought items of a kind, such as one sold back in the lobby. Returns false if there were not that many */
	bool RemovePurchase(TSubclassOf<AItemBase> ItemClass, int32 Count = 1);

	/** Server: replaces every bought item, such as after a round */
	void SetPurchases(const TMap<TSubclassOf<AItemBase>, int32>& Counts);

	/** Map the party travels to next, as a long package name: the host's pick while it is still on the list and unlocked, else the first free map */
	FString GetSelectedMap() const;

	/** Returns true if the map is on the map list and free or already paid for */
	bool IsMapUnlocked(const FString& PackageName) const;

	/** Server: pays the map's price from the room money and unlocks it for good. Returns false and takes nothing if it cannot */
	bool TryUnlockMap(const FString& PackageName);

	/** Server: picks the map the party travels to next. Returns false for a map that is not on the list or still locked */
	bool TrySelectMap(const FString& PackageName);

	/** Whether the next maps place corpse lift modules out in the woods */
	bool AreCorpseLiftModulesOn() const { return bCorpseLiftModules; }

	/** Server: turns corpse lift modules on or off for the next maps. Saved with the room */
	void SetCorpseLiftModules(bool bOn);

	/** How killed monsters pay, one or the other: true drops a sellable trophy, false lets players drag the body off to sell */
	bool AreMonsterDropsOn() const { return bMonsterDrops; }

	/** Whether this room hauls goods: shopping carts and dragging items with right click. Goes with the trophy setting, so rooms that
	 *  drag monster bodies have neither. Also true on worlds without a room */
	static bool IsHaulingOn(const UObject* WorldContext);

	/** Server: picks trophies (true) or dragging bodies (false). Saved with the room */
	void SetMonsterDrops(bool bOn);

	/** Temporary: true if the host picked the map debug mode, which opens the default map in AMapDebugGameMode. Always false in shipping builds */
	bool IsDebugMapMode() const;

	/** Server, temporary: picks the map debug mode as the next destination, or goes back to the picked map */
	void SetDebugMapMode(bool bOn);

	/** The room's current quota */
	int32 GetQuota() const;

	/** Quotas the team has filled */
	int32 GetClearedQuotas() const { return ClearedQuotas; }

	/** Money counted towards the current quota in earlier rounds */
	int32 GetQuotaBanked() const { return QuotaBanked; }

	/** Rounds already played for the current quota, lost ones included */
	int32 GetQuotaRoundsPlayed() const { return QuotaRoundsPlayed; }

	/**
	 *  Server: a round ended, using up one of the quota's rounds. Total is what the quota stands at after a round the team escaped
	 *  from, or INDEX_NONE for a lost round, which adds nothing. The quota stays until its last round
	 *  is used up, even when filled early. Then a filled one starts the next, higher one; otherwise the room starts over as a new one: starting money, no items, no unlocked maps,
	 *  first quota. Saved with the round's settlement
	 */
	EQuotaResult FinishQuotaRound(int32 Total);

	/** Server: writes the current values to the save, such as when a round is settled */
	void Commit();

	/** Server: goes back to the last saved values, such as when a round is left before it ends */
	void Revert();

protected:

	/** Money the team has */
	UPROPERTY(ReplicatedUsing = OnRep_Bank)
	int32 Money = 0;

	/** Items the team bought, one entry per kind */
	UPROPERTY(ReplicatedUsing = OnRep_Bank)
	TArray<FPurchasedItem> Purchases;

	/** Maps the team paid to unlock, as long package names */
	UPROPERTY(ReplicatedUsing = OnRep_Bank)
	TArray<FString> UnlockedMaps;

	/** Map the host picked, as a long package name. Empty picks the first free map */
	UPROPERTY(ReplicatedUsing = OnRep_Bank)
	FString SelectedMap;

	/** Temporary: the host picked the map debug mode */
	UPROPERTY(ReplicatedUsing = OnRep_Bank)
	bool bDebugMapMode = false;

	/** Quotas the team has filled */
	UPROPERTY(ReplicatedUsing = OnRep_Bank)
	int32 ClearedQuotas = 0;

	/** How much the quota has grown in all since the first one */
	UPROPERTY(ReplicatedUsing = OnRep_Bank)
	int32 QuotaGrowth = 0;

	/** Money counted towards the current quota in earlier rounds */
	UPROPERTY(ReplicatedUsing = OnRep_Bank)
	int32 QuotaBanked = 0;

	/** Rounds already played for the current quota */
	UPROPERTY(ReplicatedUsing = OnRep_Bank)
	int32 QuotaRoundsPlayed = 0;

	/** Whether the next maps place corpse lift modules out in the woods */
	UPROPERTY(ReplicatedUsing = OnRep_Bank)
	bool bCorpseLiftModules = false;

	/** Whether killed monsters drop a sellable item */
	UPROPERTY(ReplicatedUsing = OnRep_Bank)
	bool bMonsterDrops = true;

	/** The open room the values come from. The host's game instance keeps it across map changes */
	UPROPERTY(Transient)
	TObjectPtr<URoomLedger> Ledger;

	/** Server: copies the open room into the replicated values and tells listeners */
	void PullFromLedger();

	/** Server: writes the values when no round is being played, so a round left halfway never reaches the save */
	void CommitIfSafe();

	/** Tells listeners on clients */
	UFUNCTION()
	void OnRep_Bank();
};
