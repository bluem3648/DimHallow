#include "Interaction/LiftRideSound.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace
{
	/** How long after a moment we still play the sound meant for it. Later than this, the moment was missed */
	constexpr float LateWindow = 0.5f;

	UAudioComponent* PlayOn(const UObject* WorldContext, USceneComponent* AttachTo, USoundBase* Sound, const FLiftRideSound::FSettings& Settings)
	{
		if (!Sound || !AttachTo) return nullptr;
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(Settings.Radius);
		return UGameplayStatics::SpawnSoundAttached(Sound, AttachTo, NAME_None, FVector(0, 0, 50), EAttachLocation::KeepRelativeOffset,
			true, Settings.Volume, 1.0f, 0.0f, Attenuation);
	}
}

void FLiftRideSound::Update(const UObject* WorldContext, USceneComponent* AttachTo, float Elapsed, float Duration, const FSettings& Settings)
{
	if (Elapsed < 0.0f) return;
	if (!bStarted)
	{
		bStarted = true;
		// 처음 본 때가 이미 한참 움직이는 중이면(늦게 들어온 사람) 이번에는 소리를 내지 않습니다
		if (Elapsed < LateWindow) MoveAudio = PlayOn(WorldContext, AttachTo, Settings.Move, Settings);
	}
	if (!Settings.Arrive || bArrived) return;
	// 멈추며 잠기는 소리가 리프트가 서는 순간에 오도록, 그만큼 먼저 넘겨받습니다
	const float ArriveAt = FMath::Max(0.0f, Duration - Settings.ArriveLead);
	if (Elapsed < ArriveAt) return;
	bArrived = true;
	if (UAudioComponent* Move = MoveAudio.Get()) Move->FadeOut(0.4f, 0.0f);
	MoveAudio = nullptr;
	if (Elapsed < ArriveAt + LateWindow) PlayOn(WorldContext, AttachTo, Settings.Arrive, Settings);
}

void FLiftRideSound::Reset()
{
	if (UAudioComponent* Move = MoveAudio.Get()) Move->Stop();
	MoveAudio = nullptr;
	bStarted = false;
	bArrived = false;
}
