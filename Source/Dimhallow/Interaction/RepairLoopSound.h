#pragma once
#include "CoreMinimal.h"
#include "Sound/SoundWaveProcedural.h"
#include "RepairLoopSound.generated.h"

/** Per-generator mechanical hum and ratchet fallback; no external audio asset required. */
UCLASS()
class URepairLoopSound : public USoundWaveProcedural
{
	GENERATED_BODY()
public:
	URepairLoopSound(const FObjectInitializer& ObjectInitializer);
	virtual int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples) override;
private:
	/** Audio-thread-only oscillator clock and noise state. */
	uint64 SampleIndex = 0;
	uint32 NoiseState = 12345;
};
