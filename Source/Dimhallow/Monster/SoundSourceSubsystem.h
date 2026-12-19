#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Sound/SoundAttenuation.h"
#include "SoundSourceSubsystem.generated.h"

class USoundSourceComponent;
class UAudioComponent;
class USoundBase;

/** What made a noise. Monsters hear every kind alike; things that weigh noises differently, such as the well's haunt gauge, read it */
UENUM(BlueprintType)
enum class EMonsterSoundKind : uint8
{
	/** Anything not listed below */
	Other,
	/** A running footstep */
	Footstep,
	/** A moment of voice chat */
	Voice,
	/** A gunshot */
	Gunshot,
	/** A creak of the well crank */
	Creak
};

/** A single noise monsters can hear */
struct FMonsterSound
{
	/** What made the noise */
	EMonsterSoundKind Kind = EMonsterSoundKind::Other;

	/** Where the noise came from */
	FVector Location = FVector::ZeroVector;

	/** How far the noise carries */
	float Radius = 0.0f;

	/** How loud a voice was on the microphone, in decibels (0 is the loudest). Above 0 when not known, as for every other noise */
	float Decibels = 1.0f;

	/** Who made the noise, if anyone. Monsters use it to keep following the same source, and ignore noises made by monsters */
	TWeakObjectPtr<AActor> Instigator;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FSoundReportedDelegate, const FMonsterSound&);

/**
 *  Carries every noise monsters can hear in the world.
 *  One-off noises such as footsteps or a moment of voice chat are passed to ReportSound.
 *  Noises that keep playing, such as a music box, register a USoundSourceComponent instead.
 *  Sound only exists on the server
 */
UCLASS()
class DIMHALLOW_API USoundSourceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

	/** Sound sources currently in play */
	TArray<TWeakObjectPtr<USoundSourceComponent>> SoundSources;

public:

	/** Delegate called on the server for every one-off noise */
	FSoundReportedDelegate OnSoundReported;

public:

	/** Adds a sound source to the registry */
	void RegisterSoundSource(USoundSourceComponent* SoundSource);

	/** Removes a sound source from the registry */
	void UnregisterSoundSource(USoundSourceComponent* SoundSource);

	/** Returns the registered sound sources */
	const TArray<TWeakObjectPtr<USoundSourceComponent>>& GetSoundSources() const { return SoundSources; }

	/**
	 *  Lets monsters within the radius hear a one-off noise. Call it again for as long as the noise goes on,
	 *  for example on every footstep or at a fixed interval while a player is talking.
	 *  Pass the monster as the instigator for noises a monster makes, so other monsters ignore them.
	 *  Does nothing on clients
	 */
	UFUNCTION(BlueprintCallable, Category="Sound Source")
	void ReportSound(const FVector& Location, float Radius, AActor* Instigator = nullptr, EMonsterSoundKind Kind = EMonsterSoundKind::Other, float Decibels = 1.0f);

	/** Returns true if the point is within range of a playing sound source that calms monsters */
	bool IsPointCalmed(const FVector& Point) const;

	/** Turns every sound source that calms monsters on or off. For testing without the music box item. Does nothing on clients */
	void ToggleCalmingSounds();

	/**
	 *  Creates an audio component on the actor that plays the sound in 3D, fading out to silence at the radius
	 *  so players hear it about as far as monsters do. It doesn't start playing by itself.
	 *  Returns null on machines with no audio
	 */
	static UAudioComponent* CreateAudioComponent(AActor* Owner, USoundBase* Sound, float Radius);

	/** Returns 3D attenuation that is full volume close by and fades out to silence at the radius */
	static FSoundAttenuationSettings MakeAttenuation(float Radius);

	/** Returns true if Monster.ShowSoundSources is set */
	static bool ShouldShowDebug();
};
