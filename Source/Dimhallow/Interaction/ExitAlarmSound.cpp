#include "Interaction/ExitAlarmSound.h"

namespace ExitAlarm
{
	constexpr int32 SampleRate = 24000;

	void Write(TArray<uint8>& OutAudio, int32 Index, float Value)
	{
		const int16 Sample = static_cast<int16>(FMath::Clamp(Value, -0.9f, 0.9f) * 32767.f);
		FMemory::Memcpy(OutAudio.GetData() + Index * sizeof(int16), &Sample, sizeof(Sample));
	}
}

UExitSirenSound::UExitSirenSound(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetSampleRate(ExitAlarm::SampleRate);
	NumChannels = 1;
	VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
	Duration = INDEFINITELY_LOOPING_DURATION;
	bLooping = false;
}

int32 UExitSirenSound::OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples)
{
	OutAudio.SetNumUninitialized(NumSamples * sizeof(int16));
	for (int32 i = 0; i < NumSamples; ++i)
	{
		const double T = static_cast<double>(SampleIndex++) / ExitAlarm::SampleRate;
		// 공습 사이렌처럼 3.2초마다 낮은 음에서 높은 음으로 천천히 올라갔다 내려옵니다.
		const double Sweep = 0.5 - 0.5 * FMath::Cos(UE_TWO_PI * T / 3.2);
		const double Frequency = 380.0 + 620.0 * Sweep;
		Phase = FMath::Fmod(Phase + Frequency / ExitAlarm::SampleRate, 1.0);
		// 기본음에 배음을 섞고 살짝 찌그러뜨려 확성기 소리처럼 만듭니다.
		const float Tone = FMath::Sin(UE_TWO_PI * Phase) + 0.35f * FMath::Sin(UE_TWO_PI * 2.0 * Phase) + 0.15f * FMath::Sin(UE_TWO_PI * 3.0 * Phase);
		const float Horn = FMath::Tanh(Tone * 1.6f) * 0.45f;
		ExitAlarm::Write(OutAudio, i, Horn);
	}
	return NumSamples;
}
