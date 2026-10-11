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

	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultSound(TEXT("/Game/Audio/Monster/SW_Footstep.SW_Footstep"));
	if (DefaultSound.Succeeded())
	{
		FootstepSound = DefaultSound.Object;
	}
}

void UFootstepNoiseComponent::BeginPlay()
{
	Super::BeginPlay();

	// every machine works out the footsteps for itself from the owner's movement, so the sound needs no networking
	GetWorld()->GetTimerManager().SetTimer(NoiseTimer, this, &UFootstepNoiseComponent::ReportFootstep, NoiseInterval, true);
}

void UFootstepNoiseComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(NoiseTimer);

	Super::EndPlay(EndPlayReason);
}

void UFootstepNoiseComponent::ReportFootstep()
{
	AActor* Owner = GetOwner();

	// too slow to be heard?
	if (Owner->GetVelocity().SizeSquared2D() < FMath::Square(MinSpeed))
	{
		return;
	}

	// no footsteps in the air
	const ACharacter* Character = Cast<ACharacter>(Owner);

	if (Character && !Character->GetCharacterMovement()->IsMovingOnGround())
	{
		return;
	}

	// the dead make no noise
	const UHealthComponent* Health = Owner->FindComponentByClass<UHealthComponent>();

	if (Health && Health->IsDead())
	{
		return;
	}

	// let players hear it
	if (!AudioComponent)
	{
		AudioComponent = USoundSourceSubsystem::CreateAudioComponent(Owner, FootstepSound, NoiseRadius);
	}

	if (AudioComponent)
	{
		AudioComponent->SetVolumeMultiplier(SoundVolume);
		AudioComponent->SetPitchMultiplier(1.0f + FMath::FRandRange(-PitchVariation, PitchVariation));
		AudioComponent->Play();
	}

	// monsters only listen on the server
	if (Owner->HasAuthority())
	{
		if (USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
		{
			Subsystem->ReportSound(Owner->GetActorLocation(), NoiseRadius, Owner);
		}
	}
}
