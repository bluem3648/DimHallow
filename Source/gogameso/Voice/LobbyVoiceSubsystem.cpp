#include "Voice/LobbyVoiceSubsystem.h"
#include "Voice/VoiceTalker.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Multiplayer/PlayerOptions.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/VoiceConfig.h"

void ULobbyVoiceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ThisClass::Tick), 0.25f);
}

void ULobbyVoiceSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	RemoveAll();

	Super::Deinitialize();
}

bool ULobbyVoiceSubsystem::Tick(float DeltaTime)
{
	const UWorld* World = GetWorld();
	const auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>();
	const AGameStateBase* State = World ? World->GetGameState() : nullptr;

	// 게임 맵에서는 캐릭터의 음성 컴포넌트가 맡으므로, 방(로비)에 있을 때만 다룹니다.
	if (!State || !Sessions || !Sessions->IsLobbyWorld() || !Sessions->IsInRoom() || World->GetNetMode() == NM_DedicatedServer)
	{
		RemoveAll();
		return true;
	}

	const APlayerController* LocalController = GetGameInstance()->GetFirstLocalPlayerController();
	const APlayerState* LocalPlayer = LocalController ? LocalController->PlayerState : nullptr;

	// players who left take their talker with them
	for (auto It = Talkers.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || !It.Value().Talker.IsValid())
		{
			if (UVoiceTalker* Talker = It.Value().Talker.Get()) Talker->DestroyComponent();
			It.RemoveCurrent();
		}
	}

	for (APlayerState* Player : State->PlayerArray)
	{
		// voice is matched to players by their online id, and we never hear our own voice
		if (!Player || Player == LocalPlayer || !Player->GetUniqueId().IsValid())
		{
			continue;
		}

		FLobbyTalker& Entry = Talkers.FindOrAdd(Player);

		if (!Entry.Talker.IsValid())
		{
			// no attenuation and nothing to attach to, so the voice plays the same everywhere in the room as before
			UVoiceTalker* Talker = NewObject<UVoiceTalker>(Player);
			Talker->OnTalkingBeginNative.AddUObject(this, &ThisClass::HandleTalkingBegin, TWeakObjectPtr<APlayerState>(Player));
			Talker->RegisterComponent();
			Entry.Talker = Talker;
		}

		// the engine keeps one talker per player, so take the player back if another talker claimed them
		if (UVOIPStatics::GetVOIPTalkerForPlayer(Player->GetUniqueId()) != Entry.Talker.Get())
		{
			Entry.Talker->RegisterWithPlayerState(Player);
		}

		if (UAudioComponent* Audio = Entry.Audio.Get())
		{
			Audio->SetVolumeMultiplier(UPlayerOptions::GetPlayerVoicePlaybackVolume(Player));
		}
	}

	return true;
}

void ULobbyVoiceSubsystem::HandleTalkingBegin(UAudioComponent* AudioComponent, TWeakObjectPtr<APlayerState> Player)
{
	if (FLobbyTalker* Entry = Talkers.Find(Player))
	{
		Entry->Audio = AudioComponent;
	}

	if (AudioComponent)
	{
		UPlayerOptions::UseVoiceSoundClass(AudioComponent);
		AudioComponent->SetVolumeMultiplier(UPlayerOptions::GetPlayerVoicePlaybackVolume(Player.Get()));
	}
}

void ULobbyVoiceSubsystem::RemoveAll()
{
	for (auto& Pair : Talkers)
	{
		if (UVoiceTalker* Talker = Pair.Value.Talker.Get())
		{
			Talker->DestroyComponent();
		}
	}

	Talkers.Empty();
}
