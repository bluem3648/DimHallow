#include "Interaction/MovingSound.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Dimhallow.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace
{
	/** Ground speeds where the loop starts and where it stops, apart so it doesn't flicker on and off */
	constexpr float MovingSoundStartSpeed = 30.0f;
	constexpr float MovingSoundStopSpeed = 15.0f;
}

void FMovingSound::Update(USceneComponent* Body, USoundBase* Loop, float DeltaSeconds, float FullVolumeSpeed, float Radius, float Volume)
{
	if (!Body || !Loop || Body->GetNetMode() == NM_DedicatedServer || DeltaSeconds <= 0.0f) return;
	const FVector Spot = Body->GetComponentLocation();
	if (Followed.Get() != Body)
	{
		Stop();
		Followed = Body;
		LastSpot = Spot;
		return;
	}
	// 순간 이동은 움직인 것으로 치지 않습니다. 복제된 움직임은 뚝뚝 끊기므로 빠르기를 부드럽게 따라갑니다
	const float Moved = FVector::Dist2D(Spot, LastSpot);
	LastSpot = Spot;
	Speed = FMath::FInterpTo(Speed, Moved > 200.0f ? 0.0f : Moved / DeltaSeconds, DeltaSeconds, 8.0f);
	if (Audio.IsValid())
	{
		if (Speed < MovingSoundStopSpeed)
		{
			Audio->FadeOut(0.2f, 0.0f);
			Audio.Reset();
			return;
		}
	}
	else
	{
		RetryDelay -= DeltaSeconds;
		if (Speed < MovingSoundStartSpeed || RetryDelay > 0.0f) return;
		RetryDelay = 0.5f;
		UE_LOG(LogDimhallow, Verbose, TEXT("[Sound] %s starts at %.0f cm/s"), *Loop->GetName(), Speed);
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(Radius);
		// 매번 같은 데서 시작하지 않게 아무 데서나 이어서 틉니다
		Audio = UGameplayStatics::SpawnSoundAttached(Loop, Body, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true,
			1.0f, 1.0f, FMath::FRandRange(0.0f, FMath::Min(Loop->GetDuration(), 30.0f) * 0.8f), Attenuation);
	}
	if (Audio.IsValid()) Audio->SetVolumeMultiplier(Volume * FMath::Clamp(Speed / FMath::Max(FullVolumeSpeed, 1.0f), 0.25f, 1.0f));
}

void FMovingSound::Stop()
{
	if (Audio.IsValid()) Audio->FadeOut(0.2f, 0.0f);
	Audio.Reset();
	Followed.Reset();
	Speed = 0.0f;
}
