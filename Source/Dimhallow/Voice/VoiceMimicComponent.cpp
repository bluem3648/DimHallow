#include "Voice/VoiceMimicComponent.h"
#include "Voice/VoiceMimicRecorder.h"
#include "Voice/VoiceChatComponent.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Monster/HealthComponent.h"
#include "Multiplayer/PlayerOptions.h"
#include "Dimhallow.h"
#include "Components/AudioComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"
#include "Engine/World.h"

UVoiceMimicComponent::UVoiceMimicComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UVoiceMimicComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StopTimer);
		World->GetTimerManager().ClearTimer(NoiseTimer);
	}
	if (Playing) Playing->Stop();
	Super::EndPlay(EndPlayReason);
}

void UVoiceMimicComponent::Trigger()
{
	if (!GetOwner()->HasAuthority()) return;
	// 문장은 그 플레이어 PC에만 있으니 그 PC에 말하라고 시킵니다. 방장 자신이면 바로 실행됩니다
	ClientSaySentence();
}

void UVoiceMimicComponent::ClientSaySentence_Implementation()
{
	SendSentence();
}

void UVoiceMimicComponent::SendSentence()
{
	UVoiceMimicRecorder* Recorder = UVoiceMimicRecorder::Get(this);
	TArray<uint8> Data;
	float Seconds = 0.0f;
	if (!Recorder || !Recorder->PickSentence(Data, Seconds))
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Mimic] %s has no sentence to say"), *GetNameSafe(GetOwner()));
		return;
	}

	// 한 번에 보내는 크기를 넘지 않게 나눠 보냅니다. 3초 문장이 대략 10KB입니다
	const int32 NumPieces = FMath::DivideAndRoundUp(Data.Num(), MaxPieceBytes);
	if (NumPieces > MaxPieces) return;
	const int32 Id = NextId++;
	for (int32 Index = 0; Index < NumPieces; ++Index)
	{
		const int32 From = Index * MaxPieceBytes;
		TArray<uint8> Piece(Data.GetData() + From, FMath::Min(MaxPieceBytes, Data.Num() - From));
		ServerSentencePiece(Id, Index, NumPieces, Seconds, Piece);
	}
	UE_LOG(LogDimhallow, Log, TEXT("[Mimic] %s says a %.1f s sentence (%d bytes)"), *GetNameSafe(GetOwner()), Seconds, Data.Num());
}

bool UVoiceMimicComponent::AddPiece(FIncoming& Incoming, int32 Id, int32 Index, int32 NumPieces, float Seconds, const TArray<uint8>& Piece)
{
	if (NumPieces <= 0 || NumPieces > MaxPieces || Index < 0 || Index >= NumPieces || Piece.Num() > MaxPieceBytes) return false;
	// 새 문장이 오면 받던 것은 버립니다
	if (Incoming.Id != Id || Incoming.NumPieces != NumPieces)
	{
		Incoming = FIncoming();
		Incoming.Id = Id;
		Incoming.NumPieces = NumPieces;
		Incoming.Seconds = FMath::Clamp(Seconds, 0.0f, UVoiceMimicRecorder::MaxSentenceSeconds + 1.0f);
		Incoming.Pieces.SetNum(NumPieces);
	}
	if (Incoming.Pieces[Index].Num() == 0 && Piece.Num() > 0) ++Incoming.NumReceived;
	Incoming.Pieces[Index] = Piece;
	return Incoming.NumReceived == Incoming.NumPieces;
}

void UVoiceMimicComponent::ServerSentencePiece_Implementation(int32 Id, int32 Index, int32 NumPieces, float Seconds, const TArray<uint8>& Piece)
{
	// 죽은 사람은 말하지 않습니다
	const UHealthComponent* Health = GetOwner()->FindComponentByClass<UHealthComponent>();
	if (Health && Health->IsDead()) return;
	if (NumPieces <= 0 || NumPieces > MaxPieces || Piece.Num() > MaxPieceBytes) return;

	MulticastSentencePiece(Id, Index, NumPieces, Seconds, Piece);
	if (!AddPiece(ServerIncoming, Id, Index, NumPieces, Seconds, Piece)) return;

	// 실제로 내는 소리라 괴물도 말소리처럼 듣습니다
	NoiseEndTime = GetWorld()->GetTimeSeconds() + ServerIncoming.Seconds;
	ReportNoise();
	const float Interval = GetOwner()->FindComponentByClass<UVoiceChatComponent>() ? GetOwner()->FindComponentByClass<UVoiceChatComponent>()->NoiseInterval : 0.5f;
	GetWorld()->GetTimerManager().SetTimer(NoiseTimer, this, &UVoiceMimicComponent::ReportNoise, Interval, true);
}

void UVoiceMimicComponent::ReportNoise()
{
	if (GetWorld()->GetTimeSeconds() > NoiseEndTime)
	{
		GetWorld()->GetTimerManager().ClearTimer(NoiseTimer);
		return;
	}
	const UVoiceChatComponent* VoiceChat = GetOwner()->FindComponentByClass<UVoiceChatComponent>();
	if (USoundSourceSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
		Sounds->ReportSound(GetOwner()->GetActorLocation(), VoiceChat ? VoiceChat->NoiseRadius : 2000.0f, GetOwner(), EMonsterSoundKind::Voice);
}

void UVoiceMimicComponent::MulticastSentencePiece_Implementation(int32 Id, int32 Index, int32 NumPieces, float Seconds, const TArray<uint8>& Piece)
{
	// 본인은 자기가 한 말을 듣지 못합니다
	const APawn* Pawn = GetOwner<APawn>();
	if (GetNetMode() == NM_DedicatedServer || (Pawn && Pawn->IsLocallyControlled())) return;
	if (AddPiece(LocalIncoming, Id, Index, NumPieces, Seconds, Piece)) Play(LocalIncoming);
}

void UVoiceMimicComponent::Play(const FIncoming& Sentence)
{
	TArray<uint8> Data;
	for (const TArray<uint8>& Piece : Sentence.Pieces) Data.Append(Piece);
	TArray<int16> Samples;
	if (!UVoiceMimicRecorder::Decompress(Data, Samples)) return;
	++PlayedCount;
	UE_LOG(LogDimhallow, Log, TEXT("[Mimic] playing %s's %.1f s sentence (%d bytes)"), *GetNameSafe(GetOwner()), float(Samples.Num()) / UVoiceMimicRecorder::GetSampleRate(), Data.Num());

	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
	Wave->SetSampleRate(UVoiceMimicRecorder::GetSampleRate());
	Wave->NumChannels = 1;
	Wave->Duration = float(Samples.Num()) / UVoiceMimicRecorder::GetSampleRate();
	Wave->SoundGroup = SOUNDGROUP_Voice;
	Wave->bLooping = false;
	Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()), Samples.Num() * sizeof(int16));

	// 보이스챗과 같은 거리 감쇠로 캐릭터 입 높이에서 납니다. 듣는 사람이 멀어도 만들어 두어, 말하는 도중 다가오면 들리게 합니다
	UVoiceChatComponent* VoiceChat = GetOwner()->FindComponentByClass<UVoiceChatComponent>();
	if (Playing) Playing->Stop();
	Playing = NewObject<UAudioComponent>(GetOwner());
	Playing->bAutoActivate = false;
	Playing->bAutoDestroy = true;
	Playing->SetSound(Wave);
	Playing->AttenuationSettings = VoiceChat ? VoiceChat->GetVoiceAttenuation() : nullptr;
	Playing->SetupAttachment(GetOwner()->GetRootComponent());
	Playing->SetRelativeLocation(FVector(0.0f, 0.0f, MouthHeight));
	Playing->RegisterComponent();
	UPlayerOptions::UseVoiceSoundClass(Playing);
	const APawn* Pawn = GetOwner<APawn>();
	Playing->SetVolumeMultiplier(Volume * UPlayerOptions::GetPlayerVoicePlaybackVolume(Pawn ? Pawn->GetPlayerState() : nullptr));
	Playing->Play();

	// 직접 만든 소리는 다 재생해도 스스로 멈추지 않으므로 길이만큼 지나면 멈춥니다
	TWeakObjectPtr<UAudioComponent> Weak = Playing;
	GetWorld()->GetTimerManager().SetTimer(StopTimer, FTimerDelegate::CreateWeakLambda(this, [Weak]() { if (Weak.IsValid()) Weak->Stop(); }), Wave->Duration + 0.2f, false);
}
