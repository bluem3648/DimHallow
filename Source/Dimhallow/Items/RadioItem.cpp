#include "Items/RadioItem.h"
#include "Voice/VoiceChatComponent.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "Components/AudioComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"

ARadioItem::ARadioItem()
{
	// 바닥에서 물리로 움직일 때의 무게(무전기)
	ItemMassKg = 1.8f;
	InteractionText = NSLOCTEXT("Item", "PickupRadio", "무전기 줍기");
	DisplayName = NSLOCTEXT("Item", "Radio", "무전기");
	bMetal = true;

	// 송신하는 동안 잡음이 끊기지 않고 반복됩니다.
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultStatic(TEXT("/Game/Audio/Environment/Radio_Static.Radio_Static"));
	if (DefaultStatic.Succeeded()) TransmitLoopSound = DefaultStatic.Object;
	// a beep as a transmission starts; it ends without one
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultStart(TEXT("/Game/Audio/Items/Radio_TransmitStart.Radio_TransmitStart"));
	if (DefaultStart.Succeeded()) TransmitStartSound = DefaultStart.Object;
}

void ARadioItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ARadioItem, bTransmitting);
}

FText ARadioItem::GetSlotLabel() const
{
	return WithShockLabel(bTransmitting
		? FText::Format(NSLOCTEXT("Item", "RadioTransmitting", "{0} (송신 중)"), GetLeveledName())
		: GetLeveledName());
}

bool ARadioItem::IsPawnTransmitting(const APawn* Pawn)
{
	if (!Pawn) return false;

	// 슬롯은 소유자에게만 복제되지만 아이템의 소지자와 송신 상태는 모두에게 복제됩니다.
	for (TActorIterator<ARadioItem> It(Pawn->GetWorld()); It; ++It)
	{
		if (It->GetHolder() == Pawn && It->IsTransmitting()) return true;
	}

	return false;
}

bool ARadioItem::DoesPawnCarryRadio(const APawn* Pawn)
{
	if (!Pawn) return false;

	for (TActorIterator<ARadioItem> It(Pawn->GetWorld()); It; ++It)
	{
		// 먹통인 무전기로는 듣지도 못합니다
		if (It->GetHolder() == Pawn && !It->IsShorted()) return true;
	}

	return false;
}

void ARadioItem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ReceiverNoiseTimer);

	// 정리 중에 멈춘 잡음이 다시 재생되지 않게 합니다.
	if (TransmitLoopAudio)
	{
		TransmitLoopAudio->OnAudioFinished.RemoveAll(this);
		TransmitLoopAudio->Stop();
	}

	Super::EndPlay(EndPlayReason);
}

void ARadioItem::StartUse()
{
	SetTransmitting(true);
}

void ARadioItem::StopUse()
{
	SetTransmitting(false);
}

void ARadioItem::SetTransmitting(bool bNewTransmitting)
{
	if (!HasAuthority() || bTransmitting == bNewTransmitting) return;

	bTransmitting = bNewTransmitting;
	ForceNetUpdate();

	// 받는 쪽 무전기 소리는 수치를 켠 경우에만 괴물에게 알립니다.
	if (bTransmitting && ReceiverNoiseRadius > 0.0f)
	{
		GetWorldTimerManager().SetTimer(ReceiverNoiseTimer, this, &ARadioItem::ReportReceiverNoise, ReceiverNoiseInterval, true);
	}
	else
	{
		GetWorldTimerManager().ClearTimer(ReceiverNoiseTimer);
	}

	// 리슨 서버 방장 화면에는 OnRep이 호출되지 않습니다.
	PlayTransmitSound();
}

void ARadioItem::OnRep_Transmitting()
{
	PlayTransmitSound();
}

void ARadioItem::PlayTransmitSound()
{
	if (GetNetMode() == NM_DedicatedServer) return;

	// 무전기를 가진 플레이어에게만 들립니다. 송신하는 본인도 자기 무전기에서 듣습니다.
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	// 관전 중이면 보고 있는 사람 기준입니다
	const bool bCarriesRadio = DoesPawnCarryRadio(PlayerController ? Cast<APawn>(PlayerController->GetViewTarget()) : nullptr);

	USoundBase* Sound = bTransmitting ? TransmitStartSound : TransmitEndSound;
	if (Sound && bCarriesRadio) UGameplayStatics::PlaySound2D(this, Sound, TransmitBeepVolume);

	if (bTransmitting && bCarriesRadio && TransmitLoopSound)
	{
		if (!TransmitLoopAudio)
		{
			TransmitLoopAudio = UGameplayStatics::CreateSound2D(this, TransmitLoopSound, TransmitLoopVolume * ForUpgrade(UpgradeStaticScale), 1.0f, 0.0f, nullptr, false, false);
			if (!TransmitLoopAudio) return;
			TransmitLoopAudio->OnAudioFinished.AddDynamic(this, &ARadioItem::OnTransmitLoopFinished);
		}
		TransmitLoopAudio->Play();
	}
	else if (TransmitLoopAudio)
	{
		TransmitLoopAudio->Stop();
	}
}

void ARadioItem::OnTransmitLoopFinished()
{
	if (bTransmitting && TransmitLoopAudio) TransmitLoopAudio->Play();
}

void ARadioItem::ReportReceiverNoise()
{
	const UVoiceChatComponent* VoiceChat = Holder ? Holder->FindComponentByClass<UVoiceChatComponent>() : nullptr;
	if (!VoiceChat || !VoiceChat->IsTalking()) return;

	USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>();
	if (!Subsystem) return;

	// 다른 플레이어가 가진 무전기에서 목소리가 나옵니다. 괴물은 그 플레이어를 쫓습니다.
	for (TActorIterator<ARadioItem> It(GetWorld()); It; ++It)
	{
		APawn* Receiver = It->GetHolder();
		if (Receiver && Receiver != Holder)
		{
			Subsystem->ReportSound(Receiver->GetActorLocation(), ReceiverNoiseRadius, Receiver);
		}
	}
}
