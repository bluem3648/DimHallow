#include "Monster/SoundSourceSubsystem.h"
#include "Monster/SoundSourceComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "HAL/IConsoleManager.h"
#include "DrawDebugHelpers.h"

static TAutoConsoleVariable<int32> CVarShowSoundSources(
	TEXT("Monster.ShowSoundSources"),
	0,
	TEXT("If 1, draws the range in which monsters hear each noise and sound source."));

void USoundSourceSubsystem::RegisterSoundSource(USoundSourceComponent* SoundSource)
{
	SoundSources.AddUnique(SoundSource);
}

void USoundSourceSubsystem::UnregisterSoundSource(USoundSourceComponent* SoundSource)
{
	SoundSources.Remove(SoundSource);
}

void USoundSourceSubsystem::ReportSound(const FVector& Location, float Radius, AActor* Instigator, EMonsterSoundKind Kind, float Decibels)
{
	// monsters only listen on the server
	if (GetWorld()->GetNetMode() == NM_Client || Radius <= 0.0f)
	{
		return;
	}

#if ENABLE_DRAW_DEBUG
	if (ShouldShowDebug())
	{
		DrawDebugSphere(GetWorld(), Location, Radius, 16, FColor::Orange, false, 0.3f, 0, 1.0f);
	}
#endif

	FMonsterSound Sound;
	Sound.Location = Location;
	Sound.Radius = Radius;
	Sound.Instigator = Instigator;
	Sound.Kind = Kind;
	Sound.Decibels = Decibels;

	OnSoundReported.Broadcast(Sound);
}

bool USoundSourceSubsystem::IsPointCalmed(const FVector& Point) const
{
	for (const TWeakObjectPtr<USoundSourceComponent>& WeakSource : SoundSources)
	{
		const USoundSourceComponent* Source = WeakSource.Get();

		if (Source && Source->bCalmsMonsters && Source->IsPlaying() && Source->IsPointInRange(Point))
		{
			return true;
		}
	}

	return false;
}

void USoundSourceSubsystem::ToggleCalmingSounds()
{
	for (const TWeakObjectPtr<USoundSourceComponent>& WeakSource : SoundSources)
	{
		USoundSourceComponent* Source = WeakSource.Get();

		if (Source && Source->bCalmsMonsters)
		{
			Source->SetPlaying(!Source->IsPlaying());
		}
	}
}

UAudioComponent* USoundSourceSubsystem::CreateAudioComponent(AActor* Owner, USoundBase* Sound, float Radius)
{
	if (!Owner || !Sound || Owner->GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}

	UAudioComponent* Audio = NewObject<UAudioComponent>(Owner);
	Audio->bAutoActivate = false;
	Audio->bAutoDestroy = false;
	Audio->SetSound(Sound);

	Audio->bOverrideAttenuation = true;
	Audio->AttenuationOverrides = MakeAttenuation(Radius);

	Audio->SetupAttachment(Owner->GetRootComponent());
	Audio->RegisterComponent();

	return Audio;
}

FSoundAttenuationSettings USoundSourceSubsystem::MakeAttenuation(float Radius)
{
	// full volume close by, silent at the radius
	FSoundAttenuationSettings Attenuation;
	Attenuation.bAttenuate = true;
	Attenuation.bSpatialize = true;
	Attenuation.AttenuationShape = EAttenuationShape::Sphere;
	Attenuation.AttenuationShapeExtents = FVector(Radius * 0.1f);
	Attenuation.FalloffDistance = Radius * 0.9f;

	return Attenuation;
}

bool USoundSourceSubsystem::ShouldShowDebug()
{
	return CVarShowSoundSources.GetValueOnGameThread() != 0;
}
