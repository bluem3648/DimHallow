#include "Voice/VoiceMimicRecorder.h"
#include "Multiplayer/PlayerOptions.h"
#include "Dimhallow.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Interfaces/VoiceCapture.h"
#include "Interfaces/VoiceCodec.h"
#include "Net/VoiceConfig.h"
#include "VoiceModule.h"

namespace VoiceMimic
{
	/** Opus frames (20 ms each) compressed into one packet. The engine's encoder takes at most about 1.5 s at a time */
	constexpr int32 FramesPerPacket = 25;

	/** Length of the fade at both ends of a sentence, so it doesn't start or stop with a click */
	constexpr float FadeSeconds = 0.015f;

	/** Length of the pieces speech is measured in to find pauses */
	constexpr float WindowSeconds = 0.02f;
}

void UVoiceMimicRecorder::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UVoiceMimicRecorder::Tick), 0.05f);
}

void UVoiceMimicRecorder::Deinitialize()
{
	FTSTicker::RemoveTicker(TickHandle);
	Clear();
	Tap.Reset();
	Super::Deinitialize();
}

UVoiceMimicRecorder* UVoiceMimicRecorder::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UVoiceMimicRecorder>() : nullptr;
}

int32 UVoiceMimicRecorder::GetSampleRate()
{
	return UVOIPStatics::GetVoiceSampleRate();
}

void UVoiceMimicRecorder::Clear()
{
	Speech.Reset();
	Sentences.Reset();
	LastPicked = INDEX_NONE;
}

bool UVoiceMimicRecorder::Tick(float DeltaTime)
{
	// 꺼 두면 아무것도 모으지 않고, 모아 둔 것도 바로 지웁니다
	if (!UPlayerOptions::Get()->bAllowVoiceMimic)
	{
		Clear();
		Tap.Reset();
		TapCapture.Reset();
		return true;
	}

	// 보이스챗이 보내는 마이크에 우리만의 통로를 하나 붙입니다. 마이크를 바꾸면 엔진이 녹음기를 새로 만드므로 다시 붙입니다
	const TSharedPtr<IVoiceCapture> Capture = UPlayerOptionsSubsystem::GetVoiceCapture(GetGameInstance());
	if (Capture != TapCapture.Pin() || !Tap.IsValid())
	{
		Tap.Reset();
		TapCapture = Capture;
		if (Capture.IsValid()) Tap = Capture->GetMicrophoneAudio(GetSampleRate() * 2, 1.0f);
		Speech.Reset();
	}
	if (!Tap.IsValid()) return true;

	// 엔진은 말하는 동안만 마이크 소리를 넘겨줍니다. 소리가 끊긴 지 잠깐 지나면 말이 끝난 것으로 봅니다
	const double Now = FPlatformTime::Seconds();
	const int32 Available = Tap->GetNumSamplesAvailable();
	if (Available > 0)
	{
		const int32 Start = Speech.AddUninitialized(Available);
		const int32 Popped = Tap->PopAudio(Speech.GetData() + Start, Available, false);
		Speech.SetNum(Start + FMath::Max(Popped, 0));
		LastAudioTime = Now;
	}

	// 아주 길게 이어 말해도 메모리가 늘어나지 않게, 쉼 없이 너무 길어지면 그때까지를 정리합니다
	const bool bTooLong = Speech.Num() > GetSampleRate() * MaxSentenceSeconds * 4;
	if (Speech.Num() > 0 && (Now - LastAudioTime > EndOfSpeechSeconds || bTooLong))
	{
		KeepSpeech(Speech);
		Speech.Reset();
	}
	return true;
}

void UVoiceMimicRecorder::KeepSpeech(TArrayView<const float> Samples)
{
	const int32 Rate = GetSampleRate();
	const int32 Window = FMath::Max(1, FMath::RoundToInt(Rate * VoiceMimic::WindowSeconds));
	const int32 NumWindows = Samples.Num() / Window;
	if (NumWindows == 0) return;

	// 20ms 조각마다 크기를 재서, 가장 큰 소리에 비해 작은 조각을 쉼으로 봅니다
	TArray<float> Loudness;
	Loudness.SetNumUninitialized(NumWindows);
	float Loudest = 0.0f;
	for (int32 W = 0; W < NumWindows; ++W)
	{
		double Sum = 0.0;
		for (int32 I = 0; I < Window; ++I) Sum += FMath::Square(Samples[W * Window + I]);
		Loudness[W] = FMath::Sqrt(Sum / Window);
		Loudest = FMath::Max(Loudest, Loudness[W]);
	}
	// 거의 소리가 없는 잡음은 문장으로 치지 않습니다
	if (Loudest < 0.02f) return;
	const float QuietLevel = FMath::Max(Loudest * 0.15f, 0.008f);
	const int32 PauseWindows = FMath::Max(1, FMath::RoundToInt(PauseSeconds / VoiceMimic::WindowSeconds));

	// 말한 부분(조용하지 않은 조각)이 쉼으로 나뉜 덩어리를 문장으로 모읍니다
	int32 W = 0;
	while (W < NumWindows)
	{
		while (W < NumWindows && Loudness[W] < QuietLevel) ++W;
		if (W >= NumWindows) break;
		const int32 First = W;
		int32 LastLoud = W;
		int32 QuietRun = 0;
		for (; W < NumWindows; ++W)
		{
			if (Loudness[W] >= QuietLevel) { LastLoud = W; QuietRun = 0; }
			else if (++QuietRun >= PauseWindows) break;
		}

		// 앞뒤로 조각 하나씩 여유를 두어 첫 소리와 끝 숨이 잘리지 않게 합니다
		const int32 From = FMath::Max(First - 1, 0) * Window;
		const int32 To = FMath::Min((LastLoud + 2) * Window, Samples.Num());
		const float Seconds = float(To - From) / Rate;
		if (Seconds < MinSentenceSeconds || Seconds > MaxSentenceSeconds) continue;

		TArray<int16> Sentence;
		Sentence.SetNumUninitialized(To - From);
		const int32 Fade = FMath::Max(1, FMath::RoundToInt(Rate * VoiceMimic::FadeSeconds));
		for (int32 I = 0; I < Sentence.Num(); ++I)
		{
			const float Gain = FMath::Min3(1.0f, float(I) / Fade, float(Sentence.Num() - 1 - I) / Fade);
			Sentence[I] = (int16)FMath::Clamp(FMath::RoundToInt(Samples[From + I] * Gain * 32767.0f), -32768, 32767);
		}
		Sentences.Add(MoveTemp(Sentence));
		if (Sentences.Num() > MaxSentences)
		{
			Sentences.RemoveAt(0);
			LastPicked = LastPicked > 0 ? LastPicked - 1 : INDEX_NONE;
		}
		UE_LOG(LogDimhallow, Verbose, TEXT("[Mimic] kept a %.1f s sentence (%d kept)"), Seconds, Sentences.Num());
	}
}

bool UVoiceMimicRecorder::PickSentence(TArray<uint8>& OutCompressed, float& OutSeconds)
{
	if (!UPlayerOptions::Get()->bAllowVoiceMimic || Sentences.Num() == 0) return false;
	int32 Index = FMath::RandRange(0, Sentences.Num() - 1);
	if (Sentences.Num() > 1 && Index == LastPicked) Index = (Index + FMath::RandRange(1, Sentences.Num() - 1)) % Sentences.Num();
	LastPicked = Index;
	OutCompressed = Compress(Sentences[Index]);
	OutSeconds = float(Sentences[Index].Num()) / GetSampleRate();
	return OutCompressed.Num() > 0;
}

TArray<uint8> UVoiceMimicRecorder::Compress(TArrayView<const int16> Samples)
{
	// 보이스챗과 같은 Opus 압축을 0.5초 묶음으로 씁니다. 묶음마다 [길이 2바이트][데이터]로 이어 붙입니다
	TArray<uint8> Out;
	const int32 Rate = GetSampleRate();
	TSharedPtr<IVoiceEncoder> Encoder = FVoiceModule::Get().CreateVoiceEncoder(Rate, 1, EAudioEncodeHint::VoiceEncode_Voice);
	if (!Encoder.IsValid()) return Out;

	const int32 FrameSamples = Rate / 50;
	const int32 PacketSamples = FrameSamples * VoiceMimic::FramesPerPacket;
	TArray<int16> Chunk;
	TArray<uint8> Packet;
	Packet.SetNumUninitialized(64 * 1024);
	for (int32 Offset = 0; Offset < Samples.Num(); Offset += PacketSamples)
	{
		// 마지막 묶음은 20ms 단위가 되도록 조용한 소리로 채웁니다
		const int32 Count = FMath::Min(PacketSamples, Samples.Num() - Offset);
		const int32 Padded = FMath::DivideAndRoundUp(Count, FrameSamples) * FrameSamples;
		Chunk.Reset();
		Chunk.Append(Samples.GetData() + Offset, Count);
		Chunk.AddZeroed(Padded - Count);

		uint32 Size = Packet.Num();
		Encoder->Encode(reinterpret_cast<const uint8*>(Chunk.GetData()), Chunk.Num() * sizeof(int16), Packet.GetData(), Size);
		if (Size == 0 || Size > MAX_uint16) return TArray<uint8>();
		Out.Add(uint8(Size & 0xFF));
		Out.Add(uint8(Size >> 8));
		Out.Append(Packet.GetData(), Size);
	}
	return Out;
}

bool UVoiceMimicRecorder::Decompress(TArrayView<const uint8> Data, TArray<int16>& OutSamples)
{
	OutSamples.Reset();
	const int32 Rate = GetSampleRate();
	TSharedPtr<IVoiceDecoder> Decoder = FVoiceModule::Get().CreateVoiceDecoder(Rate, 1);
	if (!Decoder.IsValid()) return false;

	// 해독기는 묶음마다 남는 자리를 넉넉히 요구하므로 몇 프레임 여유를 둡니다
	const int32 FrameSamples = Rate / 50;
	TArray<int16> Chunk;
	Chunk.SetNumUninitialized(FrameSamples * (VoiceMimic::FramesPerPacket + 8));
	int32 Offset = 0;
	while (Offset + 2 <= Data.Num())
	{
		const int32 Size = Data[Offset] | (Data[Offset + 1] << 8);
		Offset += 2;
		if (Size <= 0 || Offset + Size > Data.Num()) return false;
		uint32 OutBytes = Chunk.Num() * sizeof(int16);
		Decoder->Decode(Data.GetData() + Offset, Size, reinterpret_cast<uint8*>(Chunk.GetData()), OutBytes);
		OutSamples.Append(Chunk.GetData(), OutBytes / sizeof(int16));
		Offset += Size;
	}
	return OutSamples.Num() > 0;
}
