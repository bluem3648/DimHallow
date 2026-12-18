#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "DimhallowPlayerState.generated.h"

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

/**
 *  Player state with what the field map shows for each player.
 *  The team's money and bought items are not kept here: they belong to the whole room (ARoomBank)
 */
UCLASS()
class DIMHALLOW_API ADimhallowPlayerState : public APlayerState
{
	GENERATED_BODY()

public:

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Constructor */
	ADimhallowPlayerState();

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
};
