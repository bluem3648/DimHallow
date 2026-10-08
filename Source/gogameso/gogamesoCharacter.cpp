// Copyright Epic Games, Inc. All Rights Reserved.

#include "gogamesoCharacter.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/InputComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "gogameso.h"
#include "Interaction/Interactable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

AgogamesoCharacter::AgogamesoCharacter()
{
	// Tick에서 바라보는 대상을 계속 갱신할 수 있도록 합니다.
	PrimaryActorTick.bCanEverTick = true;

	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);

	// Create the first person mesh that will be viewed only by this character's owner
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));

	FirstPersonMesh->SetupAttachment(GetMesh());
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(FName("NoCollision"));

	// Create the Camera Component
	FirstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("First Person Camera"));
	FirstPersonCameraComponent->SetupAttachment(FirstPersonMesh, FName("head"));
	FirstPersonCameraComponent->SetRelativeLocationAndRotation(FVector(-2.8f, 5.89f, 0.0f), FRotator(0.0f, 90.0f, -90.0f));
	FirstPersonCameraComponent->bUsePawnControlRotation = true;
	FirstPersonCameraComponent->bEnableFirstPersonFieldOfView = true;
	FirstPersonCameraComponent->bEnableFirstPersonScale = true;
	FirstPersonCameraComponent->FirstPersonFieldOfView = 70.0f;
	FirstPersonCameraComponent->FirstPersonScale = 0.6f;

	// configure the character comps
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// Configure character movement
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->AirControl = 0.5f;
}

void AgogamesoCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AgogamesoCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AgogamesoCharacter::DoJumpEnd);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AgogamesoCharacter::MoveInput);

		// Looking/Aiming
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AgogamesoCharacter::LookInput);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AgogamesoCharacter::LookInput);

		// 누르는 순간 한 번만 실행합니다. 키를 누르고 있어도 매 프레임 요청하지 않습니다.
		// EnhancedInputComponent는 직접 BindKey 호출을 숨기므로 기본 입력 인터페이스를 사용합니다.
		PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &AgogamesoCharacter::InteractInput);
	}
	else
	{
		UE_LOG(Loggogameso, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}


void AgogamesoCharacter::MoveInput(const FInputActionValue& Value)
{
	// get the Vector2D move axis
	FVector2D MovementVector = Value.Get<FVector2D>();

	// pass the axis values to the move input
	DoMove(MovementVector.X, MovementVector.Y);

}

void AgogamesoCharacter::LookInput(const FInputActionValue& Value)
{
	// get the Vector2D look axis
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// pass the axis values to the aim input
	DoAim(LookAxisVector.X, LookAxisVector.Y);

}

void AgogamesoCharacter::DoAim(float Yaw, float Pitch)
{
	if (GetController())
	{
		// pass the rotation inputs
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AgogamesoCharacter::DoMove(float Right, float Forward)
{
	if (GetController())
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
}

void AgogamesoCharacter::DoJumpStart()
{
	// pass Jump to the character
	Jump();
}

void AgogamesoCharacter::DoJumpEnd()
{
	// pass StopJumping to the character
	StopJumping();
}

void AgogamesoCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    // 내 화면에서 조작하는 캐릭터만 검사합니다.
    // 다른 플레이어의 캐릭터가 내 시선 탐지를 실행하면 안 됩니다.
    if (!IsLocallyControlled())
    {
        return;
    }

    UpdateInteractionTarget();
}

void AgogamesoCharacter::UpdateInteractionTarget()
{
    AActor* NewTarget = nullptr;

    APlayerController* PC = Cast<APlayerController>(GetController());

    // 현재 로비 메뉴는 열릴 때 시점 입력을 차단합니다.
    // 그동안은 탐지도 중단하고 기존 대상을 해제합니다.
    if (PC && !PC->IsLookInputIgnored())
    {
        FVector ViewLocation;
        FRotator ViewRotation;

        // 실제 플레이어 시점의 위치와 방향을 가져옵니다.
        PC->GetPlayerViewPoint(ViewLocation, ViewRotation);

        const FVector TraceEnd =
            ViewLocation + ViewRotation.Vector() * InteractionDistance;

        FCollisionQueryParams QueryParams;

        // 자신의 몸이나 팔이 검사에 걸리지 않도록 제외합니다.
        QueryParams.AddIgnoredActor(this);

        FHitResult Hit;

        // 시점에서 정면으로 선을 쏴서 가장 먼저 막는 물체를 찾습니다.
        // Visibility를 막는 벽이 있으면 그 뒤 아이템은 탐지되지 않습니다.
        const bool bHit = GetWorld()->LineTraceSingleByChannel(
            Hit,
            ViewLocation,
            TraceEnd,
            ECC_Visibility,
            QueryParams
        );

        if (bHit)
        {
            AActor* HitActor = Hit.GetActor();

            // 부딪힌 물체가 상호작용 인터페이스를 구현했는지 확인합니다.
            if (IsValid(HitActor) &&
                HitActor->GetClass()->ImplementsInterface(
                    UInteractable::StaticClass()))
            {
                NewTarget = HitActor;
            }
        }
    }

    // 로그가 매 프레임 쌓이지 않도록 대상이 바뀔 때만 출력합니다.
    if (FocusedInteractable.Get() != NewTarget)
    {
        FocusedInteractable = NewTarget;

        if (IsValid(NewTarget))
        {
            // Execute_를 사용해야 블루프린트에서 재정의한 구현도 호출됩니다.
            const FText Prompt =
                IInteractable::Execute_GetInteractionText(NewTarget);

            UE_LOG(
                Loggogameso,
                Log,
                TEXT("[Interaction] Target: %s / Prompt: %s"),
                *NewTarget->GetName(),
                *Prompt.ToString()
            );
        }
        else
        {
            UE_LOG(
                Loggogameso,
                Log,
                TEXT("[Interaction] Target cleared")
            );
        }
    }
}

void AgogamesoCharacter::InteractInput()
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	// 내 캐릭터만 처리하며, 메뉴가 열려 시점 입력이 차단된 동안은 무시합니다.
	if (!IsLocallyControlled() || !PC || PC->IsLookInputIgnored())
	{
		return;
	}

	// 이전 프레임의 대상을 신뢰하지 않고, 키를 누른 시점의 거리와 시선을 재검사합니다.
	UpdateInteractionTarget();
	AActor* Target = FocusedInteractable.Get();
	if (!IsValid(Target))
	{
		return;
	}

	// 3-1은 입력 확인까지만 합니다. 서버 획득 요청과 인벤토리는 다음 단계입니다.
	UE_LOG(Loggogameso, Log, TEXT("[Interaction] E pressed on: %s"), *Target->GetName());
}

FText AgogamesoCharacter::GetInteractionPrompt() const
{
	const APlayerController* PC =
		Cast<APlayerController>(GetController());

	// 내 캐릭터가 아니거나 메뉴가 열려 있으면 표시하지 않습니다.
	if (!IsLocallyControlled() || !PC || PC->IsLookInputIgnored())
	{
		return FText::GetEmpty();
	}

	AActor* Target = FocusedInteractable.Get();

	// 바라보는 대상이 없거나 파괴되었으면 빈 문구를 반환합니다.
	if (!IsValid(Target) ||
		!Target->GetClass()->ImplementsInterface(
			UInteractable::StaticClass()))
	{
		return FText::GetEmpty();
	}

	// 대상이 제공하는 "줍기", "열기" 같은 문구를 읽습니다.
	const FText ActionText =
		IInteractable::Execute_GetInteractionText(Target);

	if (ActionText.IsEmpty())
	{
		return FText::GetEmpty();
	}

	// 예: "줍기" → "E: 줍기"
	return FText::Format(
		NSLOCTEXT("Interaction", "KeyboardPrompt", "E: {0}"),
		ActionText
	);
}
