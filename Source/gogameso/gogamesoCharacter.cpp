// Copyright Epic Games, Inc. All Rights Reserved.

#include "gogamesoCharacter.h"
#include "Match/RoundState.h"
#include "Components/CapsuleComponent.h"
#include "Interaction/ExitGateActor.h"
#include "Net/UnrealNetwork.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InputComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "gogameso.h"
#include "Interaction/Interactable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Interaction/InteractionTestActor.h"
#include "Interaction/GeneratorActor.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"

AgogamesoCharacter::AgogamesoCharacter()
{
	// 두 슬롯 모두 빈 상태로 시작합니다. 슬롯 변경은 서버만 수행합니다.
	InventorySlots.SetNum(2);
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

	// 표현 전용 컴포넌트입니다. 월드 아이템을 재생성하거나 네트워크에 복제하지 않습니다.
	LocalHeldMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LocalHeldMesh"));
	LocalHeldMesh->SetupAttachment(FirstPersonMesh);
	LocalHeldMesh->SetOnlyOwnerSee(true);
	LocalHeldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LocalHeldMesh->SetGenerateOverlapEvents(false);
	LocalHeldMesh->SetCastShadow(false);
	LocalHeldMesh->SetVisibility(false);
	LocalHeldMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;

	// 각 컴퓨터가 복제된 장착 종류로 외형을 구성합니다. 컴포넌트 자체는 복제하지 않습니다.
	ThirdPersonHeldMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ThirdPersonHeldMesh"));
	ThirdPersonHeldMesh->SetupAttachment(GetMesh());
	ThirdPersonHeldMesh->SetOwnerNoSee(true);
	ThirdPersonHeldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ThirdPersonHeldMesh->SetGenerateOverlapEvents(false);
	ThirdPersonHeldMesh->SetCastShadow(false);
	ThirdPersonHeldMesh->SetVisibility(false);
	ThirdPersonHeldMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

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
		PlayerInputComponent->BindKey(EKeys::One, IE_Pressed, this, &AgogamesoCharacter::SelectFirstSlot);
		PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AgogamesoCharacter::SelectSecondSlot);
		PlayerInputComponent->BindKey(EKeys::G, IE_Pressed, this, &AgogamesoCharacter::DropItemInput);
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
	if (!CanPlay()) return;
	if (GetController())
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
}

void AgogamesoCharacter::DoJumpStart()
{
	if (!CanPlay()) return;
	if (RepairGenerator)
	{
		// 수리 중에는 스페이스바가 점프 대신 스킬 체크 입력입니다. 한 체크당 한 번만 전송합니다.
		if (IsLocallyControlled() && SkillCheck.bActive && LastSubmittedSkillId != SkillCheck.Id)
		{
			LastSubmittedSkillId = SkillCheck.Id;
			ServerSubmitSkillCheck(SkillCheck.Id, GetRepairClock());
		}
		return;
	}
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
	TickLife();

	if (HasAuthority() && bDisconnectDropPending)
	{
		// 배치할 공간이 없으면 소지 데이터를 유지하고 1초마다 다시 시도합니다.
		DisconnectDropRetrySeconds -= DeltaSeconds;
		if (DisconnectDropRetrySeconds <= 0.0f && !GetWorld()->bIsTearingDown &&
			GetWorld()->NextURL.IsEmpty() && !GetWorld()->IsInSeamlessTravel())
		{
			DisconnectDropRetrySeconds = 1.0f;
			if (TryDropRemainingInventory()) Destroy();
		}
		return;
	}

	// 소유권 변경도 처리합니다. 실제 메시 갱신은 표시할 아이템 종류가 바뀔 때만 합니다.
	RefreshLocalHeldItem();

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
    if (CanPlay() && PC && !PC->IsLookInputIgnored())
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
                const auto* OtherPlayer = Cast<AgogamesoCharacter>(HitActor);
                if (!OtherPlayer || (OtherPlayer->IsDowned() && !OtherPlayer->IsEliminated())) NewTarget = HitActor;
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
	if (!CanPlay()) return;
	const APlayerController* PC = Cast<APlayerController>(GetController());
	// 내 캐릭터만 처리하며, 메뉴가 열려 시점 입력이 차단된 동안은 무시합니다.
	if (!IsLocallyControlled() || !PC || PC->IsLookInputIgnored())
	{
		return;
	}

	if (RepairGenerator) { CancelRepair(); return; }
	// 이전 프레임의 대상을 신뢰하지 않고, 키를 누른 시점의 거리와 시선을 재검사합니다.
	UpdateInteractionTarget();
	AActor* Target = FocusedInteractable.Get();
	if (!IsValid(Target))
	{
		return;
	}

	// 이 로그는 E키를 누른 플레이어 쪽에서 출력합니다.
	UE_LOG(
		Loggogameso,
		Log,
		TEXT("[Interaction] Sending interaction request: %s"),
		*Target->GetName()
	);

	// 호출은 내 캐릭터에서 하지만, 함수 본문은 서버에서 실행됩니다.
	// _Implementation을 직접 호출하지 않습니다.
	ServerRequestInteract(Target);
}

FText AgogamesoCharacter::GetInteractionPrompt() const
{
	if (!CanPlay()) return FText::GetEmpty();
	const APlayerController* PC =
		Cast<APlayerController>(GetController());

	// 내 캐릭터가 아니거나 메뉴가 열려 있으면 표시하지 않습니다.
	if (!IsLocallyControlled() || !PC || PC->IsLookInputIgnored())
	{
		return FText::GetEmpty();
	}

	if (RepairGenerator) return NSLOCTEXT("Generator", "StopRepair", "E: 수리 중단 / SPACE: 스킬 체크");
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

void AgogamesoCharacter::ServerRequestInteract_Implementation(AActor* Target)
{
	ProcessInteractionRequest(Target);
}

bool AgogamesoCharacter::ProcessInteractionRequest(AActor* Target)
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!HasAuthority() || !CanPlay() || bDisconnectDropPending || IsActorBeingDestroyed() || !PC ||
		PC->GetPawn() != this || PC->IsLookInputIgnored()) return false;
	// 요청이 도착하기 전에 대상이 제거되었을 수도 있습니다.
	if (!IsValid(Target) || Target->IsActorBeingDestroyed())
	{
		UE_LOG(Loggogameso, Warning,
			TEXT("[Interaction][Server] Rejected: invalid target"));
		return false;
	}

	// 서버에서 지원하는 대상만 허용합니다. 안내 인터페이스만 구현한 액터는 실행하지 않습니다.
	AInteractionTestActor* Item = Cast<AInteractionTestActor>(Target);

	AGeneratorActor* Generator = Cast<AGeneratorActor>(Target);
	AExitGateActor* Exit = Cast<AExitGateActor>(Target);
	AgogamesoCharacter* DownedPlayer = Cast<AgogamesoCharacter>(Target);
	if (!IsValid(Item) && !IsValid(Generator) && !IsValid(Exit) && !IsValid(DownedPlayer))
	{
		UE_LOG(Loggogameso, Warning,
			TEXT("[Interaction][Server] Rejected: unsupported interactable"));
		return false;
	}

	// 클라이언트가 보내준 좌표를 사용하지 않습니다.
	// 서버에 있는 캐릭터의 눈 위치와 대상 위치로 검사합니다.
	const FVector Start = GetPawnViewLocation();
	const FVector End = Target->GetActorLocation();

	FCollisionQueryParams QueryParams;

	// 검사하는 캐릭터 자신의 몸은 제외합니다.
	// 아이템은 제외하면 안 됩니다. 아이템에 닿는지 확인해야 합니다.
	QueryParams.AddIgnoredActor(this);

	FHitResult Hit;

	const bool bHit = GetWorld()->LineTraceSingleByChannel(
		Hit,
		Start,
		End,
		ECC_Visibility,
		QueryParams
	);

	// 선이 가장 먼저 맞힌 물체가 요청한 대상이어야 합니다.
	// 벽이나 다른 물체가 먼저 맞으면 상호작용을 거부합니다.
	if (!bHit || Hit.GetActor() != Target)
	{
		UE_LOG(Loggogameso, Warning,
			TEXT("[Interaction][Server] Rejected: target not reachable / Target: %s / Hit: %s"),
			*GetNameSafe(Target), *GetNameSafe(Hit.GetActor()));
		return false;
	}

	// 아이템 중심이 아니라 실제 충돌 표면까지의 거리를 계산합니다.
	const float Distance = FVector::Distance(Start, Hit.ImpactPoint);

	if (Distance > InteractionDistance)
	{
		UE_LOG(Loggogameso, Warning,
			TEXT("[Interaction][Server] Rejected: too far (%.1f cm)"),
			Distance);
		return false;
	}

	// 발전기는 인벤토리에 넣지 않습니다. 같은 검사 뒤 서버 발전기 처리로 분기합니다.
	if (Generator) return Generator->HandleInteractionRequest(this);
	if (Exit) return Exit->TryEscape(this);
	if (DownedPlayer) return DownedPlayer->ReviveBy(this);

	// 빈 슬롯은 클라이언트의 주장이 아닌 서버 데이터로 검사합니다.
	int32 EmptySlot = INDEX_NONE;
	for (int32 Index = 0; Index < InventorySlots.Num(); ++Index)
	{
		if (InventorySlots[Index] == nullptr)
		{
			EmptySlot = Index;
			break;
		}
	}
	if (EmptySlot == INDEX_NONE)
	{
		UE_LOG(Loggogameso, Warning, TEXT("[Interaction][Server] Rejected: inventory full"));
		return false;
	}

	// 제거 전에 종류와 로그용 이름을 보관합니다. 제거 실패 시 슬롯을 되돌립니다.
	const FString ItemName = Item->GetName();
	InventorySlots[EmptySlot] = Item->GetClass();
	if (!Item->Destroy())
	{
		InventorySlots[EmptySlot] = nullptr;
		UE_LOG(Loggogameso, Warning, TEXT("[Interaction][Server] Rejected: destroy failed"));
		return false;
	}

	UE_LOG(Loggogameso, Log, TEXT("[Interaction][Server] Picked up: %s / Slot: %d"),
		*ItemName, EmptySlot + 1);
	// 방장 자신의 슬롯은 복제 수신 알림이 없으므로 직접 표시를 갱신합니다.
	UpdateEquipmentFromInventory();
	if (IsLocallyControlled()) OnRep_InventorySlots();
	ForceNetUpdate();
	return true;
}

void AgogamesoCharacter::DropItemInput()
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!IsLocallyControlled() || !PC || PC->IsLookInputIgnored()) return;
	ServerDropSelectedItem();
}

void AgogamesoCharacter::ServerDropSelectedItem_Implementation()
{
	if (!CanPlay() || bDisconnectDropPending) return;
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || PC->GetPawn() != this || PC->IsLookInputIgnored() || IsActorBeingDestroyed() ||
		!InventorySlots.IsValidIndex(SelectedSlotIndex) || !InventorySlots[SelectedSlotIndex]) return;

	TryDropInventorySlot(SelectedSlotIndex, false);
}

bool AgogamesoCharacter::TryDropInventorySlot(int32 SlotIndex, bool bAllowStacking)
{
	if (!HasAuthority() || !InventorySlots.IsValidIndex(SlotIndex) || !InventorySlots[SlotIndex]) return false;
	const TSubclassOf<AInteractionTestActor> ItemClass = InventorySlots[SlotIndex];
	const UStaticMeshComponent* ItemMesh = ItemClass->GetDefaultObject<AInteractionTestActor>()->GetItemMesh();
	if (!ItemMesh || !ItemMesh->GetStaticMesh()) return false;

	// 현재 아이템은 물리 시뮬레이션이 없으므로 캐릭터 바로 아래 바닥에 내려놓습니다.
	// 클래스 기본 메시 크기로 검사하여 바닥이나 벽에 파묻히는 위치는 거부합니다.
	const FVector ItemScale = ItemMesh->GetRelativeScale3D();
	const FBoxSphereBounds Bounds = ItemMesh->CalcBounds(FTransform(FQuat::Identity, FVector::ZeroVector, ItemScale));
	const FVector Extent = Bounds.BoxExtent.ComponentMax(FVector(1.0f));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DropItem), false, this);
	// 카메라나 바라보는 방향 대신 캡슐 중심의 X/Y를 사용합니다. 자신은 검사에서 제외합니다.
	const FVector ProbeStart(GetActorLocation().X, GetActorLocation().Y, GetPawnViewLocation().Z);
	FHitResult FloorHit;
	if (!GetWorld()->LineTraceSingleByChannel(FloorHit, ProbeStart, ProbeStart - FVector(0, 0, 300), ECC_Visibility, Params) ||
		FloorHit.ImpactNormal.Z < 0.9f || (!bAllowStacking && Cast<AInteractionTestActor>(FloorHit.GetActor())))
	{
		UE_LOG(Loggogameso, Log, TEXT("[Inventory][Server] Drop rejected: no suitable floor"));
		return false;
	}

	const FVector Center = FloorHit.ImpactPoint + FVector(0, 0, Extent.Z + 3.0f);
	const FCollisionShape Shape = FCollisionShape::MakeBox(Extent);
	FHitResult PathHit;
	// 경로 검사로 벽 너머에 생성되는 것을 막고, 최종 부피 검사로 겹침을 막습니다.
	if (GetWorld()->SweepSingleByChannel(PathHit, ProbeStart, Center, FQuat::Identity, ECC_Visibility, Shape, Params) ||
		GetWorld()->OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_Visibility, Shape, Params))
	{
		UE_LOG(Loggogameso, Log, TEXT("[Inventory][Server] Drop rejected: blocked placement"));
		return false;
	}

	// 검사한 메시 중심을 실제 액터 원점으로 환산합니다. 생성 실패 시 슬롯은 유지합니다.
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AInteractionTestActor* DroppedItem = GetWorld()->SpawnActor<AInteractionTestActor>(
		ItemClass, Center - Bounds.Origin, FRotator::ZeroRotator, SpawnParams);
	if (!IsValid(DroppedItem) || DroppedItem->IsActorBeingDestroyed()) return false;

	// 생성이 성공한 후에만 소유권을 비웁니다. 연속 G 입력은 빈 슬롯 검사에서 무시됩니다.
	InventorySlots[SlotIndex] = nullptr;
	UpdateEquipmentFromInventory();
	if (IsLocallyControlled()) OnRep_InventorySlots();
	ForceNetUpdate();
	UE_LOG(Loggogameso, Log, TEXT("[Inventory][Server] %s dropped slot: %d / actor: %s"),
		*GetName(), SlotIndex + 1, *DroppedItem->GetName());
	return true;
}

bool AgogamesoCharacter::DropInventoryOnDisconnect()
{
	// 탈출에 성공한 소지품은 월드에 다시 떨어뜨리지 않습니다.
	if (bEscaped) return true;
	StopRepairOnServer();
	UWorld* World = GetWorld();
	// 방장 종료/맵 이동은 월드 자체가 사라지는 과정입니다. 사라질 월드에는 생성하지 않습니다.
	if (!HasAuthority() || !World || World->bIsTearingDown || !World->NextURL.IsEmpty() || World->IsInSeamlessTravel()) return true;
	if (!bDisconnectDropPending)
	{
		bDisconnectDropPending = true;
		DisconnectDropRetrySeconds = 1.0f;
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
		// 재시도 중인 폰은 플레이어처럼 보이거나 길을 막지 않습니다.
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
		SetLifeSpan(0.0f);
		ForceNetUpdate();
	}
	const bool bFinished = TryDropRemainingInventory();
	if (!bFinished)
		UE_LOG(Loggogameso, Warning, TEXT("[Inventory][Disconnect] %s retaining unplaced slots for retry"), *GetName());
	return bFinished;
}

bool AgogamesoCharacter::TryDropRemainingInventory()
{
	bool bFinished = true;
	for (int32 Index = 0; Index < InventorySlots.Num(); ++Index)
	{
		// 선택 여부와 무관하게 두 슬롯 모두 처리합니다. 성공한 슬롯은 이미 비어 있으므로
		// 중복 호출/재시도에도 다시 생성되지 않습니다. 이탈 시에는 발밑 아이템 위에 쌓을 수 있습니다.
		if (InventorySlots[Index] && !TryDropInventorySlot(Index, true)) bFinished = false;
	}
	if (bFinished)
		UE_LOG(Loggogameso, Log, TEXT("[Inventory][Disconnect] %s all slots released"), *GetName());
	return bFinished;
}

void AgogamesoCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// 인벤토리와 선택 슬롯은 소유자에게만, 장착 외형은 모든 관련 클라이언트에게 전달합니다.
	DOREPLIFETIME_CONDITION(AgogamesoCharacter, InventorySlots, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AgogamesoCharacter, SelectedSlotIndex, COND_OwnerOnly);
	DOREPLIFETIME(AgogamesoCharacter, EquippedItemClass);
	DOREPLIFETIME(AgogamesoCharacter, bEscaped);
    DOREPLIFETIME(AgogamesoCharacter, bDowned);
    DOREPLIFETIME(AgogamesoCharacter, bEliminated);
    DOREPLIFETIME(AgogamesoCharacter, BleedOutAt);
	DOREPLIFETIME_CONDITION(AgogamesoCharacter, RepairGenerator, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AgogamesoCharacter, SkillCheck, COND_OwnerOnly);
}

void AgogamesoCharacter::OnRep_InventorySlots()
{
	RefreshLocalHeldItem();
	for (int32 Index = 0; Index < InventorySlots.Num(); ++Index)
	{
		UE_LOG(Loggogameso, Log, TEXT("[Inventory] Slot %d: %s"),
			Index + 1, *GetNameSafe(InventorySlots[Index].Get()));
	}
}

FText AgogamesoCharacter::GetInventorySlotText(int32 SlotIndex) const
{
	if (!InventorySlots.IsValidIndex(SlotIndex)) return FText::GetEmpty();
	// 테스트 아이템용 문구입니다. 아이템 종류 확장 시 정의 데이터의 이름으로 교체합니다.
	const FText ItemName = InventorySlots[SlotIndex] != nullptr
		? NSLOCTEXT("Inventory", "TestItem", "테스트 아이템")
		: NSLOCTEXT("Inventory", "EmptySlot", "비어 있음");
	const FText Format = IsInventorySlotSelected(SlotIndex)
		? NSLOCTEXT("Inventory", "SelectedSlotLabel", "[선택] {0} : {1}")
		: NSLOCTEXT("Inventory", "SlotLabel", "{0} : {1}");
	return FText::Format(Format,
		FText::AsNumber(SlotIndex + 1), ItemName);
}

bool AgogamesoCharacter::IsInventorySlotSelected(int32 SlotIndex) const
{
	return InventorySlots.IsValidIndex(SlotIndex) && SlotIndex == SelectedSlotIndex;
}

void AgogamesoCharacter::SelectFirstSlot() { SelectInventorySlot(0); }
void AgogamesoCharacter::SelectSecondSlot() { SelectInventorySlot(1); }

void AgogamesoCharacter::SelectInventorySlot(int32 SlotIndex)
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!IsLocallyControlled() || !PC || PC->IsLookInputIgnored() || !InventorySlots.IsValidIndex(SlotIndex)) return;
	// 로컬에서 먼저 바꾸지 않습니다. 서버 응답이 UI와 외형에 반영됩니다.
	ServerSelectSlot(SlotIndex);
}

void AgogamesoCharacter::ServerSelectSlot_Implementation(int32 SlotIndex)
{
	if (!CanPlay() || bDisconnectDropPending) return;
	const APlayerController* PC = Cast<APlayerController>(GetController());
	// 메뉴 차단은 로컬에도 적용합니다. 서버에서도 알고 있는 입력 차단 상태를 검사합니다.
	if (!PC || PC->GetPawn() != this || PC->IsLookInputIgnored() ||
		IsActorBeingDestroyed() || !InventorySlots.IsValidIndex(SlotIndex))
	{
		UE_LOG(Loggogameso, Warning, TEXT("[Equipment][Server] %s rejected slot: %d"), *GetName(), SlotIndex);
		return;
	}
	SelectedSlotIndex = SlotIndex;
	UpdateEquipmentFromInventory();
	ForceNetUpdate();
	UE_LOG(Loggogameso, Log, TEXT("[Equipment][Server] %s slot: %d / item: %s"),
		*GetName(), SlotIndex + 1, *GetNameSafe(EquippedItemClass.Get()));
}

void AgogamesoCharacter::UpdateEquipmentFromInventory()
{
	if (!HasAuthority()) return;
	// 클라이언트가 보내는 아이템 종류를 받지 않고 서버 인벤토리에서 직접 결정합니다.
	EquippedItemClass = InventorySlots.IsValidIndex(SelectedSlotIndex)
		? InventorySlots[SelectedSlotIndex] : nullptr;
	// 서버에는 복제 수신 알림이 없으므로 방장 화면을 직접 갱신합니다.
	OnRep_EquippedItemClass();
}

void AgogamesoCharacter::OnRep_EquippedItemClass()
{
	RefreshLocalHeldItem();
	UE_LOG(Loggogameso, Log, TEXT("[Equipment] %s applied: %s"),
		*GetName(), *GetNameSafe(EquippedItemClass.Get()));
}

void AgogamesoCharacter::RefreshLocalHeldItem()
{
	if (GetNetMode() == NM_DedicatedServer) return;
	// 인벤토리 수신 순서와 무관하게 서버가 확정한 장착 종류만 사용합니다.
	RefreshHeldMesh(LocalHeldMesh, FirstPersonMesh, HeldItemSocket, HeldItemOffset,
		IsLocallyControlled() ? EquippedItemClass : nullptr, DisplayedItemClass, true);
	// 소유자 화면에서는 OwnerNoSee로 숨기고 다른 플레이어에게는 3인칭 몸에 표시합니다.
	RefreshHeldMesh(ThirdPersonHeldMesh, GetMesh(), ThirdPersonHeldItemSocket, ThirdPersonHeldItemOffset,
		EquippedItemClass, ThirdPersonDisplayedItemClass, false);
}

double AgogamesoCharacter::GetRepairClock() const
{
	const AGameStateBase* State = GetWorld()->GetGameState();
	return State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

AGeneratorActor* AgogamesoCharacter::GetDisplayGenerator() const
{
	return RepairGenerator ? RepairGenerator.Get() : Cast<AGeneratorActor>(FocusedInteractable.Get());
}

void AgogamesoCharacter::BeginRepairOnServer(AGeneratorActor* Generator)
{
	if (!HasAuthority() || !IsValid(Generator) || bDisconnectDropPending) return;
	RepairGenerator = Generator;
	SkillCheck.bActive = false;
	SkillCheck.Result = 0;
	NextSkillCheckTime = GetRepairClock() + FMath::FRandRange(2.0f, 4.0f);
	ForceNetUpdate();
}

void AgogamesoCharacter::ClearRepairOnServer()
{
	if (!HasAuthority()) return;
	RepairGenerator = nullptr;
	SkillCheck.bActive = false;
	ForceNetUpdate();
}

void AgogamesoCharacter::StopRepairOnServer()
{
	if (!HasAuthority()) return;
	if (RepairGenerator) RepairGenerator->StopRepair(this);
	else ClearRepairOnServer();
}

void AgogamesoCharacter::CancelRepair() { if (IsLocallyControlled()) ServerStopRepair(); }
void AgogamesoCharacter::ServerStopRepair_Implementation() { StopRepairOnServer(); }

void AgogamesoCharacter::TickRepairOnServer()
{
	if (!HasAuthority() || !RepairGenerator) return;
	const double Now = GetRepairClock();
	if (SkillCheck.bActive)
	{
		// 최대 250ms의 패킷 도착 여유를 둡니다. 실제 판정 구간 자체를 늘리지는 않습니다.
		if (Now > SkillCheck.StartTime + SkillCheck.Duration + 0.25) ResolveSkillCheck(3);
	}
	else if (Now >= NextSkillCheckTime)
	{
		++SkillCheck.Id;
		SkillCheck.bActive = true;
		SkillCheck.Result = 0;
		SkillCheck.StartTime = Now + 0.75; // 클라이언트가 UI를 받을 준비 시간
		SkillCheck.GoodStart = FMath::FRandRange(0.45f, 0.72f);
		ForceNetUpdate();
	}
}

void AgogamesoCharacter::ServerSubmitSkillCheck_Implementation(int32 CheckId, double InputServerTime)
{
	if (!RepairGenerator || !SkillCheck.bActive || CheckId != SkillCheck.Id) return;
	if (!RepairGenerator->CanRepair(this)) { StopRepairOnServer(); return; }
	const double Now = GetRepairClock();
	// 성공 여부는 받지 않습니다. 체크 ID와 입력 시각만 받아 서버가 구간을 판정합니다.
	// 시각 조작 범위는 서버가 아는 왕복 핑의 절반+50ms, 최대 200ms로 제한합니다.
	const APlayerState* State = GetPlayerState();
	const double Allowance = FMath::Clamp(State ? State->GetPingInMilliseconds() * 0.0005 + 0.05 : 0.05, 0.05, 0.20);
	if (!FMath::IsFinite(InputServerTime) || InputServerTime > Now + 0.05 || InputServerTime < Now - 0.25 ||
		Now > SkillCheck.StartTime + SkillCheck.Duration + 0.25) { ResolveSkillCheck(3); return; }
	const double EffectiveTime = FMath::Clamp(InputServerTime, Now - Allowance, Now);
	const double Phase = (EffectiveTime - SkillCheck.StartTime) / SkillCheck.Duration;
	const double End = SkillCheck.GoodStart + SkillCheck.GoodWidth;
	const int32 Result = Phase >= SkillCheck.GoodStart && Phase <= End
		? (Phase >= End - SkillCheck.GreatWidth ? 2 : 1) : 3;
	ResolveSkillCheck(Result);
}

void AgogamesoCharacter::ResolveSkillCheck(int32 Result)
{
	if (!HasAuthority() || !RepairGenerator || !SkillCheck.bActive) return;
	SkillCheck.bActive = false; // 보너스 처리 전에 닫아 중복 입력/재전송을 막습니다.
	SkillCheck.Result = Result;
	NextSkillCheckTime = GetRepairClock() + FMath::FRandRange(3.0f, 6.0f);
	RepairGenerator->ApplySkillResult(Result);
	ForceNetUpdate();
	UE_LOG(Loggogameso, Log, TEXT("[Generator][Skill] %s check=%d result=%d"), *GetName(), SkillCheck.Id, Result);
}

void AgogamesoCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	StopRepairOnServer();
	Super::EndPlay(Reason);
}

void AgogamesoCharacter::RefreshHeldMesh(UStaticMeshComponent* HeldMeshComponent, USkeletalMeshComponent* ParentMesh,
	FName Socket, const FTransform& ItemOffset, TSubclassOf<AInteractionTestActor> ItemClass,
	TSubclassOf<AInteractionTestActor>& CachedClass, bool bFirstPerson)
{
	if (CachedClass == ItemClass) return;
	CachedClass = ItemClass;
	HeldMeshComponent->SetVisibility(false);
	HeldMeshComponent->SetStaticMesh(nullptr);
	HeldMeshComponent->EmptyOverrideMaterials();
	if (!ItemClass) return;

	const AInteractionTestActor* Defaults = ItemClass->GetDefaultObject<AInteractionTestActor>();
	const UStaticMeshComponent* SourceMesh = Defaults->GetItemMesh();
	if (!SourceMesh || !SourceMesh->GetStaticMesh()) return;
	HeldMeshComponent->SetStaticMesh(SourceMesh->GetStaticMesh());
	for (int32 Index = 0; Index < SourceMesh->GetNumMaterials(); ++Index)
	{
		HeldMeshComponent->SetMaterial(Index, SourceMesh->GetMaterial(Index));
	}

	const bool bHasHandSocket = ParentMesh->DoesSocketExist(Socket);
	USceneComponent* AttachParent = ParentMesh;
	FTransform Offset = ItemOffset;
	if (!bHasHandSocket && bFirstPerson)
	{
		AttachParent = FirstPersonCameraComponent;
		Offset.AddToTranslation(FVector(40.0f, 20.0f, -20.0f));
	}
	else if (!bHasHandSocket)
	{
		// 잘못된 소켓 설정을 몸 중심의 아이템으로 감추지 않고 로그로 알려줍니다.
		UE_LOG(Loggogameso, Warning, TEXT("[Equipment] %s missing third-person socket: %s"), *GetName(), *Socket.ToString());
		return;
	}
	HeldMeshComponent->AttachToComponent(AttachParent,
		FAttachmentTransformRules::SnapToTargetNotIncludingScale, bHasHandSocket ? Socket : NAME_None);
	Offset.SetScale3D(Offset.GetScale3D() * SourceMesh->GetRelativeScale3D());
	HeldMeshComponent->SetRelativeTransform(Offset);
	HeldMeshComponent->SetVisibility(true);
}

// 출구의 서버 검증을 통과했을 때만 상태를 확정합니다. 세션은 유지해 동료를 기다립니다.
void AgogamesoCharacter::EscapeOnServer()
{
    if (!HasAuthority() || bEscaped || bDisconnectDropPending) return;
    StopRepairOnServer();
    bEscaped = true;
    OnRep_Escaped();
    ForceNetUpdate();
    UE_LOG(Loggogameso, Log, TEXT("[Escape][Server] Escaped: %s"), *GetName());
}
void AgogamesoCharacter::OnRep_Escaped()
{
    if (!bEscaped) return;
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    SetActorEnableCollision(false);
    SetActorHiddenInGame(true);
    FocusedInteractable.Reset();
}

bool AgogamesoCharacter::CanPlay() const
{
    return !bEscaped && !bDowned && !bEliminated && !bDisconnectDropPending && ARoundState::IsPlaying(GetWorld());
}
float AgogamesoCharacter::TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer)
{
    // 초기 규칙: 유효한 양수 피해 한 번으로 기절합니다. 체력/괴물별 피해량은 이후 확장합니다.
    if (!HasAuthority() || !FMath::IsFinite(Damage) || Damage <= 0 || !CanPlay()) return 0;
    const float Applied = Super::TakeDamage(Damage, Event, EventInstigator, Causer);
    if (Applied > 0) DownPlayer();
    return Applied;
}
bool AgogamesoCharacter::DownPlayer()
{
    if (!HasAuthority() || !CanPlay() || !GetController()) return false;
    StopRepairOnServer();
    bDowned = true;
    BleedOutAt = GetRepairClock() + FMath::Max(BleedOutSeconds, 1.f);
    OnRep_Life();
    ForceNetUpdate();
    UE_LOG(Loggogameso, Log, TEXT("[Life][Server] Downed: %s"), *GetName());
    return true;
}
FText AgogamesoCharacter::GetInteractionText_Implementation() const
{
    return bDowned && !bEliminated ? FText::FromString(TEXT("동료 부활")) : FText::GetEmpty();
}
bool AgogamesoCharacter::ReviveBy(AgogamesoCharacter* Helper)
{
    if (!HasAuthority() || !bDowned || bEliminated || GetRepairClock() >= BleedOutAt || !IsValid(Helper) || Helper == this || !Helper->CanPlay()) return false;
    const auto* PC = Cast<APlayerController>(Helper->GetController());
    if (!PC || PC->GetPawn() != Helper || PC->IsLookInputIgnored()) return false;
    FHitResult Hit;
    const FVector Eye = Helper->GetPawnViewLocation();
    FCollisionQueryParams Params(SCENE_QUERY_STAT(Revive), false, Helper);
    if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, GetActorLocation(), ECC_Visibility, Params)
        || Hit.GetActor() != this || FVector::Dist(Eye, Hit.ImpactPoint) > 250.f) return false;
    bDowned = false;
    BleedOutAt = 0;
    OnRep_Life();
    ForceNetUpdate();
    UE_LOG(Loggogameso, Log, TEXT("[Life][Server] Revived: %s by %s"), *GetName(), *Helper->GetName());
    return true;
}
void AgogamesoCharacter::OnRep_Life()
{
    // 기절한 몸은 부활 조준을 위해 Visibility를 막고, 소멸 시 충돌을 제거합니다.
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,
        bDowned ? ECR_Block : GetClass()->GetDefaultObject<AgogamesoCharacter>()->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Visibility));
    if (bDowned || bEliminated || bEscaped)
    {
        GetCharacterMovement()->StopMovementImmediately();
        GetCharacterMovement()->DisableMovement();
        FocusedInteractable.Reset();
    }
    else if (ARoundState::IsPlaying(GetWorld())) GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    SetActorEnableCollision(!bEliminated && !bEscaped);
    SetActorHiddenInGame(bEliminated || bEscaped);
}
void AgogamesoCharacter::TickLife()
{
    if (HasAuthority() && bDowned && !bEliminated && ARoundState::IsPlaying(GetWorld()) && GetRepairClock() >= BleedOutAt)
    {
        bDowned = false;
        bEliminated = true;
        OnRep_Life();
        ForceNetUpdate();
        UE_LOG(Loggogameso, Log, TEXT("[Life][Server] Eliminated: %s"), *GetName());
    }
    if (!ARoundState::IsPlaying(GetWorld()))
    {
        GetCharacterMovement()->StopMovementImmediately();
        GetCharacterMovement()->DisableMovement();
    }
}
