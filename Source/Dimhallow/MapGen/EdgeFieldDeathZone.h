#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EdgeFieldDeathZone.generated.h"

/**
 *  Marks the playable area of the map. Its box is the ground players may stand on; everything
 *  outside it is the edge field. A player who stays out there for EdgeDwellTime is crushed by a
 *  giant hand from the sky (AVoidHandStrike). All of it runs on the server.
 *
 *  Place one per map and size its box to the playable ground. The test map Levels/EdgeDeath_test
 *  has the safe half on one side of the box edge and the edge field on the other.
 */
UCLASS(Blueprintable)
class DIMHALLOW_API AEdgeFieldDeathZone : public AActor
{
	GENERATED_BODY()

public:

	/** Constructor */
	AEdgeFieldDeathZone();

	/** Server: counts how long each player has been outside the box and strikes when time runs out */
	virtual void Tick(float DeltaSeconds) override;

	/** How long a player may stay in the edge field before the hand comes for them */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="EdgeField", meta=(ClampMin=0, Units="s"))
	float EdgeDwellTime = 15.0f;

	/** Seconds after a monster lets go of a player (such as the Kidnapper setting them down) before the edge field counts them again.
	 *  While held they are not counted at all */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="EdgeField", meta=(ClampMin=0, Units="s"))
	float HeldGraceTime = 10.0f;

	/** Seconds between checks. Counting every frame would cost more than it is worth */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="EdgeField", meta=(ClampMin=0.05, Units="s"))
	float CheckInterval = 0.25f;

	/** Whether coming back inside clears the count at once. Off: it drains at ReturnDrainRate instead */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="EdgeField")
	bool bResetOnReturn = true;

	/** Seconds drained per second spent back inside, when bResetOnReturn is off */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="EdgeField", meta=(ClampMin=0.01, EditCondition="!bResetOnReturn"))
	float ReturnDrainRate = 1.0f;

	/** Whether the play area is taken from the map's MapGenDirector when the game starts: the box
	 *  moves onto the director and is sized to MapHalfSize minus MapFieldBand, so it ends exactly
	 *  where the reed field begins. On a map with no director the hand-placed box stands as it is */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="EdgeField")
	bool bSizeFromMapGenDirector = true;

	/** Whether height is ignored, so only the ground footprint of the box counts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="EdgeField")
	bool bIgnoreHeight = true;

	/** Whether the hand kills outright. Off: it only downs the player, who can still be revived */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="EdgeField")
	bool bKillOutright = true;

	/** The thing in the sky cries out this long before the hand comes, so a player who hears it
	 *  still has time to walk back in. The hand itself gives no warning where it will land */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="EdgeField", meta=(ClampMin=0, Units="s"))
	float WarningLeadTime = 7.0f;

	/** Cry that warns a player they have been out there too long. Heard by everyone, on no fixed
	 *  spot of its own: give the sound asset attenuation settings to make it fade with distance */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="EdgeField")
	TObjectPtr<class USoundBase> WarningSound;

	/** How loud the cry is. It has to carry over the wind, so it is turned up past the asset's own level */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="EdgeField", meta=(ClampMin=0, ClampMax=10))
	float WarningVolume = 3.0f;

	/** Wind that rises as soon as a player steps into the edge field, and dies down when they come
	 *  back in. Each machine plays it for its own player only, so nobody hears another's wind */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="EdgeField")
	TObjectPtr<class USoundBase> EdgeWindSound;

	/** Seconds the wind takes to rise and to die down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="EdgeField", meta=(ClampMin=0, Units="s"))
	float WindFadeTime = 1.5f;

	/** Hand actor spawned on the victim. Leave unset to use AVoidHandStrike itself */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="EdgeField")
	TSubclassOf<class AVoidHandStrike> HandClass;

	/** Returns whether a world point lies inside the playable area */
	UFUNCTION(BlueprintPure, Category="EdgeField")
	bool IsInsidePlayArea(const FVector& Point) const;

	/** Returns the seconds a player has spent in the edge field, or 0 when they are inside */
	UFUNCTION(BlueprintPure, Category="EdgeField")
	float GetEdgeDwellSeconds(const class ADimhallowCharacter* Character) const;

	/** Returns the seconds a player has left before the hand comes, or a negative value when they are safe */
	UFUNCTION(BlueprintPure, Category="EdgeField")
	float GetEdgeDwellRemaining(const class ADimhallowCharacter* Character) const;

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** The playable area. Players outside it are in the edge field */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="EdgeField")
	TObjectPtr<class UBoxComponent> PlayArea;

	/** Seconds each player has spent in the edge field. Server only */
	TMap<TWeakObjectPtr<class ADimhallowCharacter>, float> EdgeDwell;

	/** Players a hand is on its way to, and that hand, so only one comes per player at a time. Server only */
	TMap<TWeakObjectPtr<class ADimhallowCharacter>, TWeakObjectPtr<class AVoidHandStrike>> Struck;

	/** Players already warned on this trip out, so the cry goes up once. Server only */
	TSet<TWeakObjectPtr<class ADimhallowCharacter>> Warned;

	/** Every machine: sends the cry up from where the player stands */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastWarningCry(FVector Where);

	/** The wind, kept alive between trips out so it can simply fade in and out */
	UPROPERTY(Transient)
	TObjectPtr<class UAudioComponent> WindAudio;

	/** Whether the wind is up on this machine */
	bool bWindPlaying = false;

	/** Raises or drops the wind for whoever is playing on this machine. Cosmetic, so it reads the
	 *  local player's own position instead of waiting on the server */
	void UpdateLocalWind();

	/** Puts the box over the generated map, so the numbers live in one place: the director's */
	void SizeFromDirector();

	/** Server: sends a hand down on this player */
	void StrikeOnServer(class ADimhallowCharacter* Character);

	/** Whether this player should be counted at all (alive, playing, not held by a monster or just let go) */
	bool IsCountable(const class ADimhallowCharacter* Character) const;

	/** World time each player was last seen held by a monster, for HeldGraceTime. Every machine keeps its own */
	mutable TMap<TWeakObjectPtr<const class ADimhallowCharacter>, double> LastHeldTime;
};
