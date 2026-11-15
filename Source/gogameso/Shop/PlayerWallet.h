#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PlayerWallet.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FWalletChangedDelegate, int32 /*NewMoney*/);

/** Save file holding one player's money. Stored in the engine's SaveGames folder */
UCLASS()
class GOGAMESO_API UMoneySaveGame : public USaveGame
{
	GENERATED_BODY()

public:

	/** Money the player has */
	UPROPERTY()
	int32 Money = 0;

	/** Items the player bought in the lobby shop and still has, as class paths, with how many of each (PurchaseCounts, same order).
	 *  Brought back when the player makes or joins another room */
	UPROPERTY()
	TArray<FString> PurchaseClasses;

	/** How many of each item in PurchaseClasses */
	UPROPERTY()
	TArray<int32> PurchaseCounts;
};

/**
 *  One player's money, kept on their own computer.
 *  Each Steam account has its own save slot (Money_<SteamID>), so the money stays after leaving a room
 *  and after restarting the game. A missing, broken or negative save starts over at the starting money.
 *  Nothing is checked against cheating; the server never checks or changes this money directly
 */
UCLASS()
class GOGAMESO_API UPlayerWallet : public UObject
{
	GENERATED_BODY()

public:

	/** Called when the money changes */
	FWalletChangedDelegate OnMoneyChanged;

	/** Returns the save slot name for a player id, such as Money_76561198000000000 */
	static FString MakeSlotName(const FString& PlayerId);

	/** Loads the money saved for the player id, or starts at StartingMoney and saves that */
	void Load(const FString& PlayerId, int32 StartingMoney);

	/** Returns the id of the player whose money is loaded. Empty before the first load */
	const FString& GetPlayerId() const { return PlayerId; }

	/** Returns the money the player has */
	int32 GetMoney() const { return Money; }

	/** Returns true if the player has at least this much money */
	bool CanAfford(int32 Amount) const { return Amount >= 0 && Money >= Amount; }

	/** Takes the money and saves if the player has enough. Returns false and changes nothing otherwise */
	bool TrySpend(int32 Amount);

	/** Adds money, such as a reward, and saves */
	void Add(int32 Amount);

	/** Returns the class paths of the bought items saved with the money */
	const TArray<FString>& GetSavedPurchaseClasses() const { return PurchaseClasses; }

	/** Returns how many of each saved bought item, in the order of GetSavedPurchaseClasses */
	const TArray<int32>& GetSavedPurchaseCounts() const { return PurchaseCounts; }

	/** Keeps the player's bought items with the money and saves, when they changed */
	void SetSavedPurchases(const TArray<FString>& Classes, const TArray<int32>& Counts);

	/** Writes a money save, with the bought items, to a slot. Returns false when it could not be written */
	static bool WriteSave(const FString& Slot, int32 Amount, const TArray<FString>& Classes = {}, const TArray<int32>& Counts = {});

	/** Reads the money save from a slot. Returns null when the file is missing, broken or of another kind */
	static UMoneySaveGame* ReadSave(const FString& Slot);

protected:

	/** Player whose money is loaded */
	FString PlayerId;

	/** Money the player has */
	int32 Money = 0;

	/** Bought items kept with the money: class paths and how many of each */
	TArray<FString> PurchaseClasses;
	TArray<int32> PurchaseCounts;

	/**
	 *  Writes the money to the player's slot. The save game data is written after a small header
	 *  (marker, length, CRC) so a broken file is found before the engine tries to read it
	 */
	void Save() const;

	/** Sets the money and tells listeners */
	void SetMoney(int32 NewMoney);
};

/**
 *  Keeps the local player's wallet for the whole game session and loads it for the signed in Steam account.
 *  Use UWalletSubsystem::FindWallet to read or change the local player's money
 */
UCLASS()
class GOGAMESO_API UWalletSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	/** Creates the wallet */
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Returns the local player's wallet, loaded for the current account. Null without a game instance */
	static UPlayerWallet* FindWallet(const UObject* WorldContext);

	/** Returns the wallet, loading it again if the signed in account changed */
	UPlayerWallet* GetWallet();

#if WITH_DEV_AUTOMATION_TESTS
	/** Tests only: the wallet FindWallet returns when it is set, for worlds without a game instance */
	static TWeakObjectPtr<UPlayerWallet> TestWallet;
#endif

protected:

	/** The local player's wallet */
	UPROPERTY(Transient)
	TObjectPtr<UPlayerWallet> Wallet;

	/** Returns the local player's Steam id, or "Local" when no online account is signed in */
	FString GetLocalPlayerId() const;
};
