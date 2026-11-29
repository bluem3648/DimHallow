#include "Voice/VoiceTravelCleanupSubsystem.h"
#include "Dimhallow.h"
#include "Components/SynthComponent.h"
#include "Engine/World.h"
#include "UObject/UObjectIterator.h"

void UVoiceTravelCleanupSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	CleanupHandle = FWorldDelegates::OnWorldCleanup.AddUObject(this, &ThisClass::HandleWorldCleanup);
}

void UVoiceTravelCleanupSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldCleanup.Remove(CleanupHandle);

	Super::Deinitialize();
}

void UVoiceTravelCleanupSubsystem::HandleWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources)
{
	// the engine's class isn't exported, so it is matched by name
	static const FName VoipComponentClassName(TEXT("VoipListenerSynthComponent"));

	TArray<USynthComponent*> VoiceComponents;

	for (TObjectIterator<USynthComponent> It; It; ++It)
	{
		USynthComponent* Component = *It;

		if (Component->GetWorld() == World && Component->GetClass()->GetFName() == VoipComponentClassName && !Component->IsBeingDestroyed())
		{
			VoiceComponents.Add(Component);
		}
	}

	// destroying unregisters the component and its audio component from the scene.
	// The engine holds them weakly, so it sees them gone and makes new ones in the next world
	for (USynthComponent* Component : VoiceComponents)
	{
		Component->Stop();
		Component->DestroyComponent();
	}

	if (VoiceComponents.Num() > 0)
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Voice] Removed %d voice playback component(s) from %s"), VoiceComponents.Num(), *World->GetName());
	}
}
