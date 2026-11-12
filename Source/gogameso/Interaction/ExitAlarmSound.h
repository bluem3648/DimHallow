#pragma once
#include "CoreMinimal.h"
#include "Sound/SoundWaveProcedural.h"
#include "ExitAlarmSound.generated.h"

/** Wailing siren made in code, played from the exit while it opens; no audio asset required. Plays until its audio component stops */
UCLASS()
class UExitSirenSound : public USoundWaveProcedural
{
	GENERATED_BODY()
public:
	UExitSirenSound(const FObjectInitializer& ObjectInitializer);
	virtual int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples) override;
private:
	/** Audio-thread-only oscillator phase and clock */
	double Phase = 0.0;
	uint64 SampleIndex = 0;
};

/** Heavy motor grinding with metal knocks, made in code, played while the exit's hatch swings open */
UCLASS()
class UExitHatchSound : public USoundWaveProcedural
{
	GENERATED_BODY()
public:
	UExitHatchSound(const FObjectInitializer& ObjectInitializer);
	virtual int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples) override;
private:
	/** Audio-thread-only clock, noise state and smoothed noise */
	uint64 SampleIndex = 0;
	uint32 NoiseState = 98765;
	float Rumble = 0.0f;
};
