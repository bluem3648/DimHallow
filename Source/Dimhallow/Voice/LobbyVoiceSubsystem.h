#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LobbyVoiceSubsystem.generated.h"

class APlayerState;
class UAudioComponent;
class UVoiceTalker;

/**
 *  Plays the other players' voices in the room (lobby) at the volume picked for each of them.
 *  In the game map each character's UVoiceChatComponent does this. The lobby characters have none,
 *  so this gives every other player a talker of their own while the player is in the room
 */
UCLASS()
class DIMHALLOW_API ULobbyVoiceSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	/** Starts following the room's players */
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Removes the talkers and stops following */
	virtual void Deinitialize() override;

private:

	/** One other player's voice in the room */
	struct FLobbyTalker
	{
		/** Plays the player's voice on this machine */
		TWeakObjectPtr<UVoiceTalker> Talker;

		/** Audio component of the player's current utterance */
		TWeakObjectPtr<UAudioComponent> Audio;
	};

	/** Adds and removes talkers as players come and go, and keeps each voice at its volume */
	bool Tick(float DeltaTime);

	/** Remembers the audio component that plays a player's utterance */
	void HandleTalkingBegin(UAudioComponent* AudioComponent, TWeakObjectPtr<APlayerState> Player);

	/** Destroys every talker made for the room */
	void RemoveAll();

	/** Talkers by the player they play */
	TMap<TWeakObjectPtr<APlayerState>, FLobbyTalker> Talkers;

	/** Handle for the regular update */
	FTSTicker::FDelegateHandle TickHandle;
};
