#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VoiceMimicComponent.generated.h"

class UAudioComponent;

/**
 *  Fear symptom: the character says again, out loud, a sentence its player said earlier.
 *  The sentence comes from the player's own machine (UVoiceMimicRecorder) and is played from the character's mouth on everyone
 *  else's machine, fading with distance like voice chat. The player's own machine never plays it, so they don't notice.
 *  Monsters hear it like speech
 */
UCLASS(ClassGroup=(Voice), meta=(BlueprintSpawnableComponent))
class DIMHALLOW_API UVoiceMimicComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	/** Constructor */
	UVoiceMimicComponent();

	/** Server: has the character say one of its player's sentences. Nothing happens when the player has none or turned it off */
	void Trigger();

	/** Development only: number of repeated sentences this machine has played from the character */
	int32 GetPlayedCount() const { return PlayedCount; }

protected:

	/** Largest piece of a sentence sent in one message */
	static constexpr int32 MaxPieceBytes = 4000;

	/** Most pieces one sentence may be sent in */
	static constexpr int32 MaxPieces = 32;

	/** Height above the character's origin the voice comes from */
	UPROPERTY(EditAnywhere, Category="Fear|Voice Mimic", meta = (Units = "cm"))
	float MouthHeight = 60.0f;

	/** Volume of the repeated sentence, on top of the volume each listener picked for this player */
	UPROPERTY(EditAnywhere, Category="Fear|Voice Mimic", meta = (ClampMin = 0))
	float Volume = 1.0f;

	/** A sentence being put together from its pieces */
	struct FIncoming
	{
		int32 Id = INDEX_NONE;
		int32 NumPieces = 0;
		int32 NumReceived = 0;
		float Seconds = 0.0f;
		TArray<TArray<uint8>> Pieces;
	};

	/** Server: sentence being received from the owner */
	FIncoming ServerIncoming;

	/** Everyone else: sentence being received from the server */
	FIncoming LocalIncoming;

	/** Owner: id of the next sentence sent */
	int32 NextId = 0;

	/** Sentence playing on this machine */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Playing;

	/** Stops the sentence when it is over */
	FTimerHandle StopTimer;

	/** Server: keeps monsters hearing the sentence while it lasts */
	FTimerHandle NoiseTimer;

	/** Server: time the monsters stop hearing the sentence */
	double NoiseEndTime = 0.0;

	/** Development only */
	int32 PlayedCount = 0;

	/** Stops any sentence playing */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Owner: picks a sentence and sends it to the server */
	void SendSentence();

	/** Owner: asked by the server to say a sentence */
	UFUNCTION(Client, Reliable)
	void ClientSaySentence();

	/** Server: one piece of a sentence from the owner */
	UFUNCTION(Server, Reliable)
	void ServerSentencePiece(int32 Id, int32 Index, int32 NumPieces, float Seconds, const TArray<uint8>& Piece);

	/** Everyone: one piece of a sentence to play. The owner ignores it */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastSentencePiece(int32 Id, int32 Index, int32 NumPieces, float Seconds, const TArray<uint8>& Piece);

	/** Adds a piece. Returns true when the sentence is complete */
	static bool AddPiece(FIncoming& Incoming, int32 Id, int32 Index, int32 NumPieces, float Seconds, const TArray<uint8>& Piece);

	/** Server: lets monsters hear the sentence until it ends */
	void ReportNoise();

	/** Plays a complete sentence from the character */
	void Play(const FIncoming& Sentence);
};
