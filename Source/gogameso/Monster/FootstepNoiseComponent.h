#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FootstepNoiseComponent.generated.h"

class UAudioComponent;
class USoundBase;

/**
 *  Lets monsters hear its owner's footsteps.
 *  Makes a footstep at a fixed interval for as long as the owner moves along the ground fast enough.
 *  Every machine plays the sound, and the server reports the noise to monsters
 */
UCLASS(ClassGroup=(Monster), meta=(BlueprintSpawnableComponent))
class GOGAMESO_API UFootstepNoiseComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	/** Slowest ground speed that makes noise. Set it between the walk and sprint speeds so only running is heard */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0, Units = "cm/s"))
	float MinSpeed = 400.0f;

	/** How far the footsteps carry */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0, Units = "cm"))
	float NoiseRadius = 1500.0f;

	/** Time interval between noises while moving */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0.05, Units = "s"))
	float NoiseInterval = 0.4f;

	/** Sound players hear on each footstep monsters can hear. It fades out to silence at the noise radius */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise")
	USoundBase* FootstepSound;

	/** Volume of the footstep sound */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0))
	float SoundVolume = 1.0f;

	/** How far the pitch of each footstep strays from normal, so they don't all sound the same. 0.1 is 10% up or down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Footstep Noise", meta = (ClampMin = 0, ClampMax = 0.5))
	float PitchVariation = 0.1f;

protected:

	/** Footstep noise timer */
	FTimerHandle NoiseTimer;

	/** Plays the footstep sound. Created the first time it's needed */
	UPROPERTY(Transient)
	UAudioComponent* AudioComponent;

public:

	/** Constructor */
	UFootstepNoiseComponent();

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Called at a fixed interval. Makes a footstep if the owner is moving fast enough */
	void ReportFootstep();
};
