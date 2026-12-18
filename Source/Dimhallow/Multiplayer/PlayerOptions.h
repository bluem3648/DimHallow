#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "InputCoreTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "AudioMixerBlueprintLibrary.h"
#include "PlayerOptions.generated.h"

class IVoiceCapture;
class USoundBase;
class USoundClass;
struct FEndLoadPackageContext;

/** Groups of game sounds the settings turn up and down by themselves, each on top of the master volume */
enum class EGameSoundCategory : uint8
{
	/** Monsters: their steps, calls, attacks and executions */
	Monster,
	/** Players, items, weapons and things players work: steps, shots, pick-ups, generators, the lift */
	Effects,
	/** Background of the world: forest, wind, the running generators, radio static */
	Ambient,
	/** Menus: the title music and button sounds */
	Menu,
	Count
};

/**
 *  Sound and control options the player picks in the settings, saved to GameUserSettings.ini.
 *  Read and changed through the class default object
 */
UCLASS(Config=GameUserSettings)
class DIMHALLOW_API UPlayerOptions : public UObject
{
	GENERATED_BODY()

public:

	/** Lowest and highest values the settings offer */
	static constexpr float MinVolume = 0.0f;
	static constexpr float MaxVolume = 1.0f;
	static constexpr float MinMicrophoneGain = 0.0f;
	static constexpr float MaxMicrophoneGain = 2.0f;
	static constexpr float MinAimSensitivity = 0.1f;
	static constexpr float MaxAimSensitivity = 3.0f;
	static constexpr float MinBrightness = 0.5f;
	static constexpr float MaxBrightness = 1.5f;
	static constexpr float MinFieldOfView = 70.0f;
	static constexpr float MaxFieldOfView = 110.0f;
	static constexpr float MinPlayerVoiceVolume = 0.0f;
	static constexpr float MaxPlayerVoiceVolume = 3.0f;
	static constexpr float MinVoiceVolume = 0.0f;
	static constexpr float MaxVoiceVolume = 2.0f;

	/** What the microphone volume is multiplied by before it is sent, so 100% is as loud as the old 200% top. Headset microphones came through far too quietly */
	static constexpr float MicrophoneBaseGain = 2.0f;

	/** What each player's voice volume is multiplied by when it plays, so 100% is as loud as the old 300% top */
	static constexpr float VoicePlaybackBaseGain = 3.0f;

	/**
	 * Microphone level, before the microphone gain, from which the voice counts as speech and is sent.
	 * Divided by the microphone gain, so raising the gain lets a quiet microphone through
	 */
	static constexpr float VoiceDetectionThreshold = 0.025f;

	/** Scene brightness, as a multiplier on the camera exposure. 1 leaves the level's exposure, lower is darker and higher is brighter */
	UPROPERTY(Config)
	float Brightness = 1.0f;

	/** Horizontal field of view of the player's camera, in degrees */
	UPROPERTY(Config)
	float FieldOfView = 90.0f;

	/** Volume of each other player's voice, by their online id. Players not listed play at 1 */
	UPROPERTY(Config)
	TMap<FString, float> PlayerVoiceVolumes;

	/** Volume of every sound in the game except the other players' voices */
	UPROPERTY(Config)
	float MasterVolume = 1.0f;

	/** Volume of the other players' voices, on top of each player's own volume. Not changed by MasterVolume */
	UPROPERTY(Config)
	float VoiceVolume = 1.0f;

	/** Volume of the monsters' sounds, on top of MasterVolume */
	UPROPERTY(Config)
	float MonsterVolume = 1.0f;

	/** Volume of the players', items' and machines' sounds, on top of MasterVolume */
	UPROPERTY(Config)
	float EffectsVolume = 1.0f;

	/** Volume of the background sounds of the world, on top of MasterVolume */
	UPROPERTY(Config)
	float AmbientVolume = 1.0f;

	/** Volume of the title music and button sounds, on top of MasterVolume */
	UPROPERTY(Config)
	float MenuVolume = 1.0f;

	/** How much the player's own microphone is amplified before it is sent. 1 leaves it as recorded */
	UPROPERTY(Config)
	float MicrophoneGain = 1.0f;

	/** Name of the microphone to record from. Empty for the system's default recording device */
	UPROPERTY(Config)
	FString MicrophoneDevice;

	/** Set to send the player's voice only while the push-to-talk key is held. Otherwise the microphone is always open */
	UPROPERTY(Config)
	bool bPushToTalk = false;

	/** Key held to talk when push-to-talk is on */
	UPROPERTY(Config)
	FKey PushToTalkKey = EKeys::V;

	/** Id of the speakers or headphones to play sound on. Empty for the system's default playback device */
	UPROPERTY(Config)
	FString SpeakerDeviceId;

	/** Multiplier on mouse and gamepad look speed */
	UPROPERTY(Config)
	float AimSensitivity = 1.0f;

	/** Set to show the HUD (health and stamina, prompts, the lobby bars). Menus and screen effects show either way */
	UPROPERTY(Config)
	bool bShowHUD = true;

	/** Set to draw the monsters on the field map */
	UPROPERTY(Config)
	bool bShowMapMonsters = true;

	/** Set to let a frightened character repeat sentences this player said, heard by the others.
	 *  The sentences are kept in memory only while the game runs. Off keeps no recording at all */
	UPROPERTY(Config)
	bool bAllowVoiceMimic = true;

	/** Options shared by the whole game */
	static UPlayerOptions* Get() { return GetMutableDefault<UPlayerOptions>(); }

	/** Writes the options to GameUserSettings.ini right away, so they are kept even if the game doesn't close normally */
	void Save();

	/** Volume picked for a player's voice, 1 when none has been picked */
	static float GetPlayerVoiceVolume(const class APlayerState* Player);

	/** Volume a player's voice actually plays at: the picked volume times VoicePlaybackBaseGain */
	static float GetPlayerVoicePlaybackVolume(const class APlayerState* Player);

	/** Sound class the voices play in, kept apart from the one MasterVolume turns down */
	static class USoundClass* GetVoiceSoundClass();

	/** Moves a voice that has started playing into the voice sound class, so MasterVolume leaves it alone */
	static void UseVoiceSoundClass(class UAudioComponent* VoiceAudio);

	/** Sets a player's voice volume. Saved by the caller once the player stops adjusting it */
	static void SetPlayerVoiceVolume(const class APlayerState* Player, float Volume);

	/** The picked volume of a sound category, before MasterVolume */
	float& GetCategoryVolume(EGameSoundCategory Category);

	/** Sound class a category plays in. Made at run time, with no parent, so its volume is set to MasterVolume times the category's */
	static USoundClass* GetCategorySoundClass(EGameSoundCategory Category);

	/** Moves a sound into its category's class, worked out from where the asset is. Engine sounds and the voices are left alone */
	static void SortSound(USoundBase* Sound);

	/** Sorts every sound loaded so far */
	static void SortLoadedSounds();

	/** Gives every sorted sound back the class it had, so the editor's sounds are unchanged after playing */
	static void RestoreSoundClasses();
};

/**
 *  Applies the player's sound options while the game runs.
 *  The engine recreates its microphone capture and audio devices on its own, so the options are checked again regularly
 */
UCLASS()
class DIMHALLOW_API UPlayerOptionsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	/** Silences every game sound, or gives them their volumes back. Voice chat plays in its own class and is always left alone */
	void SetGameSoundCut(bool bCut);

	/** Starts applying the saved options */
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Stops applying the options */
	virtual void Deinitialize() override;

	/** Applies changed options right away instead of waiting for the next check */
	void ApplyNow();

	/** Names of the microphones connected to this computer, the system default first */
	static TArray<FString> GetMicrophoneDevices();

	/** How loud the player's microphone is right now, from 0 for silence. -1 while voice chat hasn't been set up */
	static float GetMicrophoneLevel(const UObject* WorldContext);

	/** Whether voice chat is recording the player's microphone right now */
	static bool IsMicrophoneRecording(const UObject* WorldContext);

	/** The engine's capture of this player's microphone that voice chat sends from, or null while voice chat hasn't been set up */
	static TSharedPtr<class IVoiceCapture> GetVoiceCapture(const UObject* WorldContext);

private:

	/** Applies any option that differs from what was last applied */
	bool Tick(float DeltaTime);

	/** Sets the volume of the game's sounds, which every sound but the voices plays in */
	void ApplyVolume();

	/** Game sounds are silenced for the moment, voice chat is not */
	bool bGameSoundCut = false;

	/** Points the voice chat's microphone capture at the chosen device */
	void ApplyMicrophoneDevice();

	/** Switches sound to the chosen speakers */
	void ApplySpeakerDevice();

	/** Puts the brightness modifier on this computer's camera, and keeps the display gamma at the engine's */
	void ApplyBrightness();

	/** Sets the field of view of the local player's camera */
	void ApplyFieldOfView();

	/** Called by the engine when a speaker switch has been tried */
	UFUNCTION()
	void HandleSpeakerSwapped(const FSwapAudioOutputResult& Result);

#if WITH_EDITOR
	/** Sorts the sounds in packages that just finished loading, before anything can play them. The engine only tells builds with the editor */
	void HandlePackagesLoaded(const FEndLoadPackageContext& Context);

	/** Handle for HandlePackagesLoaded */
	FDelegateHandle PackagesLoadedHandle;
#endif

	/** Handle for the regular check */
	FTSTicker::FDelegateHandle TickHandle;

	/** World the device volume was last reset in. A new world resets it, since a camera fade can leave the device silent */
	TWeakObjectPtr<UWorld> AppliedVolumeWorld;

	/** Microphone capture and device last applied, so a capture the engine recreates gets the device again */
	TWeakPtr<IVoiceCapture> AppliedCapture;
	FString AppliedMicrophoneDevice;

	/** Speaker device last requested. Unset until the first request */
	TOptional<FString> AppliedSpeakerDeviceId;

	/** The engine's display gamma before the brightness option changed it */
	float BaseDisplayGamma = 2.2f;
};
