#include "Voice/VoiceChatComponent.h"
#include "Voice/VoiceTalker.h"
#include "Items/RadioItem.h"
#include "Inventory/InventoryComponent.h"
#include "Monster/HealthComponent.h"
#include "DimhallowCharacter.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Monster/ShotFearMonster.h"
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

		// 말하는 동안 마이크 크기를 서버에 알려서, 작게 말하면 괴물에게 가까이서만, 크게 말하면 멀리서도 들리게 합니다
		const float Level = bTalking ? UPlayerOptionsSubsystem::GetMicrophoneLevel(this) : -1.0f;

		if (Level >= 0.0f)
		{
			if (Pawn->HasAuthority())
			{
				AddVoiceLevel(Level);
			}
			else
			{
				ServerSetVoiceLevel(Level);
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
		const float Volume = bActiveOverRadio != bOverRadio || IsSilencedForListener() ? 0.0f : (bActiveOverRadio ? RadioVolume : 1.0f);
		// the volume this player picked for the speaker in the Tab menu, applied while they keep talking
		Audio->SetVolumeMultiplier(Volume * UPlayerOptions::GetPlayerVoicePlaybackVolume(GetOwner<APawn>()->GetPlayerState()));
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
		// the game volume leaves voices alone
		UPlayerOptions::UseVoiceSoundClass(AudioComponent);
		const APawn* Pawn = GetOwner<APawn>();
		AudioComponent->SetVolumeMultiplier(IsSilencedForListener() ? 0.0f
			: (bActiveOverRadio ? RadioVolume : 1.0f) * UPlayerOptions::GetPlayerVoicePlaybackVolume(Pawn ? Pawn->GetPlayerState() : nullptr));
	}
}

bool UVoiceChatComponent::IsSilencedForListener() const
{
	// 죽은 사람의 목소리는 아직 살아서 뛰는 사람에게 들리지 않습니다. 같이 죽었거나 탈출해서 관전하는 사람끼리는 들립니다.
	const ADimhallowCharacter* Speaker = GetOwner<ADimhallowCharacter>();
	if (!Speaker || !Speaker->IsDead()) return false;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const ADimhallowCharacter* Listener = PC ? Cast<ADimhallowCharacter>(PC->GetPawn()) : nullptr;
	return !Listener || (!Listener->IsDead() && !Listener->HasEscaped());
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
			// the first noise waits a moment for the first microphone level, so a whisper isn't heard as normal speech
			PeakVoiceLevel = LastVoiceLevel = -1.0f;
			GetWorld()->GetTimerManager().SetTimer(NoiseTimer, this, &UVoiceChatComponent::ReportNoise, NoiseInterval, true, FMath::Min(0.2f, NoiseInterval));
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

void UVoiceChatComponent::ServerSetVoiceLevel_Implementation(float Level)
{
	AddVoiceLevel(Level);
}

void UVoiceChatComponent::AddVoiceLevel(float Level)
{
	// the client sends any number, so keep it on the microphone's scale
	PeakVoiceLevel = FMath::Max(PeakVoiceLevel, FMath::Clamp(Level, 0.0f, 1.0f));
}

float UVoiceChatComponent::GetNoiseRadiusForLevel(float Level) const
{
	// without a microphone level (no voice capture to read) every speech counts as normal
	if (Level < 0.0f)
	{
		return NoiseRadius;
	}

	// 속삭임 ~ 보통 ~ 고함 사이를 선형으로 이어서 반경을 정합니다
	if (Level <= NormalLevel)
	{
		return FMath::GetMappedRangeValueClamped(FVector2f(WhisperLevel, FMath::Max(NormalLevel, WhisperLevel + KINDA_SMALL_NUMBER)),
			FVector2f(WhisperNoiseRadius, NoiseRadius), Level);
	}

	return FMath::GetMappedRangeValueClamped(FVector2f(NormalLevel, FMath::Max(ShoutLevel, NormalLevel + KINDA_SMALL_NUMBER)),
		FVector2f(NoiseRadius, ShoutNoiseRadius), Level);
}

void UVoiceChatComponent::ReportNoise()
{
	// a lost level update keeps the last one heard
	const float Level = PeakVoiceLevel >= 0.0f ? PeakVoiceLevel : LastVoiceLevel;
	LastVoiceLevel = Level;
	PeakVoiceLevel = -1.0f;

	// too quiet to hear, like breathing or a keyboard. An unknown level (no voice capture to read) still counts as speech
	if (!CanMakeNoise() || (Level >= 0.0f && Level < MinHeardLevel))
	{
		return;
	}

	if (USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
	{
		// 강화한 무전기로 송신하는 동안은 괴물에게 목소리가 덜 들립니다
		float Scale = 1.0f;
		const ADimhallowCharacter* Speaker = Cast<ADimhallowCharacter>(GetOwner());
		const ARadioItem* Radio = Speaker && Speaker->GetInventory() ? Cast<ARadioItem>(Speaker->GetInventory()->GetEquippedItem()) : nullptr;
		if (Radio && Radio->IsTransmitting()) Scale = Radio->GetTransmitNoiseScale();
		Subsystem->ReportSound(GetOwner()->GetActorLocation(), GetNoiseRadiusForLevel(Level) * Scale, GetOwner(), EMonsterSoundKind::Voice,
			Level > 0.0f ? 20.0f * FMath::LogX(10.0f, Level) : 1.0f);
	}

	// 일정 데시벨을 넘게 크게 소리치면 근처 사슴이 놀라 도망갑니다
	if (Level > 0.0f && 20.0f * FMath::LogX(10.0f, Level) >= ShoutDecibels)
	{
		AShotFearMonster::ScareByShout(GetWorld(), GetOwner());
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
