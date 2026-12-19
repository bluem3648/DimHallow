#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SoundSourceComponent.generated.h"

class UAudioComponent;
class USoundBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSoundSourcePlayingChangedDelegate, bool, bPlaying);

/**
 *  Marks its owner as a noise that keeps playing while it's turned on, such as a music box.
 *  Monsters within the radius hear it for as long as it plays. Sound passes through walls.
 *  One-off noises don't need this component: pass them to USoundSourceSubsystem::ReportSound instead
 */
UCLASS(ClassGroup=(Monster), meta=(BlueprintSpawnableComponent))
class DIMHALLOW_API USoundSourceComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	/** How far the sound carries */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sound Source", meta = (ClampMin = 0, Units = "cm"))
	float Radius = 1500.0f;

	/**
	 *  If true, sound-reactive monsters within the radius lose their aggression for as long as this plays, instead of coming for it.
	 *  They start hunting noises again once it stops or they leave the radius
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sound Source")
	bool bCalmsMonsters = false;

	/** Sound players hear while this plays. Use a looping sound. It fades out to silence at the radius */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sound Source")
	USoundBase* Sound;

	/** Volume of the sound players hear */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sound Source", meta = (ClampMin = 0))
	float SoundVolume = 1.0f;

	/** If true, draws the range monsters hear this sound in. Monster.ShowSoundSources 1 draws it for every sound source */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sound Source")
	bool bShowDebug = false;

protected:

	/** If true, the sound is playing. Set it here to have the sound playing from the start. Synced to all players */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing="OnRep_Playing", Category="Sound Source")
	bool bPlaying = false;

	/** Plays the sound players hear. Created the first time it's needed */
	UPROPERTY(Transient)
	UAudioComponent* AudioComponent;

public:

	/** Delegate called on every machine when the sound starts or stops playing */
	UPROPERTY(BlueprintAssignable, Category="Sound Source")
	FSoundSourcePlayingChangedDelegate OnPlayingChanged;

public:

	/** Constructor */
	USoundSourceComponent();

	/** Draws debug info */
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Called on clients when the playing state is replicated */
	UFUNCTION()
	void OnRep_Playing();

	/** Starts or stops the sound players hear to match the playing state */
	void UpdateAudio();

public:

	/** Starts or stops the sound. Only has an effect on the server */
	UFUNCTION(BlueprintCallable, Category="Sound Source")
	void SetPlaying(bool bNewPlaying);

	/** Returns true if the sound is playing */
	UFUNCTION(BlueprintPure, Category="Sound Source")
	bool IsPlaying() const { return bPlaying; }

	/** Returns the world location the sound comes from */
	UFUNCTION(BlueprintPure, Category="Sound Source")
	FVector GetSourceLocation() const;

	/** Returns true if the point is close enough to hear the sound. Doesn't check whether it's playing */
	UFUNCTION(BlueprintPure, Category="Sound Source")
	bool IsPointInRange(const FVector& Point) const;
};
