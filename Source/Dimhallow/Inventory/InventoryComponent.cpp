#include "Inventory/InventoryComponent.h"
#include "Items/ItemBase.h"
#include "Items/AmmoItem.h"
#include "Items/ShotgunItem.h"
#include "Items/BatteryItem.h"
#include "Shop/ShopSettings.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "Dimhallow.h"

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
	// 배터리를 안고 있으면 손이 비지 않아 아무것도 줍지 못합니다
	if (IsHoldingHeavyItem()) return INDEX_NONE;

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
			UE_LOG(LogDimhallow, Log, TEXT("[Inventory][Server] %s loaded %d shells into the shotgun / reserve: %d"),
				*GetNameSafe(GetOwner()), Count, ReserveShells);
			return ShotgunSlot;
		}

		// 총이 없으면 이미 탄약이 있는 칸에 탄 수를 더하고 새 상자는 없앱니다. 탄약은 한 칸만 차지합니다
		for (int32 Index = 0; Index < Slots.Num(); ++Index)
		{
			if (AAmmoItem* SlotAmmo = Cast<AAmmoItem>(Slots[Index]))
			{
				const int32 Count = Ammo->GetShellCount();
				SlotAmmo->AddShells(Count);
				Ammo->Destroy();
				CommitSlotsChange();
				UE_LOG(LogDimhallow, Log, TEXT("[Inventory][Server] %s stacked %d shells in slot %d: %d"),
					*GetNameSafe(GetOwner()), Count, Index + 1, SlotAmmo->GetShellCount());
				return Index;
			}
		}
	}

	// 진정제·붕대처럼 겹치는 아이템은 같은 종류가 든 칸에 개수를 더하고 새 액터는 없앱니다. 칸이 다 차면 남은 만큼 새 칸을 씁니다
	if (Item->GetMaxStack() > 1)
	{
		for (int32 Index = 0; Index < Slots.Num(); ++Index)
		{
			AItemBase* Slot = Slots[Index];
			if (!Slot || Slot == Item || Slot->GetClass() != Item->GetClass() || Slot->GetUpgradeLevel() != Item->GetUpgradeLevel()) continue;
			const int32 Moved = FMath::Min(Item->GetStackCount(), Slot->GetMaxStack() - Slot->GetStackCount());
			if (Moved <= 0) continue;
			Slot->SetStackCount(Slot->GetStackCount() + Moved);
			UE_LOG(LogDimhallow, Log, TEXT("[Inventory][Server] %s stacked %d %s in slot %d: %d"),
				*GetNameSafe(GetOwner()), Moved, *Item->GetClass()->GetName(), Index + 1, Slot->GetStackCount());
			if (Moved >= Item->GetStackCount())
			{
				Item->Destroy();
				CommitSlotsChange();
				return Index;
			}
			Item->SetStackCount(Item->GetStackCount() - Moved);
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
		UE_LOG(LogDimhallow, Warning, TEXT("[Interaction][Server] Rejected: inventory full"));
		return INDEX_NONE;
	}

	// 월드 액터를 제거하지 않고 숨겨서 보관합니다. 탄약 같은 아이템 상태가 그대로 유지됩니다.
	Slots[EmptySlot] = Item;
	Item->OnPickedUp(Pawn);
	// 배터리·무거운 폐기물은 주우면 바로 두 팔로 안습니다(주머니에 넣을 수 없습니다)
	if (Item->IsHeavyCarry()) SelectedSlotIndex = EmptySlot;
	CommitSlotsChange();

	// 옮긴 총알은 장착 해제가 끝난 뒤에 제거합니다.
	for (AItemBase* Used : UsedAmmo)
	{
		Used->Destroy();
	}
	if (!UsedAmmo.IsEmpty())
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Inventory][Server] %s moved %d ammo slots into the shotgun / reserve: %d"),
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
	// INDEX_NONE은 맨손(아무 칸도 고르지 않음)입니다
	if (!Pawn || !Pawn->IsLocallyControlled() || !CanOwnerUseInventory() || (SlotIndex != INDEX_NONE && !Slots.IsValidIndex(SlotIndex))) return;
	// 로컬에서 먼저 바꾸지 않습니다. 서버 응답이 UI와 외형에 반영됩니다.
	ServerSelectSlot(SlotIndex);
}

void UInventoryComponent::RequestToggleSlot(int32 SlotIndex)
{
	const APawn* Pawn = GetOwnerPawn();
	if (!Pawn || !Pawn->IsLocallyControlled() || !CanOwnerUseInventory() || !Slots.IsValidIndex(SlotIndex)) return;
	ServerToggleSlot(SlotIndex);
}

void UInventoryComponent::ServerToggleSlot_Implementation(int32 SlotIndex)
{
	// 이미 손에 든 칸의 숫자 키를 다시 누르면 넣고 맨손이 됩니다. 빈 칸이거나 다른 칸이면 그 칸을 고릅니다
	const bool bPutAway = Slots.IsValidIndex(SlotIndex) && SlotIndex == SelectedSlotIndex && Slots[SlotIndex];
	ServerSelectSlot_Implementation(bPutAway ? INDEX_NONE : SlotIndex);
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
	// 맨손에서 굴리면 앞으로는 첫 칸, 뒤로는 마지막 칸부터 고릅니다
	if (!Slots.IsValidIndex(SelectedSlotIndex))
	{
		ServerSelectSlot_Implementation(Step > 0 ? 0 : Slots.Num() - 1);
		return;
	}
	ServerSelectSlot_Implementation((SelectedSlotIndex + FMath::Sign(Step) + Slots.Num()) % Slots.Num());
}

void UInventoryComponent::ServerSelectSlot_Implementation(int32 SlotIndex)
{
	if (bLocked && !bDropWhileLocked) return;
	// 배터리를 안고 있는 동안은 다른 칸으로 바꿀 수 없습니다. 내려놓아야(G) 합니다
	if (IsHoldingHeavyItem() && SlotIndex != SelectedSlotIndex) return;
	if (!CanOwnerUseInventory() || (SlotIndex != INDEX_NONE && !Slots.IsValidIndex(SlotIndex)))
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Equipment][Server] %s rejected slot: %d"), *GetNameSafe(GetOwner()), SlotIndex);
		return;
	}
	SelectedSlotIndex = SlotIndex;
	CommitSlotsChange();
	UE_LOG(LogDimhallow, Log, TEXT("[Equipment][Server] %s slot: %d / item: %s"),
		*GetNameSafe(GetOwner()), SlotIndex + 1, *GetNameSafe(EquippedItem.Get()));
}

void UInventoryComponent::HolsterOnServer()
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || SelectedSlotIndex == INDEX_NONE) return;
	SelectedSlotIndex = INDEX_NONE;
	CommitSlotsChange();
}

void UInventoryComponent::RequestDropSelected()
{
	const APawn* Pawn = GetOwnerPawn();
	if (!Pawn || !Pawn->IsLocallyControlled() || !CanOwnerUseInventory()) return;
	ServerDropSelected();
}

void UInventoryComponent::ServerDropSelected_Implementation()
{
	if ((bLocked && !bDropWhileLocked) || !CanOwnerUseInventory() || !Slots.IsValidIndex(SelectedSlotIndex) || !Slots[SelectedSlotIndex]) return;

	TryDropSlot(SelectedSlotIndex, false);
}

int32 UInventoryComponent::GetDroppableShells() const
{
	const AItemBase* Held = Slots.IsValidIndex(SelectedSlotIndex) ? Slots[SelectedSlotIndex].Get() : nullptr;
	if (Cast<AShotgunItem>(Held)) return ReserveShells;
	if (const AAmmoItem* Ammo = Cast<AAmmoItem>(Held)) return Ammo->GetShellCount();
	return 0;
}

void UInventoryComponent::RequestDropShells(int32 Count)
{
	const APawn* Pawn = GetOwnerPawn();
	if (!Pawn || !Pawn->IsLocallyControlled() || !CanOwnerUseInventory() || Count <= 0) return;
	ServerDropShells(Count);
}

void UInventoryComponent::ServerDropShells_Implementation(int32 Count)
{
	if ((bLocked && !bDropWhileLocked) || !CanOwnerUseInventory() || !Slots.IsValidIndex(SelectedSlotIndex) || !Slots[SelectedSlotIndex]) return;
	AItemBase* Held = Slots[SelectedSlotIndex];
	AAmmoItem* HeldAmmo = Cast<AAmmoItem>(Held);
	const bool bFromShotgun = Held->IsA<AShotgunItem>();
	const int32 Available = bFromShotgun ? ReserveShells : HeldAmmo ? HeldAmmo->GetShellCount() : 0;
	Count = FMath::Min(Count, Available);
	if (Count <= 0) return;

	// 들고 있는 탄약 상자를 전부 버리는 거면 평소처럼 상자째 내려놓습니다
	if (HeldAmmo && Count >= Available)
	{
		TryDropSlot(SelectedSlotIndex, false);
		return;
	}

	// 고른 수만큼 담은 새 탄약 상자를 발밑에 놓고, 놓였을 때만 들고 있던 쪽에서 뺍니다
	UClass* AmmoClass = HeldAmmo ? HeldAmmo->GetClass() : UShopSettings::Get()->AmmoItemClass.LoadSynchronous();
	if (!AmmoClass) return;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAmmoItem* Box = GetWorld()->SpawnActor<AAmmoItem>(AmmoClass, GetOwner()->GetActorTransform(), Params);
	if (!Box) return;
	Box->SetShellCount(Count);
	if (!PlaceOnFloor(Box, false))
	{
		Box->Destroy();
		return;
	}
	if (bFromShotgun) ReserveShells -= Count;
	else HeldAmmo->SetShellCount(Available - Count);
	CommitSlotsChange();
	UE_LOG(LogDimhallow, Log, TEXT("[Inventory][Server] %s dropped %d shells, %d left"), *GetNameSafe(GetOwner()), Count, Available - Count);
}

bool UInventoryComponent::TryDropSlot(int32 SlotIndex, bool bAllowStacking)
{
	APawn* Pawn = GetOwnerPawn();
	if (!Pawn || !Pawn->HasAuthority() || !Slots.IsValidIndex(SlotIndex) || !Slots[SlotIndex]) return false;
	AItemBase* Item = Slots[SlotIndex];
	if (!PlaceOnFloor(Item, bAllowStacking)) return false;
	Slots[SlotIndex] = nullptr;
	CommitSlotsChange();
	UE_LOG(LogDimhallow, Log, TEXT("[Inventory][Server] %s dropped slot: %d / actor: %s"),
		*Pawn->GetName(), SlotIndex + 1, *Item->GetName());
	return true;
}

bool UInventoryComponent::PlaceOnFloor(AItemBase* Item, bool bAllowStacking, const FVector2D& Offset)
{
	APawn* Pawn = GetOwnerPawn();
	if (!Pawn || !Pawn->HasAuthority() || !IsValid(Item)) return false;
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
	// Offset이 있으면 그만큼 옆 바닥을 찾고, 경로 검사는 몸 중심에서 시작해 벽 너머로 놓이지 않게 합니다.
	const FVector ProbeStart(Pawn->GetActorLocation().X, Pawn->GetActorLocation().Y, Pawn->GetPawnViewLocation().Z);
	const FVector FloorProbe = ProbeStart + FVector(Offset.X, Offset.Y, 0.0f);
	UWorld* World = GetWorld();
	FHitResult FloorHit;
	// 경사진 땅이나 다른 아이템 위에도 놓을 수 있습니다. 너무 가파른 곳(벽 등)만 거부합니다.
	// bAllowStacking은 예전 호출과의 호환용으로만 남아 있습니다.
	(void)bAllowStacking;
	if (!World->LineTraceSingleByChannel(FloorHit, FloorProbe, FloorProbe - FVector(0, 0, DropFloorSearchDistance), ECC_Visibility, Params) ||
		FloorHit.ImpactNormal.Z < FMath::Cos(FMath::DegreesToRadians(DropMaxFloorAngle)))
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Inventory][Server] Drop rejected: no suitable floor"));
		return false;
	}

	// 바라보는 방향(수평 회전)대로 돌린 뒤, 바닥 기울기에 맞춰 눕힙니다. 겹침 검사도 같은 방향의 상자로 합니다.
	const FQuat YawQuat = FRotator(0.0f, Pawn->GetViewRotation().Yaw, 0.0f).Quaternion();
	const FVector Up = FloorHit.ImpactNormal.GetSafeNormal();
	const FQuat DropQuat = FQuat::FindBetweenNormals(FVector::UpVector, Up) * YawQuat;
	const FRotator DropRotation = DropQuat.Rotator();
	const FCollisionShape Shape = FCollisionShape::MakeBox(Extent);
	// 울퉁불퉁한 땅에 살짝 파묻히면 조금씩 띄워 가며 빈자리를 찾습니다.
	FVector Center;
	bool bFound = false;
	for (float Lift = 3.0f; Lift <= DropMaxLift + 3.0f; Lift += 5.0f)
	{
		Center = FloorHit.ImpactPoint + Up * (Extent.Z + Lift);
		if (!World->OverlapBlockingTestByChannel(Center, DropQuat, ECC_Visibility, Shape, Params))
		{
			bFound = true;
			break;
		}
	}
	FHitResult PathHit;
	// 경로 검사로 벽 너머에 놓이는 것을 막고, 최종 부피 검사로 겹침을 막습니다.
	if (!bFound || World->SweepSingleByChannel(PathHit, ProbeStart, Center, DropQuat, ECC_Visibility, Shape, Params))
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Inventory][Server] Drop rejected: blocked placement"));
		return false;
	}

	// 검사한 메시 중심을 액터 원점으로 환산해 그 자리에 다시 보이게 합니다.
	Item->OnDropped(Center - DropQuat.RotateVector(Bounds.Origin), DropRotation);
	return true;
}

bool UInventoryComponent::DropAllItemsAround()
{
	APawn* Pawn = GetOwnerPawn();
	if (!Pawn || !Pawn->HasAuthority()) return false;
	// 시체 둘레로 흩어지게, 아이템마다 다른 방향으로 70~160cm 떨어진 바닥을 찾습니다. 막혀 있으면 더 멀리, 다른 방향을 봅니다.
	FRandomStream Random(FPlatformTime::Cycles());
	const float StartAngle = Random.FRandRange(0.0f, 360.0f);
	int32 Dropped = 0;
	auto Place = [&](AItemBase* Item)
	{
		for (const float Radius : { 80.0f, 120.0f, 160.0f, 50.0f })
			for (int32 Step = 0; Step < 8; ++Step)
			{
				const float Angle = FMath::DegreesToRadians(StartAngle + (Dropped * 137.5f) + Step * 45.0f + Random.FRandRange(-15.0f, 15.0f));
				const float Distance = Radius + Random.FRandRange(-10.0f, 10.0f);
				if (PlaceOnFloor(Item, true, FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Distance))
				{
					++Dropped;
					return true;
				}
			}
		return false;
	};
	bool bFinished = true;
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		if (!Slots[Index]) continue;
		if (Place(Slots[Index]))
		{
			UE_LOG(LogDimhallow, Log, TEXT("[Inventory][Server] %s dropped on death: %s"), *Pawn->GetName(), *Slots[Index]->GetName());
			Slots[Index] = nullptr;
		}
		else bFinished = false;
	}
	// 샷건 예비 탄은 그만큼 담은 탄약 상자로 떨어뜨립니다.
	if (ReserveShells > 0)
	{
		if (UClass* AmmoClass = UShopSettings::Get()->AmmoItemClass.LoadSynchronous())
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AAmmoItem* Box = GetWorld()->SpawnActor<AAmmoItem>(AmmoClass, Pawn->GetActorTransform(), Params))
			{
				Box->SetShellCount(ReserveShells);
				if (Place(Box)) ReserveShells = 0;
				else { Box->Destroy(); bFinished = false; }
			}
		}
	}
	CommitSlotsChange();
	return bFinished;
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
		UE_LOG(LogDimhallow, Log, TEXT("[Inventory][Disconnect] %s all slots released"), *GetNameSafe(GetOwner()));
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
	UE_LOG(LogDimhallow, Log, TEXT("[Inventory][Server] %s removed slot: %d / actor: %s"),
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
		UE_LOG(LogDimhallow, Log, TEXT("[Inventory] Slot %d: %s"),
			Index + 1, *GetNameSafe(Slots[Index].Get()));
	}
	OnInventoryChanged.Broadcast();
}

void UInventoryComponent::OnRep_EquippedItem()
{
	UE_LOG(LogDimhallow, Log, TEXT("[Equipment] %s applied: %s"),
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

bool UInventoryComponent::DropItem(AItemBase* Item)
{
	const int32 SlotIndex = Item ? Slots.IndexOfByKey(Item) : INDEX_NONE;
	return SlotIndex != INDEX_NONE && TryDropSlot(SlotIndex, false);
}

bool UInventoryComponent::IsHoldingHeavyItem() const
{
	return EquippedItem && EquippedItem->IsHeavyCarry();
}
