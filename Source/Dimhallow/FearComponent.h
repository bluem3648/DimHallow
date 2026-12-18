#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FearComponent.generated.h"

class ADimhallowCharacter;

/** Abnormal behaviors of a frightened player, from mildest to worst */
UENUM(BlueprintType)
enum class EFearSymptom : uint8
{
	/** The character says again, out loud, something the player said earlier. Only the others hear it */
	VoiceMimic,
	/** The player sees or hears things that aren't there */
	Hallucination,
	/** The character screams */
	Scream,
	/** The character walks off the wrong way for a moment */
	WrongWay,
	/** The character moves strangely */
	StrangeMotion,
	/** Teammates flicker into monsters in the player's eyes */
	TeammateAsMonster,
};

/** When an abnormal behavior can happen */
USTRUCT(BlueprintType)
struct FFearSymptomRule
{
	GENERATED_BODY()

	/** The behavior */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Symptoms")
	EFearSymptom Symptom = EFearSymptom::VoiceMimic;

	/** Fear (0 calm to 100 at its worst) from which it can happen */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Symptoms", meta = (ClampMin = 0, ClampMax = 100))
	float MinFear = 50.0f;

	/** How likely it is picked compared to the others that can happen */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Symptoms", meta = (ClampMin = 0))
	float Weight = 1.0f;
};

/**
 *  A player's hidden fear, from zero (calm) up to MaxFear. Server only; the owner gets a copy for later use.
 *  Rises by a set amount on seeing a monster or a teammate being executed, and little by little in the dark.
 *  Falls little by little in the map's own light (not flashlights or flares) or near a playing music box, and by a set amount from a sedative.
 *  From the first symptom's fear on, an abnormal behavior happens now and then,
 *  more often the more frightened the player is. Worse behaviors join in at higher fear, the milder ones keep happening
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

	/** Returns fear from 0 (calm) to 1 (at its worst). On clients only the owner's own is up to date */
	UFUNCTION(BlueprintPure, Category="Fear")
	float GetFearRatio() const { return MaxFear > 0.0f ? FearLevel / MaxFear : 0.0f; }

	/** Server: adds Amount to fear (negative to calm down) and logs Reason */
	void ChangeFear(float Amount, const TCHAR* Reason);

	/** Server: called when Victim is grabbed for an execution. Everyone else who can see it gains WitnessFear */
	static void NotifyExecution(ADimhallowCharacter* Victim);

	/** Server: called when a monster dies. The killer loses KillFearRelief, and everyone else who sees it KillWitnessRelief */
	static void NotifyMonsterKilled(AActor* Monster, AController* Killer);

	/** Returns fear on a 0 to 100 scale, 0 when calm and 100 at its worst. Symptom thresholds use this scale */
	UFUNCTION(BlueprintPure, Category="Fear")
	float GetFear() const { return GetFearRatio() * 100.0f; }

	/** Server: makes the owner show Symptom now. Returns false if it isn't made yet */
	bool StartSymptom(EFearSymptom Symptom);

	/** Returns true if Symptom is made and can be shown */
	static bool IsSymptomAvailable(EFearSymptom Symptom);

	/** Fear a sedative takes away */
	float GetSedativeRecovery() const { return SedativeRecovery; }

	/** Development only: whether the last check found the owner lit and near a music box */
	bool WasLit() const { return bLastLit; }
	bool WasNearMusic() const { return bLastNearMusic; }

protected:

	/** Fear at its worst. Every round starts at zero */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear", meta = (ClampMin = 1))
	float MaxFear = 100.0f;

	/** Each round every player gets a random sensitivity between these for each thing that frightens: the dark, seeing a monster,
	 *  seeing a teammate executed. Each is picked on its own, so one player may crack in the dark yet stand monsters well, and
	 *  another the other way round. The rise is multiplied by it (1 = as set below). Calming down is not. Nobody is told theirs */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear", meta = (ClampMin = 0.1, ClampMax = 3))
	float SensitivityMin = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear", meta = (ClampMin = 0.1, ClampMax = 3))
	float SensitivityMax = 1.5f;

	/** Time between server checks of what the player sees and where they stand */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear", meta = (ClampMin = 0.1, ClampMax = 2, Units = "s"))
	float CheckInterval = 0.5f;

	/** Gained on first seeing a monster */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Monster", meta = (ClampMin = 0))
	float SeeMonsterFear = 8.0f;

	/** Farthest a monster can be and still frighten when seen */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Monster", meta = (ClampMin = 0, Units = "cm"))
	float SeeMonsterDistance = 3000.0f;

	/** Half the width of the view a monster has to be in */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Monster", meta = (ClampMin = 1, ClampMax = 90, Units = "deg"))
	float SeeMonsterAngle = 40.0f;

	/** Time before seeing the same monster frightens again */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Monster", meta = (ClampMin = 0, Units = "s"))
	float SeeMonsterCooldown = 20.0f;

	/** Every rise in fear, from any cause, is scaled by this. Below 1 makes everybody calmer */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear", meta = (ClampMin = 0))
	float FearGainScale = 0.7f;

	/** Taken away from the player who lands the killing blow on a monster */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Relief", meta = (ClampMin = 0))
	float KillFearRelief = 15.0f;

	/** Taken away from every other player who sees a monster die */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Relief", meta = (ClampMin = 0))
	float KillWitnessRelief = 8.0f;

	/** Gained on seeing a teammate grabbed for an execution */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Witness", meta = (ClampMin = 0))
	float WitnessFear = 20.0f;

	/** Farthest a teammate's execution can be and still be seen */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Witness", meta = (ClampMin = 0, Units = "cm"))
	float WitnessDistance = 3000.0f;

	/** Half the width of the view the execution has to be in */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Witness", meta = (ClampMin = 1, ClampMax = 90, Units = "deg"))
	float WitnessAngle = 60.0f;

	/** Gained every second in the dark. Item light (flashlights, flares), anyone's, does not count */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Light", meta = (ClampMin = 0))
	float DarkFearPerSecond = 0.1f;

	/** Taken away every second in light that belongs to the map, such as a lamp or a running generator */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Light", meta = (ClampMin = 0))
	float LightRecoveryPerSecond = 1.0f;

	/** Taken away every second inside a shelter, lit or not. Darkness never adds fear there */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Shelter", meta = (ClampMin = 0))
	float ShelterRecoveryPerSecond = 1.0f;

	/** Taken away every second while a music box plays within MusicHearRadius */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Music Box", meta = (ClampMin = 0))
	float MusicRecoveryPerSecond = 2.0f;

	/** How near a playing music box has to be to calm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Music Box", meta = (ClampMin = 0, Units = "cm"))
	float MusicHearRadius = 1500.0f;

	/** Taken away at once by a sedative */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Sedative", meta = (ClampMin = 0))
	float SedativeRecovery = 40.0f;

	/** Abnormal behaviors and the fear each starts at */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Symptoms")
	TArray<FFearSymptomRule> Symptoms;

	/** Average time between behaviors at the first symptom's fear */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Symptoms", meta = (ClampMin = 1, Units = "s"))
	float SymptomIntervalCalmest = 90.0f;

	/** Average time between behaviors at fear 100 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Symptoms", meta = (ClampMin = 1, Units = "s"))
	float SymptomIntervalWorst = 25.0f;

	/** How far each wait may stray from the average, as a fraction of it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Symptoms", meta = (ClampMin = 0, ClampMax = 0.9))
	float SymptomIntervalJitter = 0.33f;

	/** Wait before the first behavior once fear reaches the first symptom, picked between these */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Symptoms", meta = (ClampMin = 0, Units = "s"))
	float FirstSymptomDelayMin = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Symptoms", meta = (ClampMin = 0, Units = "s"))
	float FirstSymptomDelayMax = 45.0f;

	/** Server world time of the next behavior, or negative while fear is below the first symptom */
	double NextSymptomTime = -1.0;

	/** This round's sensitivity to the dark, to seeing a monster and to seeing an execution, picked on the server at the start */
	float DarkSensitivity = 1.0f;
	float MonsterSensitivity = 1.0f;
	float WitnessSensitivity = 1.0f;

	/** Last behavior shown, so the same one doesn't come twice in a row while others can happen */
	TOptional<EFearSymptom> LastSymptom;

	/** Server: picks and shows a behavior that the current fear allows */
	void ShowRandomSymptom();

	/** Server: when fear allows behaviors, shows one whenever its time comes */
	void UpdateSymptoms();

	/** Owner, development only: draws fear on screen */
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Current fear, 0 to MaxFear. Only the owner needs it */
	UPROPERTY(Replicated, VisibleInstanceOnly, Category="Fear")
	float FearLevel = 0.0f;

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
