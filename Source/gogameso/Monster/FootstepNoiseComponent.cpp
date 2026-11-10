#include "Monster/FootstepNoiseComponent.h"
#include "Monster/HealthComponent.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"

UFootstepNoiseComponent::UFootstepNoiseComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultSound(TEXT("/Game/Audio/Footstep/Footstep_Grass.Footstep_Grass"));
	if (DefaultSound.Succeeded())
	{
		FootstepSound = DefaultSound.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultWalkSound(TEXT("/Game/Audio/Footstep/Footstep_Grass.Footstep_Grass"));
	if (DefaultWalkSound.Succeeded())
	{
		WalkSound = DefaultWalkSound.Object;
	}
}

void UFootstepNoiseComponent::BeginPlay()
{
	Super::BeginPlay();

	// every machine works out the footsteps for itself from the owner's movement, so the sound needs no networking
	GetWorld()->GetTimerManager().SetTimer(NoiseTimer, this, &UFootstepNoiseComponent::ReportFootstep, IdleCheckInterval, false);
}

void UFootstepNoiseComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// the world can already be gone when the actor is torn down from the editor, such as when its asset is reloaded
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(NoiseTimer);

	Super::EndPlay(EndPlayReason);
}

void UFootstepNoiseComponent::ReportFootstep()
{
	AActor* Owner = GetOwner();

	// walking and running step at their own pace, so the next step is scheduled from here every time
	float NextStepDelay = IdleCheckInterval;

	if (CanMakeFootsteps())
	{
		const float SpeedSquared = Owner->GetVelocity().SizeSquared2D();

		if (SpeedSquared >= FMath::Square(MinSpeed))
		{
			NextStepDelay = NoiseInterval;

			// let players hear it
			PlayStep(AudioComponent, FootstepSound, NoiseRadius, SoundVolume);

			// monsters only listen on the server
			if (Owner->HasAuthority())
			{
				if (USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
				{
					Subsystem->ReportSound(Owner->GetActorLocation(), NoiseRadius, Owner);
				}
			}
		}
		else if (SpeedSquared >= FMath::Square(WalkMinSpeed))
		{
			NextStepDelay = WalkInterval;

			// walking is only for players to hear. Monsters are never told about it
			PlayStep(WalkAudioComponent, WalkSound, WalkSoundRadius, WalkSoundVolume);
		}
	}

	GetWorld()->GetTimerManager().SetTimer(NoiseTimer, this, &UFootstepNoiseComponent::ReportFootstep, FMath::Max(NextStepDelay, 0.05f), false);
}

bool UFootstepNoiseComponent::CanMakeFootsteps() const
{
	const AActor* Owner = GetOwner();

	// no footsteps in the air
	const ACharacter* Character = Cast<ACharacter>(Owner);

	if (Character && !Character->GetCharacterMovement()->IsMovingOnGround())
	{
		return false;
	}

	// the dead make no noise
	const UHealthComponent* Health = Owner->FindComponentByClass<UHealthComponent>();

	return !Health || !Health->IsDead();
}

void UFootstepNoiseComponent::PlayStep(UAudioComponent*& Audio, USoundBase* Sound, float Radius, float Volume)
{
	if (!Audio)
	{
		Audio = USoundSourceSubsystem::CreateAudioComponent(GetOwner(), Sound, Radius);
	}

	if (Audio)
	{
		Audio->SetVolumeMultiplier(Volume);
		Audio->SetPitchMultiplier(1.0f + FMath::FRandRange(-PitchVariation, PitchVariation));
		Audio->Play();
	}
}
