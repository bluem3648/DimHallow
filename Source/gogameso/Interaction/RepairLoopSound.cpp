#include "Interaction/RepairLoopSound.h"

URepairLoopSound::URepairLoopSound(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetSampleRate(24000);
	NumChannels = 1;
	VirtualizationMode = EVirtualizationMode::PlayWhenSilent; // Keep the loop alive outside audible range.
	Duration = INDEFINITELY_LOOPING_DURATION;
	bLooping = false; // The generator continuously produces samples until its audio component stops.
}

int32 URepairLoopSound::OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples)
{
	OutAudio.SetNumUninitialized(NumSamples * sizeof(int16));
	for (int32 i = 0; i < NumSamples; ++i)
	{
		const double T = static_cast<double>(SampleIndex++) / 24000.0;
		NoiseState = 1664525u * NoiseState + 1013904223u;
		const float Noise = (NoiseState >> 8) / 8388607.5f - 1.f;
		const float Ratchet = FMath::Exp(-FMath::Fmod(T, 0.16) * 55.0);
		const float Hum = 0.12f * FMath::Sin(UE_TWO_PI * 80.0 * T) + 0.06f * FMath::Sin(UE_TWO_PI * 160.0 * T);
		const float Metal = Ratchet * (Noise * 0.30f + 0.10f * FMath::Sin(UE_TWO_PI * 1450.0 * T));
		const int16 Sample = static_cast<int16>(FMath::Clamp(Hum + Metal, -0.8f, 0.8f) * 32767.f);
		FMemory::Memcpy(OutAudio.GetData() + i * sizeof(int16), &Sample, sizeof(Sample));
	}
	return NumSamples;
}
