#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "DSP/MultithreadedPatching.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "VoiceMimicRecorder.generated.h"

class IVoiceCapture;

/**
 *  Keeps the last few whole sentences this machine's player said into voice chat, in memory only, so a frightened character
 *  can say one of them again to the others (see UVoiceMimicComponent).
 *  A sentence runs from when the player starts talking to the next pause. Too short ones ("uh") and ones that can't be cut at
 *  a pause are dropped, so nothing is ever played from the middle of a word. Nothing is kept while the player has turned it off
 */
UCLASS()
class DIMHALLOW_API UVoiceMimicRecorder : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	/** Most sentences kept. The oldest is forgotten when a new one comes in */
	static constexpr int32 MaxSentences = 8;

	/** Shortest sentence kept */
	static constexpr float MinSentenceSeconds = 0.6f;

	/** Longest sentence kept. A longer one is cut at its pauses, or dropped when it has none */
	static constexpr float MaxSentenceSeconds = 7.0f;

	/** Silence after which the microphone counts as stopped, ending the sentence */
	static constexpr float EndOfSpeechSeconds = 0.4f;

	/** A pause inside speech at least this long can split it into sentences */
	static constexpr float PauseSeconds = 0.25f;

	/** Starts listening to the microphone */
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Stops listening and forgets everything */
	virtual void Deinitialize() override;

	/** Returns the recorder of the game the world context belongs to */
	static UVoiceMimicRecorder* Get(const UObject* WorldContext);

	/** Number of sentences kept right now */
	int32 GetNumSentences() const { return Sentences.Num(); }

	/** Picks a kept sentence at random (not the one picked last time while there are others) and compresses it.
	 *  Returns false when there is none or the player turned mimicking off */
	bool PickSentence(TArray<uint8>& OutCompressed, float& OutSeconds);

	/** Sample rate of the sentences, the same as voice chat's */
	static int32 GetSampleRate();

	/** Compresses 16-bit mono samples for sending */
	static TArray<uint8> Compress(TArrayView<const int16> Samples);

	/** Expands what Compress made back into 16-bit mono samples. Returns false if the data is damaged */
	static bool Decompress(TArrayView<const uint8> Data, TArray<int16>& OutSamples);

	/** Development only: keeps Samples (-1 to 1, at GetSampleRate) as if the player had said them */
	void AddTestSentence(TArrayView<const float> Samples) { KeepSpeech(Samples); }

private:

	/** Pulls new microphone audio and ends sentences at pauses */
	bool Tick(float DeltaTime);

	/** Splits finished speech at its pauses and keeps every piece that is a usable sentence */
	void KeepSpeech(TArrayView<const float> Samples);

	/** Forgets every sentence and the speech being recorded */
	void Clear();

	/** Our own tap on the microphone the voice chat sends from */
	Audio::FPatchOutputStrongPtr Tap;

	/** Capture the tap belongs to. The engine makes a new one when the microphone changes */
	TWeakPtr<IVoiceCapture> TapCapture;

	/** Speech recorded since the player last started talking */
	TArray<float> Speech;

	/** Time the microphone last gave us audio */
	double LastAudioTime = 0.0;

	/** Kept sentences, oldest first, as 16-bit samples */
	TArray<TArray<int16>> Sentences;

	/** Sentence picked last time, so the same one isn't said twice in a row */
	int32 LastPicked = INDEX_NONE;

	/** Handle for the regular update */
	FTSTicker::FDelegateHandle TickHandle;
};
