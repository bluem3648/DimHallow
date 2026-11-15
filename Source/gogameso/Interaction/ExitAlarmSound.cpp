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

UExitHatchSound::UExitHatchSound(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetSampleRate(ExitAlarm::SampleRate);
	NumChannels = 1;
	VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
	Duration = INDEFINITELY_LOOPING_DURATION;
	bLooping = false;
}

int32 UExitHatchSound::OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples)
{
	OutAudio.SetNumUninitialized(NumSamples * sizeof(int16));
	for (int32 i = 0; i < NumSamples; ++i)
	{
		const double T = static_cast<double>(SampleIndex++) / ExitAlarm::SampleRate;
		NoiseState = 1664525u * NoiseState + 1013904223u;
		const float Noise = (NoiseState >> 8) / 8388607.5f - 1.f;
		// 낮게 우는 모터와 거친 마찰음, 0.9초마다 쇠가 걸리며 쿵 하는 소리
		Rumble = FMath::Lerp(Rumble, Noise, 0.04f);
		const float Motor = 0.22f * FMath::Sin(UE_TWO_PI * 48.0 * T) + 0.10f * FMath::Sin(UE_TWO_PI * 96.0 * T + 0.3);
		const float Strain = 0.5f + 0.5f * FMath::Sin(UE_TWO_PI * 0.7 * T);
		const float Knock = FMath::Exp(-FMath::Fmod(T, 0.9) * 22.0) * (0.45f * FMath::Sin(UE_TWO_PI * 70.0 * T) + 0.2f * Noise);
		ExitAlarm::Write(OutAudio, i, Motor + Rumble * (0.9f + 0.6f * Strain) + Knock);
	}
	return NumSamples;
}
