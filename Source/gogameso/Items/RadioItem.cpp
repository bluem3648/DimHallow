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
#include "TimerManager.h"

ARadioItem::ARadioItem()
{
	InteractionText = NSLOCTEXT("Item", "PickupRadio", "무전기 줍기");
	DisplayName = NSLOCTEXT("Item", "Radio", "무전기");
}

void ARadioItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ARadioItem, bTransmitting);
}

FText ARadioItem::GetSlotLabel() const
{
	return bTransmitting
		? FText::Format(NSLOCTEXT("Item", "RadioTransmitting", "{0} (송신 중)"), DisplayName)
		: DisplayName;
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
		if (It->GetHolder() == Pawn) return true;
	}

	return false;
}

void ARadioItem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ReceiverNoiseTimer);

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

void ARadioItem::PlayTransmitSound() const
{
	USoundBase* Sound = bTransmitting ? TransmitStartSound : TransmitEndSound;
	if (!Sound || GetNetMode() == NM_DedicatedServer) return;

	// 무전기를 가진 플레이어에게만 들립니다. 송신하는 본인도 자기 무전기에서 듣습니다.
	const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (DoesPawnCarryRadio(PlayerController ? PlayerController->GetPawn() : nullptr))
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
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
