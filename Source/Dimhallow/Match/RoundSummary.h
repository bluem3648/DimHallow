#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RoundSummary.generated.h"

/** How one teammate ended the round, for the results screen. */
USTRUCT(BlueprintType)
struct FRoundSummaryPlayer
{
	GENERATED_BODY()
	/** Name shown on the results screen. */
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") FString Name;
	/** Whether this player rode out of the map; downed otherwise. */
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") bool bEscaped = false;
	/** Whether this row is the player who receives the summary. */
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") bool bSelf = false;
};

/** What the server tells each player about the round that just ended, shown again once everyone is back in the lobby. */
USTRUCT(BlueprintType)
struct FRoundSummary
{
	GENERATED_BODY()
	/** Whether the team won the round. */
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") bool bVictory = false;
	/** Every player who was in the round, in join order. */
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") TArray<FRoundSummaryPlayer> Players;
	/** Seconds from the end of loading to the result. */
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") int32 DurationSeconds = 0;
	/** Generators that were running when the round ended, and how many the map had. */
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") int32 GeneratorsPowered = 0;
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") int32 GeneratorsTotal = 0;
	/** Goods put into the sell hopper, and what they were worth together. */
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") int32 ItemsSold = 0;
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") int32 SoldValue = 0;
	/** Money the room got for winning: the base reward and a share for each player who escaped. Zero for a lost round. */
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") int32 VictoryReward = 0;
	/** Money sales and commissions paid into the room during the round. It went in as it was earned. */
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") int32 SaleReward = 0;
	/** The quota and how much of it is filled after this round. A lost round adds nothing */
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") int32 Quota = 0;
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") int32 QuotaProgress = 0;
	/** Rounds used for that quota, this one included, and how many the team has */
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") int32 QuotaRoundsPlayed = 0;
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") int32 QuotaRounds = 0;
	/** Whether this was the quota's last round and it was filled, so the next one starts */
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") bool bQuotaFilled = false;
	/** Quota the next round plays for */
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") int32 NextQuota = 0;
	/** Whether the quota's rounds ran out, so the room started over from the beginning */
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") bool bRoomWiped = false;
	/** Room money after the round was settled. */
	UPROPERTY(BlueprintReadOnly, Category="Round|Results") int32 RoomMoney = 0;
};

/**
 *  Keeps the last round's summary on this machine across the trip back to the lobby,
 *  so the lobby can show the results once loading ends
 */
UCLASS()
class DIMHALLOW_API URoundSummarySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	/** Stores the summary the server sent at the end of the round. */
	void SetPending(const FRoundSummary& Summary);
	/** Hands over the summary once and forgets it. False when there is none or it is too old to belong to this return. */
	bool TakePending(FRoundSummary& OutSummary);

	/** A summary older than this is dropped, for example after leaving to the title and joining a lobby much later. */
	UPROPERTY(EditAnywhere, Category="Round|Results", meta = (ClampMin = 10, Units = "s")) float MaxPendingAge = 180.0f;

private:
	FRoundSummary Pending;
	bool bHasPending = false;
	double ReceivedAt = 0;
};
