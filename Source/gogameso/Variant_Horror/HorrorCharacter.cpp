// Copyright Epic Games, Inc. All Rights Reserved.


#include "Variant_Horror/HorrorCharacter.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "Monster/LightSourceComponent.h"
#include "Monster/FootstepNoiseComponent.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Monster/HealthComponent.h"
#include "Variant_Horror/HitEffectComponent.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"

AHorrorCharacter::AHorrorCharacter()
{
	// create the spotlight
	SpotLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("SpotLight"));
	SpotLight->SetupAttachment(GetFirstPersonCameraComponent());

	SpotLight->SetRelativeLocationAndRotation(FVector(30.0f, 17.5f, -5.0f), FRotator(-18.6f, -1.3f, 5.26f));
	// bright enough to read clearly against other lights, with a tight falloff
	// so the visible beam matches the cone monsters perceive
	SpotLight->SetIntensityUnits(ELightUnits::Candelas);
	SpotLight->Intensity = 2000.0f;
	SpotLight->AttenuationRadius = 1050.0f;
	SpotLight->InnerConeAngle = 27.0f;
	SpotLight->OuterConeAngle = 30.0f;

	// let monsters perceive the spotlight
	LightSource = CreateDefaultSubobject<ULightSourceComponent>(TEXT("LightSource"));

	// monsters keep coming for the flashlight for as long as it's on
	LightSource->bIgnoreAfterAttack = false;

	// let monsters hear us run
	FootstepNoise = CreateDefaultSubobject<UFootstepNoiseComponent>(TEXT("FootstepNoise"));

	// create the health component
	Health = CreateDefaultSubobject<UHealthComponent>(TEXT("Health"));

	// create the hit effect component
	HitEffect = CreateDefaultSubobject<UHitEffectComponent>(TEXT("HitEffect"));
}

void AHorrorCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AHorrorCharacter, bFlashlightOn);
}

void AHorrorCharacter::BeginPlay()
{
	Super::BeginPlay();

	// match the spotlight to the initial flashlight state
	UpdateFlashlight();

	// initialize sprint meter to max
	SprintMeter = SprintTime;

	// Initialize the walk speed
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

	// start the sprint tick timer
	GetWorld()->GetTimerManager().SetTimer(SprintTimer, this, &AHorrorCharacter::SprintFixedTick, SprintFixedTickTime, true);
}

void AHorrorCharacter::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	// clear the sprint timer
	GetWorld()->GetTimerManager().ClearTimer(SprintTimer);
}

void AHorrorCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// the camera only follows the player's view on the machine that owns this character.
	// everywhere else, aim it by hand so the flashlight attached to it points where that player is looking.
	// the server needs this for monsters to perceive the light correctly, other players to see the beam
	if (!IsLocallyControlled())
	{
		const FRotator AimRotation = GetController() ? GetControlRotation() : GetBaseAimRotation();

		GetFirstPersonCameraComponent()->SetWorldRotation(AimRotation);
	}
}

void AHorrorCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// test only: stands in for the music box item until it exists
	PlayerInputComponent->BindKey(EKeys::G, IE_Pressed, this, &AHorrorCharacter::DoToggleCalmingSounds);

	// test only: stands in for the shotgun until it exists
	PlayerInputComponent->BindKey(EKeys::T, IE_Pressed, this, &AHorrorCharacter::DoTestShoot);

	{
		// Set up action bindings
		if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
		{
			// Sprinting
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &AHorrorCharacter::DoStartSprint);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &AHorrorCharacter::DoEndSprint);

			// Flashlight
			if (FlashlightAction)
			{
				EnhancedInputComponent->BindAction(FlashlightAction, ETriggerEvent::Started, this, &AHorrorCharacter::DoToggleFlashlight);
			}

		}
	}
}

void AHorrorCharacter::DoToggleCalmingSounds()
{
	ServerToggleCalmingSounds();
}

void AHorrorCharacter::ServerToggleCalmingSounds_Implementation()
{
	if (USoundSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
	{
		Subsystem->ToggleCalmingSounds();
	}
}

void AHorrorCharacter::DoTestShoot()
{
	ServerTestShoot();
}

void AHorrorCharacter::ServerTestShoot_Implementation()
{
	const float TestShotRange = 5000.0f;

	const FVector Start = GetPawnViewLocation();
	const FVector Direction = GetBaseAimRotation().Vector();
	const FVector End = Start + Direction * TestShotRange;

	// pawn capsules ignore the visibility channel, so trace by object type to hit monsters
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(TestShot), false, this);

	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, ObjectParams, QueryParams);

#if ENABLE_DRAW_DEBUG
	DrawDebugLine(GetWorld(), Start, bHit ? Hit.ImpactPoint : End, FColor::Red, false, 0.5f, 0, 2.0f);
#endif

	if (bHit && Hit.GetActor())
	{
		UGameplayStatics::ApplyPointDamage(Hit.GetActor(), 1.0f, Direction, Hit, GetController(), this, UDamageType::StaticClass());
	}
}

void AHorrorCharacter::DoStartSprint()
{
	// set the sprinting flag
	bSprinting = true;

	// are we out of recovery mode?
	if (!bRecovering)
	{
		// set the sprint walk speed
		GetCharacterMovement()->MaxWalkSpeed = SprintSpeed;

		// call the sprint state changed delegate
		OnSprintStateChanged.Broadcast(true);
	}

}

void AHorrorCharacter::DoEndSprint()
{
	// set the sprinting flag
	bSprinting = false;

	// are we out of recovery mode?
	if (!bRecovering)
	{
		// set the default walk speed
		GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

		// call the sprint state changed delegate
		OnSprintStateChanged.Broadcast(false);
	}
}

void AHorrorCharacter::SprintFixedTick()
{
	// are we out of recovery, still have stamina and are moving faster than our walk speed?
	if (bSprinting && !bRecovering && GetVelocity().Length() > WalkSpeed)
	{

		// do we still have meter to burn?
		if (SprintMeter > 0.0f)
		{
			// update the sprint meter
			SprintMeter = FMath::Max(SprintMeter - SprintFixedTickTime, 0.0f);

			// have we run out of stamina?
			if (SprintMeter <= 0.0f)
			{
				// raise the recovering flag
				bRecovering = true;

				// set the recovering walk speed
				GetCharacterMovement()->MaxWalkSpeed = RecoveringWalkSpeed;
			}
		}
		
	} else {

		// recover stamina
		SprintMeter = FMath::Min(SprintMeter + SprintFixedTickTime, SprintTime);

		if (SprintMeter >= SprintTime)
		{
			// lower the recovering flag
			bRecovering = false;

			// set the walk or sprint speed depending on whether the sprint button is down
			GetCharacterMovement()->MaxWalkSpeed = bSprinting ? SprintSpeed : WalkSpeed;

			// update the sprint state depending on whether the button is down or not
			OnSprintStateChanged.Broadcast(bSprinting);
		}

	}

	// broadcast the sprint meter updated delegate
	OnSprintMeterUpdated.Broadcast(SprintMeter / SprintTime);

}

void AHorrorCharacter::DoToggleFlashlight()
{
	// flip locally right away so the owning player doesn't wait on the server
	bFlashlightOn = !bFlashlightOn;
	UpdateFlashlight();

	if (!HasAuthority())
	{
		ServerSetFlashlightOn(bFlashlightOn);
	}
}

void AHorrorCharacter::ServerSetFlashlightOn_Implementation(bool bOn)
{
	bFlashlightOn = bOn;
	UpdateFlashlight();
}

void AHorrorCharacter::OnRep_FlashlightOn()
{
	UpdateFlashlight();
}

void AHorrorCharacter::UpdateFlashlight()
{
	// monsters only perceive the light source while the spotlight is visible
	SpotLight->SetVisibility(bFlashlightOn);
}
