#include "Voice/VoiceTalker.h"

UVoiceTalker::UVoiceTalker(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UVoiceTalker::OnTalkingBegin(UAudioComponent* AudioComponent)
{
	OnTalkingBeginNative.Broadcast(AudioComponent);

	Super::OnTalkingBegin(AudioComponent);
}
