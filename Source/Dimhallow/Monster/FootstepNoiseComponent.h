#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "FootstepNoiseComponent.generated.h"

class UAudioComponent;
class USoundBase;
class ACharacter;

/** The steps heard on one kind of ground, and how to recognise that ground */
USTRUCT(BlueprintType)
struct FFootstepSurfaceSounds
{
	GENERATED_BODY()

	/** Name of the ground, matched against the Physical Surface name set in Project Settings > Physics */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise")
	FName Surface;

	/** Single steps, one picked at random each step */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise")
	TArray<TObjectPtr<USoundBase>> Sounds;

	/** Words in a material or physical material name that mean this ground, for floors with no Physical Surface set */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise")
	TArray<FString> Keywords;
};

/**
 *  Makes its owner's footsteps as it moves along the ground, sounding like the ground underfoot, and a thud when it lands.
 *  Running footsteps are loud: every machine plays the sound, and the server reports the noise to monsters.
 *  Walking footsteps are quiet: players hear them, but monsters are never told about them
 */
UCLASS(ClassGroup=(Monster), meta=(BlueprintSpawnableComponent))
class DIMHALLOW_API UFootstepNoiseComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	/** Slowest ground speed that counts as running, which monsters can hear. Set it between the walk and sprint speeds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0, Units = "cm/s"))
	float MinSpeed = 400.0f;

	/** How far the running footsteps carry, for monsters and players alike */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0, Units = "cm"))
	float NoiseRadius = 3000.0f;

	/** Time interval between footsteps while running */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0.05, Units = "s"))
	float NoiseInterval = 0.4f;

	/** Steps for each kind of ground */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise")
	TArray<FFootstepSurfaceSounds> SurfaceSounds;

	/** Ground of SurfaceSounds heard when nothing underfoot, under it or before it was recognised. The first ground if no ground has this name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise")
	FName DefaultSurface = TEXT("Stone");

	/** How many unknown things underfoot (stumps, props) are looked through to find the ground beneath them */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0, ClampMax = 8))
	int32 UnknownGroundLayers = 3;

	/** How far below an unknown thing underfoot the ground beneath it is looked for */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0, Units = "cm"))
	float UnknownGroundSeeThrough = 300.0f;

	/** Ground of SurfaceSounds heard on the map's landscape (the forest floor) when nothing else marks it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise")
	FName LandscapeSurface = TEXT("Dirt");

	/** Ground of SurfaceSounds heard in the reed field outside the play area (the edge field's band) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise")
	FName EdgeFieldSurface = TEXT("Grass");

	/** Played on each running footstep if there are no surface sounds. It fades out to silence at the noise radius */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise")
	USoundBase* FootstepSound;

	/** Volume of the running footstep sound */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0))
	float SoundVolume = 0.55f;

	/** Slowest ground speed that makes walking footsteps. Anything slower is silent */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise|Walk", meta = (ClampMin = 0, Units = "cm/s"))
	float WalkMinSpeed = 50.0f;

	/** How far players can hear the walking footsteps. Monsters never hear them */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise|Walk", meta = (ClampMin = 0, Units = "cm"))
	float WalkSoundRadius = 800.0f;

	/** Time interval between footsteps while walking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise|Walk", meta = (ClampMin = 0.05, Units = "s"))
	float WalkInterval = 0.6f;

	/** Played on each walking footstep if there are no surface sounds. It fades out to silence at the walk sound radius */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise|Walk")
	USoundBase* WalkSound;

	/** Volume of the walking footstep sound */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise|Walk", meta = (ClampMin = 0))
	float WalkSoundVolume = 0.55f;

	/** How far the pitch of each footstep strays from normal, so they don't all sound the same. 0.1 is 10% up or down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0, ClampMax = 0.5))
	float PitchVariation = 0.1f;

	/** Volume of the step heard on landing from a jump or a fall, louder than a running step */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise|Landing", meta = (ClampMin = 0))
	float LandingVolume = 1.4f;

	/** Shortest fall that makes a landing sound, so stepping off a kerb stays quiet */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise|Landing", meta = (ClampMin = 0, Units = "s"))
	float LandingMinAirTime = 0.25f;

	/** How far below the feet to look for the ground's kind */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0, Units = "cm"))
	float GroundTraceDepth = 40.0f;

	/** Kind of ground under the owner right now, as the name of its entry in SurfaceSounds */
	UFUNCTION(BlueprintPure, Category="Footstep Noise")
	FName GetGroundSurface() const;

protected:

	/** How often to check whether the owner has started moving while it's making no footsteps */
	static constexpr float IdleCheckInterval = 0.1f;

	/** Timer for the next footstep */
	FTimerHandle NoiseTimer;

	/** Local time the owner left the ground, for the landing */
	float FallStartTime = -1.0f;

public:

	/** Constructor */
	UFootstepNoiseComponent();

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Makes a running or walking footstep if the owner is moving fast enough, then schedules the next one */
	void ReportFootstep();

	/** Returns true if the owner is alive and on the ground */
	bool CanMakeFootsteps() const;

	/** Plays one step for the ground underfoot, or the given fallback sound */
	void PlayStep(USoundBase* Fallback, float Radius, float Volume);

	/** Picks the entry of SurfaceSounds for the ground underfoot */
	const FFootstepSurfaceSounds* FindGround() const;

	/** The entry of SurfaceSounds for ground nothing is known about: DefaultSurface, or the first */
	const FFootstepSurfaceSounds* GetDefaultGround() const;

	/** The entry of SurfaceSounds with this name, or null */
	const FFootstepSurfaceSounds* FindSurface(FName Name) const;

	/** The entry of SurfaceSounds the hit floor is recognised as, or null when nothing marks it */
	const FFootstepSurfaceSounds* ClassifyGround(const FHitResult& Hit) const;

	/** The last ground recognised underfoot, heard on unknown things with no known ground under them */
	mutable FName LastKnownSurface;

	/** The edge field on this map, found once. Its play area tells where the reed field starts */
	mutable TWeakObjectPtr<class AEdgeFieldDeathZone> EdgeField;

	/** If true, the edge field has been looked for */
	mutable bool bLookedForEdgeField = false;

	/** Thud on landing, and remembers when the owner left the ground */
	UFUNCTION()
	void OnMovementModeChanged(ACharacter* Character, EMovementMode PrevMovementMode, uint8 PreviousCustomMode);
};
