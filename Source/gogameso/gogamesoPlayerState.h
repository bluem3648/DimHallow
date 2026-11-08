#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "gogamesoPlayerState.generated.h"

class AItemBase;

DECLARE_MULTICAST_DELEGATE(FPurchasesChangedDelegate);

/** One kind of item a player bought and how many */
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

/**
 *  Player state that keeps the items the player bought in the lobby shop.
 *  Money is not kept here: each player keeps their own money on their own computer (UWalletSubsystem).
 *  The bought items live only as long as the room: they are carried over seamless travel between the lobby and
 *  the game map, and are gone when the player leaves the room or the room closes.
 *  The server changes them; they are replicated to the owning player only
 */
UCLASS()
class GOGAMESO_API AgogamesoPlayerState : public APlayerState
{
	GENERATED_BODY()
	friend class FVendingMachineTest;

public:

	/** Called on the server and the owning client when the bought items change */
	FPurchasesChangedDelegate OnPurchasesChanged;

protected:

	/** Items the player bought, one entry per kind */
	UPROPERTY(ReplicatedUsing = OnRep_Purchases)
	TArray<FPurchasedItem> Purchases;

public:

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Returns the bought items */
	const TArray<FPurchasedItem>& GetPurchases() const { return Purchases; }

	/** Returns how many of the item kind are bought */
	int32 GetPurchaseCount(TSubclassOf<AItemBase> ItemClass) const;

	/** Server: adds bought items of a kind */
	void AddPurchase(TSubclassOf<AItemBase> ItemClass, int32 Count = 1);

	/** Server: replaces every bought item, such as after a round */
	void SetPurchases(const TMap<TSubclassOf<AItemBase>, int32>& Counts);

	/** Server: removes every bought item */
	void ClearPurchases();

	/**
	 *  Server: gives this player money. The amount is sent to the player's own computer, which adds it to their
	 *  saved money. Use it for rewards and for selling, such as a totem sold at the exit:
	 *  	if (auto* Wallet = Character->GetPlayerState<AgogamesoPlayerState>()) Wallet->GiveMoneyOnServer(Price);
	 *  Does nothing for amounts of zero or less, or when called on a client
	 */
	void GiveMoneyOnServer(int32 Amount);

protected:

	/** Adds the money the server gave to the money saved on this computer */
	UFUNCTION(Client, Reliable)
	void ClientReceiveMoney(int32 Amount);

	/** Carries the bought items to the new player state on seamless travel */
	virtual void CopyProperties(APlayerState* PlayerState) override;

	/** Takes the bought items back from an older player state of the same player */
	virtual void OverrideWith(APlayerState* PlayerState) override;

	/** Server: sets the bought items and tells listeners */
	void SetPurchaseList(const TArray<FPurchasedItem>& NewPurchases);

	/** Called on the owning client when the bought items are replicated */
	UFUNCTION()
	void OnRep_Purchases();
};
