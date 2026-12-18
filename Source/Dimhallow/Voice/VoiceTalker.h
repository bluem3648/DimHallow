#pragma once

#include "CoreMinimal.h"
#include "Net/VoiceConfig.h"
#include "VoiceTalker.generated.h"

class UAudioComponent;

DECLARE_MULTICAST_DELEGATE_OneParam(FVoiceTalkingBeginDelegate, UAudioComponent*);

/**
 *  Plays one player's voice on this machine.
 *  Tells its owner which audio component plays each utterance, so the volume can change while the player is still talking
 */
UCLASS()
class DIMHALLOW_API UVoiceTalker : public UVOIPTalker
{
	GENERATED_BODY()

public:

	/** Delegate called when the player starts an utterance, with the audio component that plays it */
	FVoiceTalkingBeginDelegate OnTalkingBeginNative;

public:

	/** Constructor */
	UVoiceTalker(const FObjectInitializer& ObjectInitializer);

	/** Called by the voice engine when the player starts an utterance */
	virtual void OnTalkingBegin(UAudioComponent* AudioComponent) override;
};
