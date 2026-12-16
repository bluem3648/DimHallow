#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FearComponent.generated.h"

class ADimhallowCharacter;

/**
 *  A player's hidden sanity, from MaxSanity (calm) down to zero. Server only; the owner gets a copy for later use.
 *  Drops by a set amount on seeing a monster or a teammate being executed, and little by little in the dark.
 *  Comes back little by little in the map's own light (not flashlights or flares) or near a playing music box, and by a set amount from a sedative.
 *  Nothing happens at low sanity yet: only the value is kept
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class DIMHALLOW_API UFearComponent : public UActorComponent
{
	GENERATED_BODY()
	friend class FFearTest;

public:

	/** Constructor */
	UFearComponent();

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Returns sanity, MaxSanity when calm and zero at its worst. On clients only the owner's own is up to date */
	UFUNCTION(BlueprintPure, Category="Fear")
	float GetSanity() const { return Sanity; }

	/** Returns sanity from 0 to 1 */
	UFUNCTION(BlueprintPure, Category="Fear")
	float GetSanityRatio() const { return MaxSanity > 0.0f ? Sanity / MaxSanity : 0.0f; }

	/** Server: adds Amount (negative to take away) and logs Reason */
	void ChangeSanity(float Amount, const TCHAR* Reason);

	/** Server: called when Victim is grabbed for an execution. Everyone else who can see it loses WitnessLoss */
	static void NotifyExecution(ADimhallowCharacter* Victim);

	/** Amount a sedative gives back */
	float GetSedativeRecovery() const { return SedativeRecovery; }

	/** Development only: whether the last check found the owner lit and near a music box */
	bool WasLit() const { return bLastLit; }
	bool WasNearMusic() const { return bLastNearMusic; }

protected:

	/** Sanity when calm, and at the start of every round */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear", meta = (ClampMin = 1))
	float MaxSanity = 100.0f;

	/** Time between server checks of what the player sees and where they stand */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear", meta = (ClampMin = 0.1, ClampMax = 2, Units = "s"))
	float CheckInterval = 0.5f;

	/** Lost on first seeing a monster */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Monster", meta = (ClampMin = 0))
	float SeeMonsterLoss = 8.0f;

	/** Farthest a monster can be and still frighten when seen */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Monster", meta = (ClampMin = 0, Units = "cm"))
	float SeeMonsterDistance = 3000.0f;

	/** Half the width of the view a monster has to be in */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Monster", meta = (ClampMin = 1, ClampMax = 90, Units = "deg"))
	float SeeMonsterAngle = 40.0f;

	/** Time before seeing the same monster frightens again */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Monster", meta = (ClampMin = 0, Units = "s"))
	float SeeMonsterCooldown = 20.0f;

	/** Lost on seeing a teammate grabbed for an execution */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Witness", meta = (ClampMin = 0))
	float WitnessLoss = 20.0f;

	/** Farthest a teammate's execution can be and still be seen */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Witness", meta = (ClampMin = 0, Units = "cm"))
	float WitnessDistance = 3000.0f;

	/** Half the width of the view the execution has to be in */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Witness", meta = (ClampMin = 1, ClampMax = 90, Units = "deg"))
	float WitnessAngle = 60.0f;

	/** Lost every second in the dark. Item light (flashlights, flares), anyone's, does not count */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Light", meta = (ClampMin = 0))
	float DarkLossPerSecond = 0.1f;

	/** Gained every second in light that belongs to the map, such as a lamp or a running generator */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Light", meta = (ClampMin = 0))
	float LightRecoveryPerSecond = 1.0f;

	/** Gained every second while a music box plays within MusicHearRadius */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Music Box", meta = (ClampMin = 0))
	float MusicRecoveryPerSecond = 2.0f;

	/** How near a playing music box has to be to calm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Music Box", meta = (ClampMin = 0, Units = "cm"))
	float MusicHearRadius = 1500.0f;

	/** Given back at once by a sedative */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Sedative", meta = (ClampMin = 0))
	float SedativeRecovery = 40.0f;

	/** Current sanity. Only the owner needs it */
	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Fear")
	float Sanity = 100.0f;

	/** Server world time each monster last frightened this player */
	TMap<TWeakObjectPtr<AActor>, double> LastSeenMonsters;

	/** What the last check found, for the debug readout */
	bool bLastLit = false;
	bool bLastNearMusic = false;

	/** Runs the checks */
	FTimerHandle CheckTimer;

	/** Starts the checks on the server */
	virtual void BeginPlay() override;

	/** Stops the checks */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Server: looks for monsters, light and music around the player */
	void Check();

	/** Returns true if Point is in front of the owner's eyes within HalfAngle and Distance, with nothing in between */
	bool CanSee(const FVector& Point, float Distance, float HalfAngle, const AActor* Target) const;

	/** Returns true if a light that is not an item (lamps, generators) shines on them */
	bool IsLitByOthers() const;

	/** Returns how strongly the best music box playing within MusicHearRadius calms (its upgrade), or 0 when none plays nearby */
	float GetNearMusicScale() const;
};
