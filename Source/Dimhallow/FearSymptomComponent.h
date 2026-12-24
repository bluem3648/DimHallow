#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FearComponent.h"
#include "FearSymptomComponent.generated.h"

class AMonsterBase;
class ACharacter;
class UAnimSequenceBase;
class USkeletalMeshComponent;
class USoundAttenuation;

/** One strange motion a frightened player's body may do */
USTRUCT(BlueprintType)
struct FFearMotion
{
	GENERATED_BODY()

	/** The motion, on the player skeleton. Loaded the first time it plays */
	UPROPERTY(EditAnywhere, Category="Fear")
	TSoftObjectPtr<UAnimSequenceBase> Animation;

	/** If true, the motion only takes the upper body while the player walks, so the legs keep walking.
	 *  If false, it takes the whole body even while moving (the body slides along doing it) */
	UPROPERTY(EditAnywhere, Category="Fear")
	bool bUpperBodyWhileMoving = true;

	/** Chance of picking this motion compared with the others */
	UPROPERTY(EditAnywhere, Category="Fear", meta = (ClampMin = 0))
	float Weight = 1.0f;
};

/** Strange motion the server started, replicated so every machine plays it */
USTRUCT()
struct FFearMotionPlay
{
	GENERATED_BODY()

	/** Index in StrangeMotions, or INDEX_NONE */
	UPROPERTY()
	int32 Index = INDEX_NONE;

	/** How long it plays */
	UPROPERTY()
	float Duration = 0.0f;

	/** Server time it started */
	UPROPERTY()
	float StartTime = 0.0f;

	/** Bumped each time, so the same motion twice in a row still starts again */
	UPROPERTY()
	uint8 Serial = 0;
};
class USoundBase;

/**
 *  Shows a frightened player's abnormal behaviors, picked by UFearComponent on the server.
 *  Hallucinations and teammates turning into monsters happen on the player's own screen only. A wrong-way walk moves the real
 *  character, so the others see it. A scream is heard by the others and by monsters (and by the player too if set).
 *  The voice mimic lives in UVoiceMimicComponent
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class DIMHALLOW_API UFearSymptomComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	/** Constructor */
	UFearSymptomComponent();

	/** Server: shows Symptom. Returns false if this component doesn't show that one */
	bool Start(EFearSymptom Symptom);

	/** Development only: true while a wrong-way walk, a glimpse, phantom steps or a flicker is going on this machine */
	bool IsBusy() const { return WrongWayLeft > 0.0f || Glimpse.IsValid() || PhantomStepsLeft > 0 || FlickerLeft > 0.0f; }

	/** Puts a strange motion that is playing onto the body's pose. Called by the character after its own pose fixes, on the 3rd person body only */
	void ApplyStrangeMotion(USkeletalMeshComponent* PoseMesh);

	/** Server: plays strange motion Index (or a random one if out of range) */
	UFUNCTION(BlueprintCallable, Category="Fear")
	void StartStrangeMotion(int32 Index);

	/** Name of strange motion Index, or none */
	UFUNCTION(BlueprintPure, Category="Fear")
	FString GetStrangeMotionName() const { return MotionIndex != INDEX_NONE && StrangeMotions.IsValidIndex(MotionIndex) ? StrangeMotions[MotionIndex].Animation.GetAssetName() : FString(); }

protected:

	// ---- Hallucination: a monster glimpsed at the edge of the view, or steps coming up behind ----

	/** Monsters a hallucination may show */
	UPROPERTY(EditAnywhere, Category="Fear|Hallucination")
	TArray<TSubclassOf<AMonsterBase>> HallucinationMonsters;

	/** Chance a hallucination is steps behind the player instead of a glimpsed monster */
	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 0, ClampMax = 1))
	float PhantomStepChance = 0.4f;

	/** Chance a glimpse shows a teammate (or the player's own look when alone) standing still instead of a monster */
	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 0, ClampMax = 1))
	float PlayerGlimpseChance = 0.35f;

	/** Nearest and farthest a glimpsed monster stands */
	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 0, Units = "cm"))
	float GlimpseMinDistance = 700.0f;

	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 0, Units = "cm"))
	float GlimpseMaxDistance = 1400.0f;

	/** How far from the middle of the view a glimpsed monster stands, so it is seen from the corner of the eye */
	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 0, ClampMax = 80, Units = "deg"))
	float GlimpseMinAngle = 15.0f;

	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 0, ClampMax = 80, Units = "deg"))
	float GlimpseMaxAngle = 40.0f;

	/** Longest a glimpsed monster stays */
	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 0.1, Units = "s"))
	float GlimpseMaxTime = 3.0f;

	/** A glimpsed monster vanishes after being looked at this directly for GlimpseLookTime */
	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 1, ClampMax = 45, Units = "deg"))
	float GlimpseLookAngle = 8.0f;

	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 0, Units = "s"))
	float GlimpseLookTime = 0.25f;

	/** A glimpsed monster vanishes when the player comes this near */
	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 0, Units = "cm"))
	float GlimpseVanishDistance = 450.0f;

	/** Faint light on a glimpsed monster, so its shape shows in the dark */
	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 0, Units = "cd"))
	float GlimpseLightIntensity = 3.0f;

	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 0, Units = "cm"))
	float GlimpseLightRadius = 400.0f;

	/** Steps heard behind the player */
	UPROPERTY(EditAnywhere, Category="Fear|Hallucination")
	TArray<TObjectPtr<USoundBase>> PhantomStepSounds;

	/** Fewest and most steps */
	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 1))
	int32 PhantomStepsMin = 4;

	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 1))
	int32 PhantomStepsMax = 7;

	/** Time between steps */
	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 0.1, Units = "s"))
	float PhantomStepInterval = 0.5f;

	/** Distance behind the player of the first and the last step */
	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 0, Units = "cm"))
	float PhantomStepStartDistance = 650.0f;

	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 0, Units = "cm"))
	float PhantomStepEndDistance = 250.0f;

	/** Volume of the steps */
	UPROPERTY(EditAnywhere, Category="Fear|Hallucination", meta = (ClampMin = 0))
	float PhantomStepVolume = 1.0f;

	/** How loud the cry of a hallucinated monster is */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fear|Hallucination", meta = (ClampMin = 0))
	float LookalikeSoundVolume = 0.8f;

	// ---- Scream ----

	/** Screams, one picked at random each time. Loaded the first time they are needed */
	UPROPERTY(EditAnywhere, Category="Fear|Scream")
	TArray<TSoftObjectPtr<USoundBase>> ScreamSounds;

	/** How far players hear the scream. It fades out to silence at this distance */
	UPROPERTY(EditAnywhere, Category="Fear|Scream", meta = (ClampMin = 0, Units = "cm"))
	float ScreamHearRadius = 3500.0f;

	/** How far monsters hear the scream */
	UPROPERTY(EditAnywhere, Category="Fear|Scream", meta = (ClampMin = 0, Units = "cm"))
	float ScreamNoiseRadius = 4000.0f;

	/** Volume of the scream */
	UPROPERTY(EditAnywhere, Category="Fear|Scream", meta = (ClampMin = 0))
	float ScreamVolume = 1.0f;

	/** If true, the screaming player hears it too. Off by default, so they barely notice they are not themselves */
	UPROPERTY(EditAnywhere, Category="Fear|Scream")
	bool bScreamHeardBySelf = false;

	// ---- Wrong way: the body walks off on its own for a moment ----

	/** Shortest and longest the body walks off */
	UPROPERTY(EditAnywhere, Category="Fear|Wrong Way", meta = (ClampMin = 0.1, Units = "s"))
	float WrongWayMinTime = 1.0f;

	UPROPERTY(EditAnywhere, Category="Fear|Wrong Way", meta = (ClampMin = 0.1, Units = "s"))
	float WrongWayMaxTime = 3.0f;

	/** How hard the body pulls, as a share of a full movement input. The player's own input still adds to it */
	UPROPERTY(EditAnywhere, Category="Fear|Wrong Way", meta = (ClampMin = 0, ClampMax = 1))
	float WrongWayStrength = 0.85f;

	/** Most the view drifts round while walking off */
	UPROPERTY(EditAnywhere, Category="Fear|Wrong Way", meta = (ClampMin = 0, Units = "deg"))
	float WrongWayTurn = 35.0f;

	// ---- Teammate as monster: a teammate flickers into a monster on the player's screen ----

	/** Farthest a teammate can be and still flicker */
	UPROPERTY(EditAnywhere, Category="Fear|Teammate As Monster", meta = (ClampMin = 0, Units = "cm"))
	float TeammateMaxDistance = 2500.0f;

	/** Half the width of the view the teammate has to be in */
	UPROPERTY(EditAnywhere, Category="Fear|Teammate As Monster", meta = (ClampMin = 1, ClampMax = 90, Units = "deg"))
	float TeammateViewAngle = 55.0f;

	/** How long the flickering goes on */
	UPROPERTY(EditAnywhere, Category="Fear|Teammate As Monster", meta = (ClampMin = 0.1, Units = "s"))
	float FlickerTime = 3.0f;

	/** Shortest and longest the teammate looks like a monster each time */
	UPROPERTY(EditAnywhere, Category="Fear|Teammate As Monster", meta = (ClampMin = 0.02, Units = "s"))
	float FlickerMonsterMin = 0.12f;

	UPROPERTY(EditAnywhere, Category="Fear|Teammate As Monster", meta = (ClampMin = 0.02, Units = "s"))
	float FlickerMonsterMax = 0.45f;

	/** Shortest and longest the teammate looks like themselves in between */
	UPROPERTY(EditAnywhere, Category="Fear|Teammate As Monster", meta = (ClampMin = 0.02, Units = "s"))
	float FlickerNormalMin = 0.1f;

	UPROPERTY(EditAnywhere, Category="Fear|Teammate As Monster", meta = (ClampMin = 0.02, Units = "s"))
	float FlickerNormalMax = 0.5f;

	// ---- Strange motion: the body does a funny dance or a twisted, broken movement. Others see it, the player doesn't ----

	/** Motions picked from at random */
	UPROPERTY(EditAnywhere, Category="Fear|Strange Motion")
	TArray<FFearMotion> StrangeMotions;

	/** Shortest and longest a motion plays. Shorter motions loop, longer ones are cut */
	UPROPERTY(EditAnywhere, Category="Fear|Strange Motion", meta = (ClampMin = 0.5, Units = "s"))
	float StrangeMotionMinTime = 3.0f;

	UPROPERTY(EditAnywhere, Category="Fear|Strange Motion", meta = (ClampMin = 0.5, Units = "s"))
	float StrangeMotionMaxTime = 6.0f;

	/** Time to blend into and out of a motion */
	UPROPERTY(EditAnywhere, Category="Fear|Strange Motion", meta = (ClampMin = 0, Units = "s"))
	float StrangeMotionBlendTime = 0.25f;

	/** Speed above which the player counts as moving, for motions that keep the legs walking */
	UPROPERTY(EditAnywhere, Category="Fear|Strange Motion", meta = (ClampMin = 0, Units = "cm/s"))
	float StrangeMotionMoveSpeed = 40.0f;

	/** Lowest bone of the upper body, for motions that only take the upper body while walking */
	UPROPERTY(EditAnywhere, Category="Fear|Strange Motion")
	FName StrangeMotionUpperRoot = TEXT("spine_01");

	/** Strange motion the server started last. Replicated rather than multicast so a teammate who comes into view late still sees it */
	UPROPERTY(ReplicatedUsing=OnRep_Motion)
	FFearMotionPlay Motion;

	/** Server time, the same on every machine */
	float GetServerTime() const;

	/** Plays Motion on this machine */
	UFUNCTION()
	void OnRep_Motion();

	/** Replicates Motion */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Hidden copy of the body playing the strange motion, read by ApplyStrangeMotion. Made on first use */
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> MotionPoseMesh;

	/** Strange motion playing on this machine, time left and its whole length, and how much of the upper-body-only blend is on */
	int32 MotionIndex = INDEX_NONE;
	float MotionLeft = 0.0f;
	float MotionTotal = 0.0f;
	float MotionUpperOnly = 0.0f;

	/** Owner: shows a symptom that only this player sees, or that moves their character */
	UFUNCTION(Client, Reliable)
	void ClientStart(EFearSymptom Symptom);

	/** Everyone: plays the scream from the character */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastScream(int32 Index);

	/** Owner to server: a look-alike glimpse appeared (Class or Mate set) or went away (both null), so spectators see it too */
	UFUNCTION(Server, Reliable)
	void ServerShareGlimpse(TSubclassOf<AMonsterBase> Class, ACharacter* Mate, FVector Location, float Yaw);

	/** Everyone: shows or removes the glimpse on the screen of whoever is spectating this player */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastShareGlimpse(TSubclassOf<AMonsterBase> Class, ACharacter* Mate, FVector Location, float Yaw);

	/** Owner to server: the teammate flicker changed. Look 0 ends it, 1 is the teammate, 2 is the monster */
	UFUNCTION(Server, Reliable)
	void ServerShareFlicker(APawn* Teammate, TSubclassOf<AMonsterBase> Class, uint8 Look);

	/** Everyone: mirrors the teammate flicker on the screen of whoever is spectating this player */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastShareFlicker(APawn* Teammate, TSubclassOf<AMonsterBase> Class, uint8 Look);

	/** Owner to server: one phantom step was heard */
	UFUNCTION(Server, Unreliable)
	void ServerShareStep(FVector At, int32 Index);

	/** Everyone: plays the phantom step for whoever is spectating this player */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastShareStep(FVector At, int32 Index);

	/** True on a machine where somebody else is watching this player through their eyes */
	bool IsSpectatedHere() const;

	/** Plays the cry of the kind of monster a hallucination shows, where it stands, for this machine only */
	void PlayLookalikeSound(TSubclassOf<AMonsterBase> Class, const FVector& Location);

	/** Owner: runs whatever is going on */
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Cleans up anything still showing */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Owner: a monster at the edge of the view, or steps behind when none fits */
	void StartHallucination();

	/** Owner: tries to put a look-alike monster where the player can just see it. Returns false if no place fits */
	bool StartGlimpse();

	/** Owner: steps coming up behind */
	void StartPhantomSteps();

	/** Owner: plays the next phantom step */
	void PlayPhantomStep();

	/** Owner: the body starts walking off */
	void StartWrongWay();

	/** Owner: a visible teammate starts flickering into a monster. Falls back to a hallucination when nobody is in view */
	void StartTeammateFlicker();

	/** Owner: turns the flickering teammate into the monster or back */
	void SetTeammateAsMonster(bool bMonster);

	/** Owner: ends the flicker and gives the teammate their look back */
	void StopTeammateFlicker();

	/** Spawns an actor on this machine only that looks like a monster of Class standing idle */
	AActor* SpawnLookalike(TSubclassOf<AMonsterBase> Class, const FTransform& Transform, float& OutHalfHeight, bool bWithLight, const ACharacter* Mate = nullptr);

	/** A player whose look a glimpse borrows: another player at random, or this player when alone */
	ACharacter* PickGlimpseMate() const;

	/** Returns the owner's eye position and view direction on this machine */
	bool GetView(FVector& OutEye, FVector& OutForward) const;

	/** Returns a random monster from HallucinationMonsters */
	TSubclassOf<AMonsterBase> PickMonster() const;

	/** Falloff used for the scream and phantom steps */
	USoundAttenuation* MakeAttenuation(float Radius);

	/** Glimpsed monster on this machine */
	TWeakObjectPtr<AActor> Glimpse;

	/** Time the glimpsed monster has shown, and has been looked at */
	float GlimpseAge = 0.0f;
	float GlimpseLookedAt = 0.0f;

	/** Phantom steps still to come, where they come from, and where they end */
	int32 PhantomStepsLeft = 0;
	int32 PhantomStepsTotal = 0;
	FVector PhantomStepFrom = FVector::ZeroVector;
	FVector PhantomStepTo = FVector::ZeroVector;
	FTimerHandle PhantomStepTimer;

	/** Wrong-way walk: time left, its whole length, the way the body pulls, and how fast the view drifts */
	float WrongWayLeft = 0.0f;
	float WrongWayTotal = 0.0f;
	FVector WrongWayDirection = FVector::ZeroVector;
	float WrongWayTurnRate = 0.0f;

	/** Flicker: the teammate, the look-alike on them, time left in all and in the current look, and whether they look like a monster now */
	TWeakObjectPtr<APawn> FlickerTeammate;
	TWeakObjectPtr<AActor> FlickerMonster;
	TSubclassOf<AMonsterBase> FlickerClass;
	bool bFlickerCried = false;
	float FlickerLeft = 0.0f;
	float FlickerPhaseLeft = 0.0f;
	bool bFlickerShowingMonster = false;

	/** Flicker: the teammate's parts hidden while they look like a monster, and whether each was visible */
	TArray<TPair<TWeakObjectPtr<USceneComponent>, bool>> FlickerHiddenParts;

	/** Falloffs made on demand, by radius */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<USoundAttenuation>> Attenuations;
};
