#include "Voice/SafeVoiceCapture.h"
#include "Dimhallow.h"
#include "Net/VoiceConfig.h"

namespace
{
	/** Every wrapper alive, to tell them from the engine's own captures. Game thread only */
	TSet<const IVoiceCapture*>& GetWrappers()
	{
		static TSet<const IVoiceCapture*> Wrappers;
		return Wrappers;
	}
}

FSafeVoiceCapture::FSafeVoiceCapture(const TSharedRef<IVoiceCapture>& InInner)
	: Inner(InInner)
{
	GetWrappers().Add(this);
}

FSafeVoiceCapture::~FSafeVoiceCapture()
{
	GetWrappers().Remove(this);
}

void FSafeVoiceCapture::Wrap(TSharedPtr<IVoiceCapture>& Capture)
{
	if (!Capture.IsValid() || GetWrappers().Contains(Capture.Get())) return;
	Capture = MakeShared<FSafeVoiceCapture>(Capture.ToSharedRef());
	UE_LOG(LogDimhallow, Log, TEXT("[Voice] Microphone capture wrapped"));
}

EVoiceCaptureState::Type FSafeVoiceCapture::GetVoiceData(uint8* OutVoiceBuffer, uint32 InVoiceBufferSize, uint32& OutAvailableVoiceData)
{
	uint64 SampleCounter = 0;
	return GetVoiceData(OutVoiceBuffer, InVoiceBufferSize, OutAvailableVoiceData, SampleCounter);
}

EVoiceCaptureState::Type FSafeVoiceCapture::GetVoiceData(uint8* OutVoiceBuffer, uint32 InVoiceBufferSize, uint32& OutAvailableVoiceData, uint64& OutSampleCounter)
{
	OutAvailableVoiceData = 0;
	uint32 Available = 0;
	Inner->GetCaptureState(Available);
	if (Available <= InVoiceBufferSize)
	{
		const EVoiceCaptureState::Type State = Inner->GetVoiceData(OutVoiceBuffer, InVoiceBufferSize, OutAvailableVoiceData, OutSampleCounter);
		Boost(OutVoiceBuffer, OutAvailableVoiceData);
		PushToListeners(OutVoiceBuffer, OutAvailableVoiceData);
		return State;
	}

	// 받을 자리보다 많이 쌓였으면 엔진은 아무것도 내주지 않고, 쌓인 소리도 그대로 남습니다. 모두 꺼낸 뒤 가장 최근 부분만 넘깁니다
	Overflow.SetNumUninitialized(Available, EAllowShrinking::No);
	uint32 Taken = 0;
	const EVoiceCaptureState::Type State = Inner->GetVoiceData(Overflow.GetData(), Available, Taken, OutSampleCounter);
	Boost(Overflow.GetData(), Taken);
	const uint32 BytesPerFrame = sizeof(int16) * FMath::Max(1, UVOIPStatics::GetVoiceNumChannels());
	OutAvailableVoiceData = FMath::Min(Taken, InVoiceBufferSize / BytesPerFrame * BytesPerFrame);
	if (OutAvailableVoiceData > 0) FMemory::Memcpy(OutVoiceBuffer, Overflow.GetData() + (Taken - OutAvailableVoiceData), OutAvailableVoiceData);
	UE_LOG(LogDimhallow, Log, TEXT("[Voice] Microphone had %u bytes, room for %u: sent the newest %u"), Taken, InVoiceBufferSize, OutAvailableVoiceData);
	PushToListeners(Overflow.GetData(), Taken);
	return State;
}

void FSafeVoiceCapture::Boost(uint8* Data, uint32 Size)
{
	// 이 크기까지는 그대로 키우고, 넘는 부분은 최대 크기에 부드럽게 다가가게 눌러서 큰 소리가 찢어지지 않게 합니다
	constexpr float Knee = 0.6f;
	int16* Samples = reinterpret_cast<int16*>(Data);
	for (uint32 Index = 0; Index < Size / sizeof(int16); ++Index)
	{
		const float Louder = Samples[Index] / 32768.0f * SendBoost;
		const float Loudness = FMath::Abs(Louder);
		const float Squeezed = Loudness <= Knee ? Loudness : Knee + (1.0f - Knee) * FMath::Tanh((Loudness - Knee) / (1.0f - Knee));
		Samples[Index] = static_cast<int16>(FMath::Clamp(FMath::RoundToInt(FMath::Sign(Louder) * Squeezed * 32767.0f), -32767, 32767));
	}
}

void FSafeVoiceCapture::PushToListeners(const uint8* Data, uint32 Size)
{
	const int32 NumSamples = Size / sizeof(int16);
	if (NumSamples == 0 || MicrophoneOutput.Num() == 0) return;
	const int32 NumChannels = FMath::Max(1, UVOIPStatics::GetVoiceNumChannels());
	ConversionBuffer.Reset();
	ConversionBuffer.Append(reinterpret_cast<const int16*>(Data), NumSamples, NumChannels, UVOIPStatics::GetVoiceSampleRate());
	if (NumChannels > 1) ConversionBuffer.MixBufferToChannels(1);
	MicrophoneOutput.PushAudio(ConversionBuffer.GetData(), ConversionBuffer.GetNumSamples());
}
