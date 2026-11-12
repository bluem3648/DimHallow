#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "gogamesoPlayerState.generated.h"

class AItemBase;

DECLARE_MULTICAST_DELEGATE(FPurchasesChangedDelegate);

/** What the field map shows for a player */
UENUM()
enum class EFieldMapPlayerStatus : uint8
{
	/** No pawn on the map, such as while loading or in the lobby */
	Hidden,
	/** Up and moving */
	Standing,
	/** Down, waiting for a medkit */
	Downed,
	/** Left through the exit */
	Escaped
};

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

	/** Called on the server and on every client when the bought items change */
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

	/** Server: takes back bought items of a kind, such as one sold back in the lobby. Returns false if there were not that many */
	bool RemovePurchase(TSubclassOf<AItemBase> ItemClass, int32 Count = 1);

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

	/** Constructor */
	AgogamesoPlayerState();

	/** Where the field map draws this player. Sent to everyone a few times a second, even when the pawn is too far away to be sent itself */
	FVector GetMapLocation() const { return MapLocation; }

	/** Which way this player faces on the field map, in degrees */
	float GetMapYaw() const { return MapYaw * (360.0f / 256.0f); }

	/** What the field map shows for this player */
	EFieldMapPlayerStatus GetMapStatus() const { return MapStatus; }

	/** Number beside this player on the field map, 1 to 4 in the order players joined, or 0 if unknown */
	int32 GetMapNumber() const;

protected:

	/** Server: how often the map position is refreshed from the pawn */
	UPROPERTY(EditDefaultsOnly, Category="Field Map", meta = (ClampMin = 0.05, Units = "s"))
	float MapUpdateInterval = 0.25f;

	/** Last map position, facing and state taken from the pawn */
	UPROPERTY(Replicated) FVector_NetQuantize MapLocation = FVector::ZeroVector;
	UPROPERTY(Replicated) uint8 MapYaw = 0;
	UPROPERTY(Replicated) EFieldMapPlayerStatus MapStatus = EFieldMapPlayerStatus::Hidden;

	/** Server: copies the pawn's position, facing and state into the map values */
	void UpdateMapPosition();

	FTimerHandle MapUpdateTimer;

	/** Server: starts refreshing the map position */
	virtual void BeginPlay() override;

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
