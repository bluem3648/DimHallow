#include "Voice/VoiceChatComponent.h"
#include "Monster/HealthComponent.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Interfaces/VoiceInterface.h"
#include "Net/UnrealNetwork.h"
#include "Net/VoiceConfig.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "Sound/SoundAttenuation.h"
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
		Talker = NewObject<UVOIPTalker>(GetOwner());
		Talker->RegisterComponent();

		// play the voice from the character, fading out with distance
		Talker->Settings.ComponentToAttachTo = GetOwner()->GetRootComponent();
		Talker->Settings.AttenuationSettings = GetAttenuation();
	}

	// the engine keeps one talker per player, and the talker on a player's old character drops ours from it when it goes away
	if (UVOIPStatics::GetVOIPTalkerForPlayer(PlayerState->GetUniqueId()) != Talker)
	{
		Talker->RegisterWithPlayerState(PlayerState);
	}
}

bool UVoiceChatComponent::IsLocalPlayerTalking() const
{
	const APawn* Pawn = GetOwner<APawn>();
	const APlayerController* PlayerController = Pawn->GetController<APlayerController>();
	const ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;

	if (!LocalPlayer)
	{
		return false;
	}

	IOnlineSubsystem* Subsystem = Online::GetSubsystem(GetWorld());
	IOnlineVoicePtr Voice = Subsystem ? Subsystem->GetVoiceInterface() : nullptr;

	return Voice.IsValid() && Voice->IsLocalPlayerTalking(LocalPlayer->GetControllerId());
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

void UVoiceChatComponent::OnRep_Talking()
{
	OnTalkingChanged.Broadcast(bTalking);
}
