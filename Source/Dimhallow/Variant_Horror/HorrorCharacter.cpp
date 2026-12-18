// Copyright Epic Games, Inc. All Rights Reserved.


#include "Variant_Horror/HorrorCharacter.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "Monster/FootstepNoiseComponent.h"
#include "Monster/HealthComponent.h"
#include "Variant_Horror/HitEffectComponent.h"
#include "Voice/VoiceChatComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AHorrorCharacter::AHorrorCharacter()
{
	// the flashlight is an item now (AFlashlightItem), picked up from the world

	// heavy breathing once the stamina runs out
	static ConstructorHelpers::FObjectFinder<USoundBase> Breath(TEXT("/Game/Audio/Player/Player_StaminaBreath.Player_StaminaBreath"));
	ExhaustedSound = Breath.Object;

	// let monsters hear us run
	FootstepNoise = CreateDefaultSubobject<UFootstepNoiseComponent>(TEXT("FootstepNoise"));

	// let nearby players and monsters hear us talk
	VoiceChat = CreateDefaultSubobject<UVoiceChatComponent>(TEXT("VoiceChat"));

	// create the health component
	Health = CreateDefaultSubobject<UHealthComponent>(TEXT("Health"));

	// create the hit effect component
	HitEffect = CreateDefaultSubobject<UHitEffectComponent>(TEXT("HitEffect"));
}

void AHorrorCharacter::BeginPlay()
{
	Super::BeginPlay();

	// initialize sprint meter to max
	SprintMeter = SprintTime;

	// Initialize the walk speed
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

	// start the sprint tick timer
	if (HasAuthority()) GetWorld()->GetTimerManager().SetTimer(SprintTimer, this, &AHorrorCharacter::SprintFixedTick, FMath::Max(SprintFixedTickTime, 0.01f), true);
}

void AHorrorCharacter::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	// clear the sprint timer
	GetWorld()->GetTimerManager().ClearTimer(SprintTimer);
}

void AHorrorCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Sprinting
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &AHorrorCharacter::DoStartSprint);
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &AHorrorCharacter::DoEndSprint);
	}
}

void AHorrorCharacter::DoStartSprint()
{
    if (IsLocallyControlled()) ServerSetSprinting(true);
}
void AHorrorCharacter::DoEndSprint()
{
    if (IsLocallyControlled()) ServerSetSprinting(false);
}
void AHorrorCharacter::ServerSetSprinting_Implementation(bool bRequested)
{
    const auto* PC = Cast<APlayerController>(GetController());
    bSprinting = bRequested && CanPlay() && PC && PC->GetPawn() == this && !PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored();
    OnRep_Sprint();
    ForceNetUpdate();
}
void AHorrorCharacter::SprintFixedTick()
{
    if (!HasAuthority()) return;
    const auto* PC = Cast<APlayerController>(GetController());
    if (!CanPlay() || !PC || PC->IsMoveInputIgnored() || PC->IsLookInputIgnored()) bSprinting = false;
    const float Capacity = FMath::Max(SprintTime, 0.01f);
    const float Step = FMath::Max(SprintFixedTickTime, 0.01f);
    if (bSprinting && !bRecovering && GetVelocity().Size2D() > WalkSpeed)
    {
        SprintMeter = FMath::Max(SprintMeter - Step, 0.f);
        if (SprintMeter <= 0.f) bRecovering = true;
    }
    else
    {
        SprintMeter = FMath::Min(SprintMeter + Step, Capacity);
        if (SprintMeter >= Capacity) bRecovering = false;
    }
    OnRep_Sprint();
}
void AHorrorCharacter::OnRep_Sprint()
{
    // out of breath the moment the stamina runs out, heard by everyone nearby
    if (bRecovering && !bWasRecovering && ExhaustedSound && GetNetMode() != NM_DedicatedServer)
    {
        USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
        Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(ExhaustedSoundRadius);
        UGameplayStatics::SpawnSoundAttached(ExhaustedSound, GetRootComponent(), NAME_None, FVector(0, 0, 60), EAttachLocation::KeepRelativeOffset, true, IsLocallyControlled() ? ExhaustedSoundVolume : ExhaustedSoundOthersVolume, 1.f, 0.f, Attenuation);
    }
    bWasRecovering = bRecovering;
    GetCharacterMovement()->MaxWalkSpeed = bRecovering ? RecoveringWalkSpeed : bSprinting ? SprintSpeed : WalkSpeed;
    OnSprintStateChanged.Broadcast(bSprinting && !bRecovering && CanPlay());
    OnSprintMeterUpdated.Broadcast(FMath::Clamp(SprintMeter / FMath::Max(SprintTime, 0.01f), 0.f, 1.f));
}
void AHorrorCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHorrorCharacter, bSprinting);
    DOREPLIFETIME(AHorrorCharacter, bRecovering);
    DOREPLIFETIME_CONDITION(AHorrorCharacter, SprintMeter, COND_OwnerOnly);
}
