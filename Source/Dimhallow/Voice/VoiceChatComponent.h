#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Online/CoreOnline.h"
#include "VoiceChatComponent.generated.h"

class IOnlineVoice;
class UAudioComponent;
class USoundAttenuation;
class USoundEffectSourcePresetChain;
class UVoiceTalker;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTalkingChangedDelegate, bool, bTalking);

/**
 *  Proximity voice chat for a player character.
 *  Every machine plays the other players' voices from their characters, fading out with distance.
 *  When the player transmits on a radio, machines whose player carries a radio and is out of earshot
 *  hear the voice everywhere, through a radio effect, instead.
 *  The owning player's machine tells the server when they start and stop talking, and the server lets monsters hear it
 */
UCLASS(ClassGroup=(Voice), meta=(BlueprintSpawnableComponent))
class DIMHALLOW_API UVoiceChatComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	/** How far other players can hear this player's voice. It fades out to silence at this distance */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat", meta = (ClampMin = 0, Units = "cm"))
	float VoiceRadius = 1500.0f;

	/** Optional attenuation for the voice. When set, it replaces the falloff worked out from the voice radius */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat")
	USoundAttenuation* VoiceAttenuation;

	/** How far monsters can hear this player talking at a normal speaking level. Quieter speech carries less far and louder speech further, see below */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat|Monster", meta = (ClampMin = 0, Units = "cm"))
	float NoiseRadius = 2000.0f;

	/** How far monsters can hear a whisper, at WhisperLevel or quieter */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat|Monster", meta = (ClampMin = 0, Units = "cm"))
	float WhisperNoiseRadius = 500.0f;

	/** How far monsters can hear a shout, at ShoutLevel or louder */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat|Monster", meta = (ClampMin = 0, Units = "cm"))
	float ShoutNoiseRadius = 4000.0f;

	/** Microphone level (0 to 1, the same scale as the microphone icon) below which monsters hear nothing at all, so breathing,
	 *  a keyboard or room noise doesn't give the player away even right next to a monster. 0.03 is about -30 dB */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat|Monster", meta = (ClampMin = 0, ClampMax = 1))
	float MinHeardLevel = 0.03f;

	/** Microphone levels (0 to 1, the same scale as the microphone icon) of a whisper, normal speech and a shout.
	 *  The radius blends between WhisperNoiseRadius, NoiseRadius and ShoutNoiseRadius in between */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat|Monster", meta = (ClampMin = 0, ClampMax = 1))
	float WhisperLevel = 0.03f;

	/** Microphone level of normal speech, heard as far as NoiseRadius */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat|Monster", meta = (ClampMin = 0, ClampMax = 1))
	float NormalLevel = 0.1f;

	/** Microphone level of a shout, heard as far as ShoutNoiseRadius */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat|Monster", meta = (ClampMin = 0, ClampMax = 1))
	float ShoutLevel = 0.35f;

	/**
	 *  Loudness of the microphone, in decibels below full scale (0 dB is the loudest it can record), at which the player
	 *  counts as shouting: deer within their ShoutHearRadius run away. Normal speech sits around -20 dB
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat|Monster", meta = (ClampMax = 0))
	float ShoutDecibels = -15.0f;

	/** Time interval between noises reported to monsters while the player keeps talking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat|Monster", meta = (ClampMin = 0.05, Units = "s"))
	float NoiseInterval = 0.5f;

	/** Optional effects for the voice heard over a radio. When set, it replaces the filter and bit crusher below */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat|Radio")
	USoundEffectSourcePresetChain* RadioEffectChain;

	/** Center of the band of frequencies a radio lets through */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat|Radio", meta = (ClampMin = 20, ClampMax = 12000, Units = "Hz"))
	float RadioFilterFrequency = 1500.0f;

	/** How narrow the band a radio lets through is. Higher sounds thinner */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat|Radio", meta = (ClampMin = 0.5, ClampMax = 10))
	float RadioFilterQ = 0.8f;

	/** Sample rate the radio crushes the voice down to. Lower sounds rougher */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat|Radio", meta = (ClampMin = 500, ClampMax = 48000, Units = "Hz"))
	float RadioSampleRate = 8000.0f;

	/** Bit depth the radio crushes the voice down to. Lower sounds noisier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat|Radio", meta = (ClampMin = 1, ClampMax = 24))
	float RadioBitDepth = 8.0f;

	/** Volume of the voice heard over a radio */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat|Radio", meta = (ClampMin = 0))
	float RadioVolume = 1.0f;

	/** Delegate called on every machine when this player starts or stops talking */
	UPROPERTY(BlueprintAssignable, Category="Voice Chat")
	FTalkingChangedDelegate OnTalkingChanged;

protected:

	/** How often to check the talking state, the talker registration and how the voice should be heard */
	static constexpr float UpdateInterval = 0.1f;

	/** If true, this player is talking right now */
	UPROPERTY(ReplicatedUsing="OnRep_Talking")
	bool bTalking = false;

	/** Plays this player's voice. Only exists on machines where someone else controls the character */
	UPROPERTY(Transient)
	UVoiceTalker* Talker;

	/** If true, this machine should hear the voice over a radio */
	bool bOverRadio = false;

	/** Audio component playing the current utterance on this machine */
	TWeakObjectPtr<UAudioComponent> ActiveAudio;

	/** If true, the current utterance started with the radio settings. The engine only applies new settings when an utterance starts */
	bool bActiveOverRadio = false;

	/** Falloff worked out from the voice radius. Created the first time it's needed */
	UPROPERTY(Transient)
	USoundAttenuation* RadiusAttenuation;

	/** Plays the voice everywhere at the same volume. Created the first time it's needed */
	UPROPERTY(Transient)
	USoundAttenuation* RadioAttenuation;

	/** Filter and bit crusher worked out from the radio settings. Created the first time it's needed */
	UPROPERTY(Transient)
	USoundEffectSourcePresetChain* DefaultRadioEffectChain;

	/** No effects. The engine keeps the previous effects when given none, so this clears the radio effect */
	UPROPERTY(Transient)
	USoundEffectSourcePresetChain* EmptyEffectChain;

	/** Timer for checking the talking state and the talker registration */
	FTimerHandle UpdateTimer;

	/** Timer for the next noise reported to monsters while talking */
	FTimerHandle NoiseTimer;

	/** Server: loudest microphone level since the last noise reported to monsters, or negative if none arrived */
	float PeakVoiceLevel = -1.0f;

	/** Server: level used for the last noise, reused when no new level arrived in time */
	float LastVoiceLevel = -1.0f;

	/** If true, the voice engine reports that this machine's player is talking into their microphone */
	bool bLocalVoiceTalking = false;

	/** Voice interface we listen to for this machine's player talking */
	TWeakPtr<IOnlineVoice, ESPMode::ThreadSafe> TalkingStateVoice;

	/** Handle of our talking state listener on the voice interface */
	FDelegateHandle TalkingStateHandle;

public:

	/** Constructor */
	UVoiceChatComponent();

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Returns true if this player is talking right now */
	UFUNCTION(BlueprintPure, Category="Voice Chat")
	bool IsTalking() const { return bTalking; }

	/** Returns the distance falloff of this player's voice, also used when the character repeats what they said */
	USoundAttenuation* GetVoiceAttenuation() { return GetAttenuation(); }

	/** Returns true if this machine hears the player over a radio right now */
	UFUNCTION(BlueprintPure, Category="Voice Chat")
	bool IsHeardOverRadio() const { return bOverRadio; }

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Checks the talking state on the owning machine, and keeps the talker up to date on the others */
	void Update();

	/** Creates the talker for the owner's player, or registers it again if the engine dropped it */
	void UpdateTalker();

	/** Switches between the proximity and radio voice when needed, and sets the volume of the current utterance */
	void UpdateRadio();

	/** Returns true if this machine's player should hear the owner over a radio */
	bool ShouldHearOverRadio() const;

	/** Gives the talker the settings for the proximity or radio voice. They take effect when the next utterance starts */
	void ApplyTalkerSettings();

	/** Remembers the audio component and settings of a new utterance */
	void OnTalkingBegin(UAudioComponent* AudioComponent);

	/** Returns true if the local player controlling the owner is talking into their microphone */
	bool IsLocalPlayerTalking() const;

	/** Returns true if this machine's player must not hear the owner: the owner is dead and this player is still in the round */
	bool IsSilencedForListener() const;

	/** Starts listening to the voice interface for this machine's player talking, or again if the interface changed */
	void BindTalkingState();

	/** Stops listening to the voice interface */
	void UnbindTalkingState();

	/** Called by the voice interface when any player starts or stops talking */
	void OnTalkingStateChanged(FUniqueNetIdRef TalkerId, bool bIsTalking);

	/** Changes the talking state, and starts or stops reporting noise to monsters on the server */
	void SetTalking(bool bNewTalking);

	/** Tells the server the owning player started or stopped talking */
	UFUNCTION(Server, Reliable)
	void ServerSetTalking(bool bNewTalking);

	/** Tells the server how loud the owning player's microphone is while they talk. Unreliable: a lost one is replaced 0.1 s later */
	UFUNCTION(Server, Unreliable)
	void ServerSetVoiceLevel(float Level);

	/** Server: remembers the loudest level heard since the last noise reported to monsters */
	void AddVoiceLevel(float Level);

public:

	/** Server, development only: hears the microphone at Level (0..1) right away, as if the player just spoke that loud */
	void DebugHearVoice(float Level) { AddVoiceLevel(Level); ReportNoise(); }

protected:

	/** Monster hearing radius for a microphone level, or NoiseRadius when the level isn't known */
	float GetNoiseRadiusForLevel(float Level) const;

	/** Lets monsters hear the player talking, as far as the loudest speech since the last report carries */
	void ReportNoise();

	/** Returns true if the owner is alive */
	bool CanMakeNoise() const;

	/** Returns the attenuation for the proximity voice */
	USoundAttenuation* GetAttenuation();

	/** Returns the attenuation for the radio voice */
	USoundAttenuation* GetRadioAttenuation();

	/** Returns the effects for the radio voice */
	USoundEffectSourcePresetChain* GetRadioEffectChain();

	/** Returns the effect chain with no effects */
	USoundEffectSourcePresetChain* GetEmptyEffectChain();

	/** Called on clients when the talking state is replicated */
	UFUNCTION()
	void OnRep_Talking();
};
