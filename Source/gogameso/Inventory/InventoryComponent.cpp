#include "Inventory/InventoryComponent.h"
#include "Items/ItemBase.h"
#include "Items/AmmoItem.h"
#include "Items/ShotgunItem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "gogameso.h"

UInventoryComponent::UInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	bWantsInitializeComponent = true;

	SetIsReplicatedByDefault(true);

	// 복제 수신 전에도 UI가 빈 슬롯을 표시할 수 있도록 미리 만들어 둡니다.
	Slots.SetNum(MaxSlots);
}

void UInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// 인벤토리·선택 슬롯·예비탄은 소유자에게만, 장착 아이템은 모든 관련 클라이언트에게 전달합니다.
	DOREPLIFETIME_CONDITION(UInventoryComponent, Slots, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UInventoryComponent, SelectedSlotIndex, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UInventoryComponent, ReserveShells, COND_OwnerOnly);
	DOREPLIFETIME(UInventoryComponent, EquippedItem);
}

void UInventoryComponent::InitializeComponent()
{
	Super::InitializeComponent();

	// 블루프린트에서 MaxSlots를 바꾼 경우를 반영합니다.
	Slots.SetNum(MaxSlots);
}

int32 UInventoryComponent::GetStartingReserveShells() const
{
	// 블루프린트 기본값(아키타입)이 시작할 때의 예비탄입니다.
	const auto* Defaults = Cast<UInventoryComponent>(GetArchetype());
	return Defaults ? Defaults->ReserveShells : ReserveShells;
}

APawn* UInventoryComponent::GetOwnerPawn() const
{
	return Cast<APawn>(GetOwner());
}

bool UInventoryComponent::CanOwnerUseInventory() const
{
	const APawn* Pawn = GetOwnerPawn();
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	// 메뉴가 열려 시점 입력이 차단된 동안은 로컬과 서버 모두 요청을 무시합니다.
	return PC && PC->GetPawn() == Pawn && !PC->IsLookInputIgnored() && !Pawn->IsActorBeingDestroyed();
}

int32 UInventoryComponent::TryAddItem(AItemBase* Item)
{
	APawn* Pawn = GetOwnerPawn();
	if (!GetOwner()->HasAuthority() || bLocked || !Pawn || !IsValid(Item) || Item->GetHolder()) return INDEX_NONE;

	// 총이 있으면 총알은 칸을 차지하지 않고 바로 총의 예비탄이 됩니다.
	if (AAmmoItem* Ammo = Cast<AAmmoItem>(Item))
	{
		const int32 ShotgunSlot = FindShotgunSlot();
		if (ShotgunSlot != INDEX_NONE)
		{
			const int32 Count = Ammo->GetShellCount();
			ReserveShells += Count;
			Ammo->Destroy();
			CommitSlotsChange();
			UE_LOG(Loggogameso, Log, TEXT("[Inventory][Server] %s loaded %d shells into the shotgun / reserve: %d"),
				*GetNameSafe(GetOwner()), Count, ReserveShells);
			return ShotgunSlot;
		}
	}

	// 총을 주우면 칸에 들고 있던 총알을 먼저 예비탄으로 옮깁니다. 비워진 칸에 총이 들어갈 수 있습니다.
	TArray<AItemBase*> UsedAmmo;
	if (Item->IsA<AShotgunItem>())
	{
		for (TObjectPtr<AItemBase>& Slot : Slots)
		{
			if (const AAmmoItem* SlotAmmo = Cast<AAmmoItem>(Slot))
			{
				ReserveShells += SlotAmmo->GetShellCount();
				UsedAmmo.Add(Slot);
				Slot = nullptr;
			}
		}
	}

	// 빈 슬롯은 클라이언트의 주장이 아닌 서버 데이터로 검사합니다.
	const int32 EmptySlot = Slots.IndexOfByPredicate([](const TObjectPtr<AItemBase>& Slot) { return !Slot; });
	if (EmptySlot == INDEX_NONE)
	{
		UE_LOG(Loggogameso, Warning, TEXT("[Interaction][Server] Rejected: inventory full"));
		return INDEX_NONE;
	}

	// 월드 액터를 제거하지 않고 숨겨서 보관합니다. 탄약 같은 아이템 상태가 그대로 유지됩니다.
	Slots[EmptySlot] = Item;
	Item->OnPickedUp(Pawn);
	CommitSlotsChange();

	// 옮긴 총알은 장착 해제가 끝난 뒤에 제거합니다.
	for (AItemBase* Used : UsedAmmo)
	{
		Used->Destroy();
	}
	if (!UsedAmmo.IsEmpty())
	{
		UE_LOG(Loggogameso, Log, TEXT("[Inventory][Server] %s moved %d ammo slots into the shotgun / reserve: %d"),
			*GetNameSafe(GetOwner()), UsedAmmo.Num(), ReserveShells);
	}
	return EmptySlot;
}

int32 UInventoryComponent::FindShotgunSlot() const
{
	return Slots.IndexOfByPredicate([](const TObjectPtr<AItemBase>& Slot) { return Slot && Slot->IsA<AShotgunItem>(); });
}

int32 UInventoryComponent::TakeReserveShells(int32 Count)
{
	if (!GetOwner()->HasAuthority() || Count <= 0) return 0;

	const int32 Taken = FMath::Min(Count, ReserveShells);
	ReserveShells -= Taken;
	CommitSlotsChange();
	return Taken;
}

void UInventoryComponent::AddReserveShells(int32 Count)
{
	if (!GetOwner()->HasAuthority() || Count <= 0) return;

	ReserveShells += Count;
	CommitSlotsChange();
}

void UInventoryComponent::RequestSelectSlot(int32 SlotIndex)
{
	const APawn* Pawn = GetOwnerPawn();
	if (!Pawn || !Pawn->IsLocallyControlled() || !CanOwnerUseInventory() || !Slots.IsValidIndex(SlotIndex)) return;
	// 로컬에서 먼저 바꾸지 않습니다. 서버 응답이 UI와 외형에 반영됩니다.
	ServerSelectSlot(SlotIndex);
}

void UInventoryComponent::RequestCycleSlot(int32 Step)
{
	const APawn* Pawn = GetOwnerPawn();
	if (!Pawn || !Pawn->IsLocallyControlled() || !CanOwnerUseInventory() || Step == 0 || Slots.Num() < 2) return;
	// 휠을 빠르게 굴려도 칸이 누락되지 않도록 현재 칸 기준 계산은 서버가 합니다.
	ServerCycleSlot(FMath::Sign(Step));
}

void UInventoryComponent::ServerCycleSlot_Implementation(int32 Step)
{
	if (Slots.IsEmpty()) return;
	ServerSelectSlot_Implementation((SelectedSlotIndex + FMath::Sign(Step) + Slots.Num()) % Slots.Num());
}

void UInventoryComponent::ServerSelectSlot_Implementation(int32 SlotIndex)
{
	if (bLocked) return;
	if (!CanOwnerUseInventory() || !Slots.IsValidIndex(SlotIndex))
	{
		UE_LOG(Loggogameso, Warning, TEXT("[Equipment][Server] %s rejected slot: %d"), *GetNameSafe(GetOwner()), SlotIndex);
		return;
	}
	SelectedSlotIndex = SlotIndex;
	CommitSlotsChange();
	UE_LOG(Loggogameso, Log, TEXT("[Equipment][Server] %s slot: %d / item: %s"),
		*GetNameSafe(GetOwner()), SlotIndex + 1, *GetNameSafe(EquippedItem.Get()));
}

void UInventoryComponent::RequestDropSelected()
{
	const APawn* Pawn = GetOwnerPawn();
	if (!Pawn || !Pawn->IsLocallyControlled() || !CanOwnerUseInventory()) return;
	ServerDropSelected();
}

void UInventoryComponent::ServerDropSelected_Implementation()
{
	if (bLocked || !CanOwnerUseInventory() || !Slots.IsValidIndex(SelectedSlotIndex) || !Slots[SelectedSlotIndex]) return;

	TryDropSlot(SelectedSlotIndex, false);
}

bool UInventoryComponent::TryDropSlot(int32 SlotIndex, bool bAllowStacking)
{
	APawn* Pawn = GetOwnerPawn();
	if (!Pawn || !Pawn->HasAuthority() || !Slots.IsValidIndex(SlotIndex) || !Slots[SlotIndex]) return false;
	AItemBase* Item = Slots[SlotIndex];
	const UStaticMeshComponent* ItemMesh = Item->GetItemMesh();
	if (!ItemMesh || !ItemMesh->GetStaticMesh()) return false;

	// 현재 아이템은 물리 시뮬레이션이 없으므로 캐릭터 바로 아래 바닥에 내려놓습니다.
	// 메시 크기로 검사하여 바닥이나 벽에 파묻히는 위치는 거부합니다.
	const FVector ItemScale = ItemMesh->GetRelativeScale3D();
	const FBoxSphereBounds Bounds = ItemMesh->GetStaticMesh()->GetBounds().TransformBy(FTransform(FQuat::Identity, FVector::ZeroVector, ItemScale));
	const FVector Extent = Bounds.BoxExtent.ComponentMax(FVector(1.0f));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DropItem), false, Pawn);
	Params.AddIgnoredActor(Item);
	// 카메라나 바라보는 방향 대신 캡슐 중심의 X/Y를 사용합니다. 자신은 검사에서 제외합니다.
	const FVector ProbeStart(Pawn->GetActorLocation().X, Pawn->GetActorLocation().Y, Pawn->GetPawnViewLocation().Z);
	UWorld* World = GetWorld();
	FHitResult FloorHit;
	if (!World->LineTraceSingleByChannel(FloorHit, ProbeStart, ProbeStart - FVector(0, 0, DropFloorSearchDistance), ECC_Visibility, Params) ||
		FloorHit.ImpactNormal.Z < 0.9f || (!bAllowStacking && Cast<AItemBase>(FloorHit.GetActor())))
	{
		UE_LOG(Loggogameso, Log, TEXT("[Inventory][Server] Drop rejected: no suitable floor"));
		return false;
	}

	// 바라보는 방향(수평 회전)대로 아이템을 돌려 놓습니다. 겹침 검사도 같은 방향의 상자로 합니다.
	const FRotator DropRotation(0.0f, Pawn->GetViewRotation().Yaw, 0.0f);
	const FQuat DropQuat = DropRotation.Quaternion();
	const FVector Center = FloorHit.ImpactPoint + FVector(0, 0, Extent.Z + 3.0f);
	const FCollisionShape Shape = FCollisionShape::MakeBox(Extent);
	FHitResult PathHit;
	// 경로 검사로 벽 너머에 놓이는 것을 막고, 최종 부피 검사로 겹침을 막습니다.
	if (World->SweepSingleByChannel(PathHit, ProbeStart, Center, DropQuat, ECC_Visibility, Shape, Params) ||
		World->OverlapBlockingTestByChannel(Center, DropQuat, ECC_Visibility, Shape, Params))
	{
		UE_LOG(Loggogameso, Log, TEXT("[Inventory][Server] Drop rejected: blocked placement"));
		return false;
	}

	// 검사한 메시 중심을 액터 원점으로 환산해 그 자리에 다시 보이게 합니다.
	Slots[SlotIndex] = nullptr;
	Item->OnDropped(Center - DropQuat.RotateVector(Bounds.Origin), DropRotation);
	CommitSlotsChange();
	UE_LOG(Loggogameso, Log, TEXT("[Inventory][Server] %s dropped slot: %d / actor: %s"),
		*Pawn->GetName(), SlotIndex + 1, *Item->GetName());
	return true;
}

bool UInventoryComponent::DropAllItems()
{
	bool bFinished = true;
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		// 선택 여부와 무관하게 모든 슬롯을 처리합니다. 성공한 슬롯은 이미 비어 있으므로
		// 중복 호출/재시도에도 다시 놓이지 않습니다. 이탈 시에는 발밑 아이템 위에 쌓을 수 있습니다.
		if (Slots[Index] && !TryDropSlot(Index, true)) bFinished = false;
	}
	if (bFinished)
		UE_LOG(Loggogameso, Log, TEXT("[Inventory][Disconnect] %s all slots released"), *GetNameSafe(GetOwner()));
	return bFinished;
}

bool UInventoryComponent::RemoveItem(AItemBase* Item)
{
	if (!GetOwner()->HasAuthority() || !Item) return false;

	const int32 SlotIndex = Slots.IndexOfByKey(Item);
	if (SlotIndex == INDEX_NONE) return false;

	// 아이템을 어디에 둘지는 호출한 쪽이 정합니다. 여기서는 슬롯만 비우고 장착을 해제합니다.
	Slots[SlotIndex] = nullptr;
	CommitSlotsChange();
	UE_LOG(Loggogameso, Log, TEXT("[Inventory][Server] %s removed slot: %d / actor: %s"),
		*GetNameSafe(GetOwner()), SlotIndex + 1, *Item->GetName());
	return true;
}

void UInventoryComponent::UpdateEquipment()
{
	if (!GetOwner()->HasAuthority()) return;
	// 클라이언트가 보내는 아이템을 받지 않고 서버 인벤토리에서 직접 결정합니다.
	AItemBase* NewEquipped = Slots.IsValidIndex(SelectedSlotIndex) ? Slots[SelectedSlotIndex].Get() : nullptr;
	if (NewEquipped == EquippedItem) return;

	if (EquippedItem && EquippedItem->GetHolder() == GetOwner()) EquippedItem->SetEquipped(false);
	EquippedItem = NewEquipped;
	if (EquippedItem) EquippedItem->SetEquipped(true);
	// 서버에는 복제 수신 알림이 없으므로 방장 화면을 직접 갱신합니다.
	OnRep_EquippedItem();
}

void UInventoryComponent::CommitSlotsChange()
{
	UpdateEquipment();
	// 방장 자신의 슬롯은 복제 수신 알림이 없으므로 직접 표시를 갱신합니다.
	const APawn* Pawn = GetOwnerPawn();
	if (Pawn && Pawn->IsLocallyControlled()) OnRep_Slots();
	GetOwner()->ForceNetUpdate();
}

void UInventoryComponent::OnRep_Slots()
{
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		UE_LOG(Loggogameso, Log, TEXT("[Inventory] Slot %d: %s"),
			Index + 1, *GetNameSafe(Slots[Index].Get()));
	}
	OnInventoryChanged.Broadcast();
}

void UInventoryComponent::OnRep_EquippedItem()
{
	UE_LOG(Loggogameso, Log, TEXT("[Equipment] %s applied: %s"),
		*GetNameSafe(GetOwner()), *GetNameSafe(EquippedItem.Get()));
	OnInventoryChanged.Broadcast();
}

FText UInventoryComponent::GetSlotText(int32 SlotIndex) const
{
	if (!Slots.IsValidIndex(SlotIndex)) return FText::GetEmpty();
	// 아이템 이름과 상태(탄약, 켜짐 등)는 각 아이템이 정합니다.
	const FText ItemName = Slots[SlotIndex] != nullptr
		? Slots[SlotIndex]->GetSlotLabel()
		: NSLOCTEXT("Inventory", "EmptySlot", "비어 있음");
	const FText Format = IsSlotSelected(SlotIndex)
		? NSLOCTEXT("Inventory", "SelectedSlotLabel", "[선택] {0} : {1}")
		: NSLOCTEXT("Inventory", "SlotLabel", "{0} : {1}");
	return FText::Format(Format, FText::AsNumber(SlotIndex + 1), ItemName);
}

FText UInventoryComponent::GetSlotItemLabel(int32 SlotIndex) const
{
	const AItemBase* Item = GetSlotItem(SlotIndex);
	return Item ? Item->GetSlotLabel() : FText::GetEmpty();
}

UTexture2D* UInventoryComponent::GetSlotIcon(int32 SlotIndex) const
{
	const AItemBase* Item = GetSlotItem(SlotIndex);
	return Item ? Item->GetIcon() : nullptr;
}

bool UInventoryComponent::IsSlotSelected(int32 SlotIndex) const
{
	return Slots.IsValidIndex(SlotIndex) && SlotIndex == SelectedSlotIndex;
}

AItemBase* UInventoryComponent::GetSlotItem(int32 SlotIndex) const
{
	return Slots.IsValidIndex(SlotIndex) ? Slots[SlotIndex].Get() : nullptr;
}
