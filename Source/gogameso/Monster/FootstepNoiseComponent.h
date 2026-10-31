#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FootstepNoiseComponent.generated.h"

class UAudioComponent;
class USoundBase;

/**
 *  Makes its owner's footsteps as it moves along the ground.
 *  Running footsteps are loud: every machine plays the sound, and the server reports the noise to monsters.
 *  Walking footsteps are quiet: players hear them, but monsters are never told about them
 */
UCLASS(ClassGroup=(Monster), meta=(BlueprintSpawnableComponent))
class GOGAMESO_API UFootstepNoiseComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	/** Slowest ground speed that counts as running, which monsters can hear. Set it between the walk and sprint speeds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0, Units = "cm/s"))
	float MinSpeed = 400.0f;

	/** How far the running footsteps carry, for monsters and players alike */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0, Units = "cm"))
	float NoiseRadius = 1500.0f;

	/** Time interval between footsteps while running */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0.05, Units = "s"))
	float NoiseInterval = 0.4f;

	/** Sound players hear on each running footstep. It fades out to silence at the noise radius */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise")
	USoundBase* FootstepSound;

	/** Volume of the running footstep sound */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0))
	float SoundVolume = 1.0f;

	/** Slowest ground speed that makes walking footsteps. Anything slower is silent */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise|Walk", meta = (ClampMin = 0, Units = "cm/s"))
	float WalkMinSpeed = 50.0f;

	/** How far players can hear the walking footsteps. Monsters never hear them */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise|Walk", meta = (ClampMin = 0, Units = "cm"))
	float WalkSoundRadius = 800.0f;

	/** Time interval between footsteps while walking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise|Walk", meta = (ClampMin = 0.05, Units = "s"))
	float WalkInterval = 0.6f;

	/** Sound players hear on each walking footstep. It fades out to silence at the walk sound radius */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise|Walk")
	USoundBase* WalkSound;

	/** Volume of the walking footstep sound */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise|Walk", meta = (ClampMin = 0))
	float WalkSoundVolume = 1.0f;

	/** How far the pitch of each footstep strays from normal, so they don't all sound the same. 0.1 is 10% up or down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0, ClampMax = 0.5))
	float PitchVariation = 0.1f;

protected:

	/** How often to check whether the owner has started moving while it's making no footsteps */
	static constexpr float IdleCheckInterval = 0.1f;

	/** Timer for the next footstep */
	FTimerHandle NoiseTimer;

	/** Plays the running footstep sound. Created the first time it's needed */
	UPROPERTY(Transient)
	UAudioComponent* AudioComponent;

	/** Plays the walking footstep sound. Created the first time it's needed */
	UPROPERTY(Transient)
	UAudioComponent* WalkAudioComponent;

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

	/** Plays a footstep sound through the given audio component, creating it first if needed */
	void PlayStep(UAudioComponent*& Audio, USoundBase* Sound, float Radius, float Volume);
};
