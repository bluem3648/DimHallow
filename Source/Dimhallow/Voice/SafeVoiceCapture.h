#pragma once

#include "CoreMinimal.h"
#include "Interfaces/VoiceCapture.h"
#include "SampleBuffer.h"

/**
 *  Stands between the voice chat and the engine's microphone capture. When more has piled up than the voice chat has room for, the engine
 *  hands over nothing and passes an empty piece of sound to everyone listening in with GetMicrophoneAudio, which crashes it. This one
 *  empties the microphone instead, gives the voice chat the newest part, and listeners all of it. They must listen here, not at the engine's
 */
class DIMHALLOW_API FSafeVoiceCapture : public IVoiceCapture
{
public:

	/** Wraps the engine's capture */
	explicit FSafeVoiceCapture(const TSharedRef<IVoiceCapture>& InInner);

	virtual ~FSafeVoiceCapture() override;

	/** Puts a wrapper in Capture's place, unless it already is one or is null */
	static void Wrap(TSharedPtr<IVoiceCapture>& Capture);

	virtual bool Init(const FString& DeviceName, int32 SampleRate, int32 NumChannels) override { return Inner->Init(DeviceName, SampleRate, NumChannels); }
	virtual void Shutdown() override { Inner->Shutdown(); }
	virtual bool Start() override { return Inner->Start(); }
	virtual void Stop() override { Inner->Stop(); }
	virtual bool ChangeDevice(const FString& DeviceName, int32 SampleRate, int32 NumChannels) override { return Inner->ChangeDevice(DeviceName, SampleRate, NumChannels); }
	virtual bool IsCapturing() override { return Inner->IsCapturing(); }
	virtual EVoiceCaptureState::Type GetCaptureState(uint32& OutAvailableVoiceData) const override { return Inner->GetCaptureState(OutAvailableVoiceData); }
	virtual EVoiceCaptureState::Type GetVoiceData(uint8* OutVoiceBuffer, uint32 InVoiceBufferSize, uint32& OutAvailableVoiceData) override;
	virtual EVoiceCaptureState::Type GetVoiceData(uint8* OutVoiceBuffer, uint32 InVoiceBufferSize, uint32& OutAvailableVoiceData, uint64& OutSampleCounter) override;
	virtual int32 GetBufferSize() const override { return Inner->GetBufferSize(); }
	virtual void DumpState() const override { Inner->DumpState(); }
	virtual float GetCurrentAmplitude() const override { return Inner->GetCurrentAmplitude(); }

	/** How much louder the voice is sent than the microphone recorded it. What monsters hear comes from GetCurrentAmplitude, which this leaves alone */
	static constexpr float SendBoost = 2.0f;

private:

	/** Makes 16-bit samples SendBoost times louder, squeezing the loudest parts instead of cutting them off */
	static void Boost(uint8* Data, uint32 Size);

	/** Passes sound on to everyone listening in. Never an empty piece */
	void PushToListeners(const uint8* Data, uint32 Size);

	/** The engine's capture */
	TSharedRef<IVoiceCapture> Inner;

	/** Everything taken from the microphone when it didn't fit */
	TArray<uint8> Overflow;

	/** Sound on its way to the listeners */
	Audio::TSampleBuffer<float> ConversionBuffer;
};
