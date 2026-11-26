#include "Items/ItemBase.h"
#include "Inventory/InventoryComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "UObject/ConstructorHelpers.h"

AItemBase::AItemBase()
{
	PrimaryActorTick.bCanEverTick = false;

	// 서버가 줍기·버리기·사용 상태를 결정하고 모든 클라이언트에 전달합니다.
	bReplicates = true;

	// 버린 위치가 클라이언트에도 반영되도록 이동을 복제합니다.
	SetReplicateMovement(true);

	// 모양과 대상 탐지용 충돌을 담당합니다.
	ItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemMesh"));
	SetRootComponent(ItemMesh);

	// 물리 시뮬레이션 없이 Visibility 광선 검사만 막습니다. 캐릭터 이동은 막지 않습니다.
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ItemMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	ItemMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	// 바닥 자갈·흙 데칼이 위에서 투사되므로, 바닥에 놓인 아이템에 바닥 무늬가 찍히지 않게 데칼을 받지 않습니다
	ItemMesh->SetReceivesDecals(false);

	InteractionText = NSLOCTEXT("Interaction", "PickupPrompt", "줍기");
	DisplayName = NSLOCTEXT("Inventory", "TestItem", "테스트 아이템");

	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultPickup(TEXT("/Game/Audio/Interaction/Item_Pickup.Item_Pickup"));
	if (DefaultPickup.Succeeded()) PickupSound = DefaultPickup.Object;
}

void AItemBase::PlayItemSound(USoundBase* Sound)
{
	if (HasAuthority() && Sound) MulticastPlayItemSound(Sound);
}

void AItemBase::MulticastPlayItemSound_Implementation(USoundBase* Sound)
{
	if (!Sound || GetNetMode() == NM_DedicatedServer) return;
	// 들고 있으면 소유자 머리 위치에서, 바닥에 있으면 아이템 위치에서 들립니다.
	const FVector Location = Holder ? Holder->GetPawnViewLocation() : GetActorLocation();
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(ItemSoundRadius);
	UGameplayStatics::SpawnSoundAtLocation(this, Sound, Location, FRotator::ZeroRotator, 1.f, 1.f, 0.f, Attenuation);
}

void AItemBase::BeginPlay()
{
	Super::BeginPlay();
	// 블루프린트에서 붙인 부품(샷건 총열 등)까지 바닥 데칼 무늬를 받지 않게 합니다
	TInlineComponentArray<UPrimitiveComponent*> Parts(this);
	for (UPrimitiveComponent* Part : Parts) Part->SetReceivesDecals(false);
}

void AItemBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AItemBase, Holder);
	DOREPLIFETIME(AItemBase, bEquipped);
}

FText AItemBase::GetInteractionText_Implementation() const
{
	return InteractionText;
}

FText AItemBase::GetSlotLabel() const
{
	return DisplayName;
}

void AItemBase::OnPickedUp(APawn* NewHolder)
{
	if (!HasAuthority() || !NewHolder) return;

	// 소유자를 플레이어로 바꿔야 이 액터를 통해 사용 요청 RPC를 보낼 수 있습니다.
	Holder = NewHolder;
	bEquipped = false;
	SetOwner(NewHolder);
	ApplyHeldState();
	ForceNetUpdate();
	PlayItemSound(PickupSound);
}

void AItemBase::OnDropped(const FVector& Location, const FRotator& Rotation)
{
	if (!HasAuthority()) return;

	SetEquipped(false);
	Holder = nullptr;
	SetOwner(nullptr);
	ApplyHeldState();
	SetActorLocationAndRotation(Location, Rotation);
	ForceNetUpdate();
}

void AItemBase::SetEquipped(bool bNewEquipped)
{
	if (!HasAuthority() || bEquipped == bNewEquipped) return;

	// 손에서 내려가면 누르고 있던 사용도 끝냅니다. 예: 오르골 재생 중지
	if (!bNewEquipped) StopUse();
	bEquipped = bNewEquipped;
	ApplyHeldState();
	ForceNetUpdate();
}

void AItemBase::OnRep_HeldState()
{
	ApplyHeldState();
}

void AItemBase::ApplyHeldState()
{
	const bool bHeld = Holder != nullptr;

	// 손에 든 모습은 캐릭터의 장착 메시가 그립니다. 이 액터의 메시는 바닥에 있을 때만 보입니다.
	ItemMesh->SetVisibility(!bHeld, false);
	// 들고 있는 동안은 블루프린트에서 추가한 충돌체까지 모두 꺼서 시선 검사와 줍기 대상에서 빠지게 합니다.
	SetActorEnableCollision(!bHeld);

	if (bHeld)
	{
		// 서버의 빛·소리 판정이 소유자 시선을 따르도록 모든 컴퓨터에서 카메라에 붙입니다.
		USceneComponent* AttachParent = Holder->FindComponentByClass<UCameraComponent>();
		if (!AttachParent) AttachParent = Holder->GetRootComponent();
		// 버린 뒤에도 원래 크기로 보이도록 바닥에서의 크기를 유지합니다.
		FTransform Offset = HeldOffset;
		Offset.SetScale3D(GetActorScale3D());
		AttachToComponent(AttachParent, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		SetActorRelativeTransform(Offset);
	}
	else if (GetAttachParentActor())
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}
}

bool AItemBase::CanHolderRequest() const
{
	return Holder && Holder->IsLocallyControlled() && bEquipped;
}

bool AItemBase::CanHolderUse() const
{
	if (!HasAuthority() || !Holder || !bEquipped || Holder->IsActorBeingDestroyed()) return false;

	// 탈출했거나 나가는 중인 플레이어는 인벤토리가 잠겨 있습니다.
	const UInventoryComponent* Inventory = Holder->FindComponentByClass<UInventoryComponent>();
	if (!Inventory || Inventory->IsLocked()) return false;

	// 메뉴가 열려 시점 입력이 차단된 동안은 사용하지 않습니다.
	const APlayerController* PC = Cast<APlayerController>(Holder->GetController());
	return PC && PC->GetPawn() == Holder && !PC->IsLookInputIgnored();
}

void AItemBase::RequestStartUse()
{
	if (CanHolderRequest()) ServerStartUse();
}

void AItemBase::RequestStopUse()
{
	if (CanHolderRequest()) ServerStopUse();
}

void AItemBase::RequestReload()
{
	if (CanHolderRequest()) ServerReload();
}

void AItemBase::ServerStartUse_Implementation()
{
	if (CanHolderUse()) StartUse();
}

void AItemBase::ServerStopUse_Implementation()
{
	// 손을 떼는 요청은 메뉴가 열려 있어도 받아서 계속 재생되는 일이 없게 합니다.
	if (HasAuthority() && bEquipped) StopUse();
}

void AItemBase::CancelUseOnServer()
{
	if (HasAuthority() && bEquipped) StopUse();
}

void AItemBase::ServerReload_Implementation()
{
	if (CanHolderUse()) Reload();
}
