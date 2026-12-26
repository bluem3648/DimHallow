#include "Voice/SafeVoiceCapture.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** Microphone with a given amount of sound waiting. Like the engine's, it hands over nothing when the room is too small */
	class FFakeVoiceCapture : public IVoiceCapture
	{
	public:
		TArray<int16> Waiting;
		virtual bool Init(const FString&, int32, int32) override { return true; }
		virtual void Shutdown() override {}
		virtual bool Start() override { return true; }
		virtual void Stop() override {}
		virtual bool ChangeDevice(const FString&, int32, int32) override { return true; }
		virtual bool IsCapturing() override { return true; }
		virtual EVoiceCaptureState::Type GetCaptureState(uint32& OutAvailable) const override
		{
			OutAvailable = Waiting.Num() * sizeof(int16);
			return OutAvailable > 0 ? EVoiceCaptureState::Ok : EVoiceCaptureState::NoData;
		}
		virtual EVoiceCaptureState::Type GetVoiceData(uint8* Out, uint32 Size, uint32& OutWritten, uint64&) override
		{
			OutWritten = 0;
			const uint32 Bytes = Waiting.Num() * sizeof(int16);
			if (Bytes == 0) return EVoiceCaptureState::NoData;
			if (Size < Bytes) return EVoiceCaptureState::BufferTooSmall;
			FMemory::Memcpy(Out, Waiting.GetData(), Bytes);
			OutWritten = Bytes;
			Waiting.Reset();
			return EVoiceCaptureState::Ok;
		}
		virtual int32 GetBufferSize() const override { return 0; }
		virtual void DumpState() const override {}
		void Fill(int32 Num) { Waiting.Reset(); for (int32 I = 0; I < Num; ++I) Waiting.Add(int16(I % 400)); }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSafeVoiceCaptureTest, "Dimhallow.Voice.SafeCapture", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSafeVoiceCaptureTest::RunTest(const FString&)
{
	const TSharedRef<FFakeVoiceCapture> Fake = MakeShared<FFakeVoiceCapture>();
	TSharedPtr<IVoiceCapture> Capture = Fake;
	FSafeVoiceCapture::Wrap(Capture);
	const IVoiceCapture* Wrapper = Capture.Get();
	FSafeVoiceCapture::Wrap(Capture);
	TestTrue(TEXT("Wrapped once only"), Wrapper != &Fake.Get() && Capture.Get() == Wrapper);

	Audio::FPatchOutputStrongPtr Listener = Capture->GetMicrophoneAudio(65536, 1.0f);
	TArray<int16> Out;
	Out.SetNumZeroed(16000);
	uint32 Written = 0;
	uint64 Counter = 0;

	Fake->Fill(100);
	Capture->GetVoiceData(reinterpret_cast<uint8*>(Out.GetData()), Out.Num() * sizeof(int16), Written, Counter);
	TestEqual(TEXT("What fits goes through whole"), int32(Written), 200);
	TestEqual(TEXT("In order and twice as loud"), int32(Out[99]), 198);
	TestEqual(TEXT("The listener hears it"), Listener->GetNumSamplesAvailable(), 100);

	Capture->GetVoiceData(reinterpret_cast<uint8*>(Out.GetData()), Out.Num() * sizeof(int16), Written, Counter);
	TestEqual(TEXT("Nothing waiting gives nothing"), int32(Written), 0);
	TestEqual(TEXT("And the listener gets no empty piece"), Listener->GetNumSamplesAvailable(), 100);

	Fake->Fill(20000);
	const EVoiceCaptureState::Type State = Capture->GetVoiceData(reinterpret_cast<uint8*>(Out.GetData()), Out.Num() * sizeof(int16), Written, Counter);
	TestTrue(TEXT("Too much is not a failure"), State == EVoiceCaptureState::Ok);
	TestEqual(TEXT("The room is filled"), int32(Written), 32000);
	TestEqual(TEXT("With the newest part, from its start"), int32(Out[1]), 2);
	TestEqual(TEXT("To its end"), int32(Out.Last()), 798);
	TestEqual(TEXT("The listener hears all of it"), Listener->GetNumSamplesAvailable(), 20100);
	Fake->Waiting = { 30000, -30000 };
	Capture->GetVoiceData(reinterpret_cast<uint8*>(Out.GetData()), Out.Num() * sizeof(int16), Written, Counter);
	TestTrue(TEXT("A shout is squeezed, not cut off or turned over"), Out[0] > 30000 && Out[0] < 32767 && Out[1] == -Out[0]);
	TestEqual(TEXT("The microphone is empty again"), Fake->Waiting.Num(), 0);
	return true;
}

#endif
