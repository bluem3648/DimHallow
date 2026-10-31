#include "Voice/VoiceChatComponent.h"
#include "Voice/VoiceTalker.h"
#include "Items/RadioItem.h"
#include "Monster/HealthComponent.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Multiplayer/PlayerOptions.h"
#include "Components/AudioComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Interfaces/VoiceInterface.h"
#include "Net/UnrealNetwork.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundEffectSource.h"
#include "SourceEffects/SourceEffectBitCrusher.h"
#include "SourceEffects/SourceEffectFilter.h"
#include "TimerManager.h"

UVoiceChatComponent::UVoiceChatComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	SetIsReplicatedByDefault(true);
}

void UVoiceChatComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// the owning machine already knows whether its own player is talking
	DOREPLIFETIME_CONDITION(UVoiceChatComponent, bTalking, COND_SkipOwner);
}

void UVoiceChatComponent::BeginPlay()
{
	Super::BeginPlay();

	// the controller and player state can arrive after the character on clients, so keep checking instead of setting up once
	GetWorld()->GetTimerManager().SetTimer(UpdateTimer, this, &UVoiceChatComponent::Update, UpdateInterval, true);
}

void UVoiceChatComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(UpdateTimer);
	GetWorld()->GetTimerManager().ClearTimer(NoiseTimer);

	UnbindTalkingState();

	if (Talker)
	{
		Talker->DestroyComponent();
		Talker = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void UVoiceChatComponent::Update()
{
	const APawn* Pawn = GetOwner<APawn>();

	if (!Pawn)
	{
		return;
	}

	if (Pawn->IsLocallyControlled())
	{
		// we never hear our own voice. The talker may have been made before the controller arrived
		if (Talker)
		{
			Talker->DestroyComponent();
			Talker = nullptr;
		}

		BindTalkingState();

		const bool bNowTalking = IsLocalPlayerTalking();

		if (bNowTalking != bTalking)
		{
			SetTalking(bNowTalking);

			if (!Pawn->HasAuthority())
			{
				ServerSetTalking(bNowTalking);
			}
		}
	}
	else if (GetNetMode() != NM_DedicatedServer)
	{
		UpdateTalker();
		UpdateRadio();
	}
}

void UVoiceChatComponent::UpdateTalker()
{
	const APawn* Pawn = GetOwner<APawn>();
	APlayerState* PlayerState = Pawn->GetPlayerState();

	// voice is matched to players by their online id
	if (!PlayerState || !PlayerState->GetUniqueId().IsValid())
	{
		return;
	}

	if (!Talker)
	{
		Talker = NewObject<UVoiceTalker>(GetOwner());
		Talker->OnTalkingBeginNative.AddUObject(this, &UVoiceChatComponent::OnTalkingBegin);
		Talker->RegisterComponent();

		ApplyTalkerSettings();
	}

	// the engine keeps one talker per player, and the talker on a player's old character drops ours from it when it goes away
	if (UVOIPStatics::GetVOIPTalkerForPlayer(PlayerState->GetUniqueId()) != Talker)
	{
		Talker->RegisterWithPlayerState(PlayerState);
	}
}

void UVoiceChatComponent::UpdateRadio()
{
	if (!Talker)
	{
		return;
	}

	const bool bShouldHearOverRadio = ShouldHearOverRadio();

	if (bShouldHearOverRadio != bOverRadio)
	{
		bOverRadio = bShouldHearOverRadio;
		ApplyTalkerSettings();
	}

	if (UAudioComponent* Audio = ActiveAudio.Get())
	{
		// an utterance that started the other way can't be switched, so silence the rest of it.
		// This also stops a voice that started over the radio from carrying on everywhere after the transmission ends
		const float Volume = bActiveOverRadio != bOverRadio ? 0.0f : (bActiveOverRadio ? RadioVolume : 1.0f);
		// the volume this player picked for the speaker in the Tab menu, applied while they keep talking
		Audio->SetVolumeMultiplier(Volume * UPlayerOptions::GetPlayerVoiceVolume(GetOwner<APawn>()->GetPlayerState()));
	}
}

bool UVoiceChatComponent::ShouldHearOverRadio() const
{
	const APawn* Speaker = GetOwner<APawn>();

	if (!ARadioItem::IsPawnTransmitting(Speaker))
	{
		return false;
	}

	// only a player carrying a radio picks up the transmission
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	const APawn* Listener = PlayerController ? PlayerController->GetPawn() : nullptr;

	if (!ARadioItem::DoesPawnCarryRadio(Listener))
	{
		return false;
	}

	// players close enough hear the voice itself
	return FVector::DistSquared(Listener->GetActorLocation(), Speaker->GetActorLocation()) > FMath::Square(VoiceRadius);
}

void UVoiceChatComponent::ApplyTalkerSettings()
{
	// the engine only replaces the attenuation and effects when given new ones, so both voices always set both
	Talker->Settings.ComponentToAttachTo = GetOwner()->GetRootComponent();
	Talker->Settings.AttenuationSettings = bOverRadio ? GetRadioAttenuation() : GetAttenuation();
	Talker->Settings.SourceEffectChain = bOverRadio ? GetRadioEffectChain() : GetEmptyEffectChain();
}

void UVoiceChatComponent::OnTalkingBegin(UAudioComponent* AudioComponent)
{
	ActiveAudio = AudioComponent;
	bActiveOverRadio = bOverRadio;

	if (AudioComponent)
	{
		const APawn* Pawn = GetOwner<APawn>();
		AudioComponent->SetVolumeMultiplier((bActiveOverRadio ? RadioVolume : 1.0f) * UPlayerOptions::GetPlayerVoiceVolume(Pawn ? Pawn->GetPlayerState() : nullptr));
	}
}

bool UVoiceChatComponent::IsLocalPlayerTalking() const
{
	// IOnlineVoice::IsLocalPlayerTalking always returns false for the first local player,
	// because the engine tests the ready flags against (LocalUserNum << 1). Use the talking state notifications instead
	return bLocalVoiceTalking;
}

void UVoiceChatComponent::BindTalkingState()
{
	IOnlineSubsystem* Subsystem = Online::GetSubsystem(GetWorld());
	IOnlineVoicePtr Voice = Subsystem ? Subsystem->GetVoiceInterface() : nullptr;

	// already listening to this interface?
	if (!Voice.IsValid() || TalkingStateVoice.Pin() == Voice)
	{
		return;
	}

	UnbindTalkingState();

	TalkingStateHandle = Voice->AddOnPlayerTalkingStateChangedDelegate_Handle(
		FOnPlayerTalkingStateChangedDelegate::CreateUObject(this, &UVoiceChatComponent::OnTalkingStateChanged));
	TalkingStateVoice = Voice;
}

void UVoiceChatComponent::UnbindTalkingState()
{
	if (IOnlineVoicePtr Voice = TalkingStateVoice.Pin())
	{
		Voice->ClearOnPlayerTalkingStateChangedDelegate_Handle(TalkingStateHandle);
	}

	TalkingStateVoice.Reset();
	TalkingStateHandle.Reset();
	bLocalVoiceTalking = false;
}

void UVoiceChatComponent::OnTalkingStateChanged(FUniqueNetIdRef TalkerId, bool bIsTalking)
{
	// the voice interface reports remote players too. Only our own player counts
	const APawn* Pawn = GetOwner<APawn>();
	const APlayerState* PlayerState = Pawn ? Pawn->GetPlayerState() : nullptr;

	if (PlayerState && PlayerState->GetUniqueId().IsValid() && *PlayerState->GetUniqueId() == *TalkerId)
	{
		bLocalVoiceTalking = bIsTalking;
	}
}

void UVoiceChatComponent::SetTalking(bool bNewTalking)
{
	bTalking = bNewTalking;

	// monsters only listen on the server
	if (GetOwner()->HasAuthority())
	{
		if (bTalking)
		{
			ReportNoise();
			GetWorld()->GetTimerManager().SetTimer(NoiseTimer, this, &UVoiceChatComponent::ReportNoise, NoiseInterval, true);
		}
		else
		{
			GetWorld()->GetTimerManager().ClearTimer(NoiseTimer);
		}
	}

	OnTalkingChanged.Broadcast(bTalking);
}

void UVoiceChatComponent::ServerSetTalking_Implementation(bool bNewTalking)
{
	if (bNewTalking != bTalking)
	{
		SetTalking(bNewTalking);
	}
}

void UVoiceChatComponent::ReportNoise()
{
	if (!CanMakeNoise())
	{
		return;
	}

	if (USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
	{
		Subsystem->ReportSound(GetOwner()->GetActorLocation(), NoiseRadius, GetOwner());
	}
}

bool UVoiceChatComponent::CanMakeNoise() const
{
	// the dead make no noise
	const UHealthComponent* Health = GetOwner()->FindComponentByClass<UHealthComponent>();

	return !Health || !Health->IsDead();
}

USoundAttenuation* UVoiceChatComponent::GetAttenuation()
{
	if (VoiceAttenuation)
	{
		return VoiceAttenuation;
	}

	if (!RadiusAttenuation)
	{
		RadiusAttenuation = NewObject<USoundAttenuation>(this);
		RadiusAttenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(VoiceRadius);
	}

	return RadiusAttenuation;
}

USoundAttenuation* UVoiceChatComponent::GetRadioAttenuation()
{
	if (!RadioAttenuation)
	{
		// the voice comes out of the listener's own radio, so it's the same volume wherever the speaker is
		RadioAttenuation = NewObject<USoundAttenuation>(this);
		RadioAttenuation->Attenuation.bAttenuate = false;
		RadioAttenuation->Attenuation.bSpatialize = false;
	}

	return RadioAttenuation;
}

USoundEffectSourcePresetChain* UVoiceChatComponent::GetRadioEffectChain()
{
	if (RadioEffectChain)
	{
		return RadioEffectChain;
	}

	if (!DefaultRadioEffectChain)
	{
		// keep only the middle of the voice, like a small speaker
		USourceEffectFilterPreset* Filter = NewObject<USourceEffectFilterPreset>(this);
		FSourceEffectFilterSettings FilterSettings;
		FilterSettings.FilterType = ESourceEffectFilterType::BandPass;
		FilterSettings.CutoffFrequency = RadioFilterFrequency;
		FilterSettings.FilterQ = RadioFilterQ;
		Filter->SetSettings(FilterSettings);

		// then make it rough and grainy
		USourceEffectBitCrusherPreset* BitCrusher = NewObject<USourceEffectBitCrusherPreset>(this);
		FSourceEffectBitCrusherBaseSettings BitCrusherSettings;
		BitCrusherSettings.SampleRate = RadioSampleRate;
		BitCrusherSettings.BitDepth = RadioBitDepth;
		BitCrusher->SetSettings(BitCrusherSettings);

		DefaultRadioEffectChain = NewObject<USoundEffectSourcePresetChain>(this);

		FSourceEffectChainEntry FilterEntry;
		FilterEntry.Preset = Filter;
		DefaultRadioEffectChain->Chain.Add(FilterEntry);

		FSourceEffectChainEntry BitCrusherEntry;
		BitCrusherEntry.Preset = BitCrusher;
		DefaultRadioEffectChain->Chain.Add(BitCrusherEntry);
	}

	return DefaultRadioEffectChain;
}

USoundEffectSourcePresetChain* UVoiceChatComponent::GetEmptyEffectChain()
{
	if (!EmptyEffectChain)
	{
		EmptyEffectChain = NewObject<USoundEffectSourcePresetChain>(this);
	}

	return EmptyEffectChain;
}

void UVoiceChatComponent::OnRep_Talking()
{
	OnTalkingChanged.Broadcast(bTalking);
}
