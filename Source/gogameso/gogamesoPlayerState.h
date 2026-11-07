#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "gogamesoPlayerState.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMoneyChangedDelegate, int32, NewMoney);

/**
 *  Player state that keeps the player's own money.
 *  Money only changes on the server and is replicated to the owning player.
 *  It is carried over seamless travel, so it stays the same between the lobby and the game map
 */
UCLASS()
class GOGAMESO_API AgogamesoPlayerState : public APlayerState
{
	GENERATED_BODY()
	friend class FVendingMachineTest;

public:

	/** Money a player has when they first join. Kept high for testing until earning money is added */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Money", meta = (ClampMin = 0))
	int32 StartingMoney = 10000;

	/** Called on the server and the owning client when the money changes */
	UPROPERTY(BlueprintAssignable, Category="Money")
	FMoneyChangedDelegate OnMoneyChanged;

protected:

	/** Money the player can spend. Only the server changes it */
	UPROPERTY(ReplicatedUsing = OnRep_Money)
	int32 Money = 0;

public:

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: gives a newly joined player the starting money. Seamless travel then copies the old amount over it */
	virtual void PostInitializeComponents() override;

	/** Returns the money the player can spend */
	UFUNCTION(BlueprintPure, Category="Money")
	int32 GetMoney() const { return Money; }

	/** Returns true if the player has at least this much money */
	bool CanAfford(int32 Amount) const { return Amount >= 0 && Money >= Amount; }

	/** Server: takes the money if the player has enough. Returns false and changes nothing otherwise */
	bool TrySpendMoney(int32 Amount);

	/** Server: gives the player money, such as a reward */
	void AddMoney(int32 Amount);

protected:

	/** Carries the money to the new player state on seamless travel */
	virtual void CopyProperties(APlayerState* PlayerState) override;

	/** Takes the money back from an older player state of the same player */
	virtual void OverrideWith(APlayerState* PlayerState) override;

	/** Server: sets the money and tells listeners */
	void SetMoney(int32 NewMoney);

	/** Called on the owning client when the money is replicated */
	UFUNCTION()
	void OnRep_Money();
};
