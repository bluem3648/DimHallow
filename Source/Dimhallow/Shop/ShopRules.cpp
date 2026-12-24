#include "Shop/ShopRules.h"
#include "Shop/ShopSettings.h"
#include "DimhallowCharacter.h"
#include "DimhallowPlayerState.h"
#include "Shop/RoomBank.h"
#include "Dimhallow.h"
#include "Inventory/InventoryComponent.h"
#include "Items/CrowbarItem.h"
#include "Items/AmmoItem.h"
#include "Items/RelicItem.h"
#include "Items/ValuableItem.h"
#include "Engine/DataTable.h"
#include "Items/KeycardItem.h"
#include "Items/ItemBase.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "DimhallowPlayerController.h"
#include "Match/RoundSummary.h"
#include "Interaction/GeneratorActor.h"
#include "EngineUtils.h"
#include "MapGen/MapGenDirector.h"
#include "Items/BatteryItem.h"
#include "Items/WasteItem.h"
#include "Items/OfferingItem.h"
#include "GameFramework/PlayerState.h"

TArray<FItemCounts> FShopRules::ComputeNextPurchases(ERoundOutcome Outcome, const TArray<FRoundCarry>& Players, const FItemCounts& TeamStartingItems)
{
	TArray<FItemCounts> Result;
	Result.SetNum(Players.Num());
	// 전원 사망이면 구매 아이템을 모두 잃습니다. 돈은 건드리지 않습니다.
	if (Outcome != ERoundOutcome::Victory) return Result;

	// 탈출한 사람이 들고 나간 아이템 종류를 모읍니다. 탈출하지 못한 사람은 빈 목록입니다.
	TSet<TSubclassOf<AItemBase>> Kinds;
	for (const FRoundCarry& Player : Players)
		if (Player.bEscaped)
			for (const TPair<TSubclassOf<AItemBase>, int32>& Pair : Player.Carried) Kinds.Add(Pair.Key);

	for (const TSubclassOf<AItemBase>& Kind : Kinds)
	{
		TArray<int32> Carriers;
		for (int32 Index = 0; Index < Players.Num(); ++Index)
			if (Players[Index].bEscaped && Players[Index].Carried.FindRef(Kind) > 0) Carriers.Add(Index);

		// 팀 기본 개수는 그 아이템을 덜 산 사람부터 빼서, 산 사람이 자기 몫을 지키게 합니다.
		Carriers.StableSort([&Players, &Kind](int32 A, int32 B)
		{
			return Players[A].Purchased.FindRef(Kind) < Players[B].Purchased.FindRef(Kind);
		});
		int32 StartingLeft = TeamStartingItems.FindRef(Kind);
		for (const int32 Index : Carriers)
		{
			const int32 Carried = Players[Index].Carried.FindRef(Kind);
			const int32 Taken = FMath::Min(StartingLeft, Carried);
			StartingLeft -= Taken;
			if (Carried - Taken > 0) Result[Index].Add(Kind, Carried - Taken);
		}
	}
	return Result;
}

FItemCounts FShopRules::CountCarriedItems(const ADimhallowCharacter* Character)
{
	FItemCounts Counts;
	const UInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;
	if (!Inventory) return Counts;
	for (int32 Index = 0; Index < Inventory->MaxSlots; ++Index)
	{
		const AItemBase* Item = Inventory->GetSlotItem(Index);
		// 유골함은 이번 판에 죽은 사람의 것이라 다음 판으로 넘기지 않습니다. 넘기면 주인 없는 유골함이 산 물건처럼 놓입니다.
		// 키카드도 이번 판에만 쓰는 것이라 넘기지 않습니다.
		if (!Item || Item->IsA<ARelicItem>() || Item->IsA<AKeycardItem>()) continue;
		// 총알은 여러 상자가 한 칸에 합쳐지므로 담긴 발수로 몇 상자인지 셉니다. 한 상자가 안 되게 남았어도 한 상자로 칩니다.
		const AAmmoItem* Ammo = Cast<AAmmoItem>(Item);
		Counts.FindOrAdd(Item->GetClass()) += Ammo ? FMath::Max(1, Ammo->GetShellCount() / FMath::Max(1, Ammo->GetClass()->GetDefaultObject<AAmmoItem>()->GetShellCount())) : Item->GetStackCount();
	}

	// 샷건을 든 채 주운 총알은 예비탄으로 합쳐지므로, 시작 예비탄을 넘는 만큼을 총알 아이템으로 셉니다.
	const UClass* AmmoClass = UShopSettings::Get()->AmmoItemClass.LoadSynchronous();
	const AAmmoItem* AmmoDefaults = AmmoClass ? Cast<AAmmoItem>(AmmoClass->GetDefaultObject()) : nullptr;
	const int32 ExtraShells = Inventory->GetReserveShells() - Inventory->GetStartingReserveShells();
	if (AmmoDefaults && ExtraShells > 0)
	{
		const int32 Items = ExtraShells / FMath::Max(1, AmmoDefaults->GetShellCount());
		if (Items > 0) Counts.FindOrAdd(const_cast<UClass*>(AmmoClass)) += Items;
	}
	return Counts;
}

FItemCounts FShopRules::GetTeamStartingItems()
{
	FItemCounts Counts;
	for (const FShopItemCount& Entry : UShopSettings::Get()->TeamStartingItems)
		if (UClass* Class = Entry.ItemClass.LoadSynchronous())
			if (Entry.Count > 0) Counts.FindOrAdd(Class) += Entry.Count;
	return Counts;
}

int32 FShopRules::GetQuota(int32 Growth)
{
	const UShopSettings* Settings = UShopSettings::Get();
	return FMath::Max(0, Settings->FirstQuota + FMath::Max(0, Growth));
}

int32 FShopRules::RollQuotaIncrease()
{
	const UShopSettings* Settings = UShopSettings::Get();
	const int32 Low = FMath::Max(0, Settings->QuotaIncreaseMin);
	const int32 High = FMath::Max(Low, Settings->QuotaIncreaseMax);
	// 10 단위로 떨어뜨려 할당량과 그 5분의 1(키카드)이 깔끔한 숫자가 되게 합니다
	return FMath::Clamp(FMath::RandRange(FMath::DivideAndRoundUp(Low, 10), FMath::Max(FMath::DivideAndRoundUp(Low, 10), High / 10)) * 10, Low, High);
}

int32 FShopRules::GetKeycardTarget(int32 Quota)
{
	// 1000의 0.2가 부동소수 오차로 201이 되지 않게 아주 조금 빼고 올림합니다
	return FMath::Max(0, FMath::CeilToInt32(Quota * UShopSettings::Get()->KeycardShare - 0.01f));
}

int32 FShopRules::CountTowardsQuota(int32 Amount, int32 Quota, int32& InOutProgress)
{
	if (Amount <= 0) return 0;
	// 할당량은 꽉 차면 더 오르지 않습니다. 돈은 이와 상관없이 전부 방 돈에 들어갑니다
	const int32 Counted = FMath::Clamp(Quota - InOutProgress, 0, Amount);
	InOutProgress += Counted;
	return Counted;
}

FItemCounts FShopRules::GetPlayerStartingItems()
{
	FItemCounts Counts;
	for (const FShopItemCount& Entry : UShopSettings::Get()->PlayerStartingItems)
		if (UClass* Class = Entry.ItemClass.LoadSynchronous())
			if (Entry.Count > 0) Counts.FindOrAdd(Class) += Entry.Count;
	return Counts;
}

FItemCounts FShopRules::GetTeamStartingItems(const UWorld* World)
{
	// 생성 맵은 시작 모듈에 실제로 놓은 기본 아이템(맵 생성기의 StartingItems)을 씁니다. 상점 설정 목록과 따로 관리되면
	// 한쪽에만 있는 아이템(지도 등)을 들고 나갔을 때 산 물건으로 잘못 남기 때문입니다.
	FItemCounts Counts;
	if (const AMapGenDirector* Director = AMapGenDirector::Find(World))
	{
		for (const TSubclassOf<AItemBase>& Kind : Director->StartingItems)
			if (Kind) Counts.FindOrAdd(Kind)++;
	}
	else Counts = GetTeamStartingItems();

	// 사람마다 받은 기본 아이템(손전등)도 판에 있는 사람 수만큼 기본으로 칩니다. 들고 나가도 산 물건으로 남지 않습니다
	int32 Players = 0;
	if (World)
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			if (It->Get() && It->Get()->PlayerState) ++Players;
	for (const TPair<TSubclassOf<AItemBase>, int32>& Pair : GetPlayerStartingItems())
		Counts.FindOrAdd(Pair.Key) += Pair.Value * Players;
	return Counts;
}

void FShopRules::SettleAbandonedRound(UWorld* World)
{
	if (!World || World->GetNetMode() == NM_Client) return;
	const ARoundState* Round = ARoundState::Find(World);
	if (!Round || Round->Outcome != ERoundOutcome::Playing) return;

	// 판 도중에 방장이 포기하고 로비로 돌아가면 전원 사망과 똑같이 정산합니다. 모두 들고 있던 아이템을 잃고 보상이 없습니다
	SettleRound(World, ERoundOutcome::Defeat);
}

void FShopRules::SettleRound(UWorld* World, ERoundOutcome Outcome)
{
	if (!World || World->GetNetMode() == NM_Client || Outcome == ERoundOutcome::Playing) return;

	TArray<ADimhallowPlayerState*> States;
	TArray<ADimhallowPlayerController*> Controllers;
	TArray<FRoundCarry> Players;
	int32 Escaped = 0;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		auto* State = PC ? PC->GetPlayerState<ADimhallowPlayerState>() : nullptr;
		if (!State) continue;
		const auto* Character = Cast<ADimhallowCharacter>(PC->GetPawn());
		FRoundCarry& Carry = Players.AddDefaulted_GetRef();
		Carry.bEscaped = IsValid(Character) && Character->HasEscaped();
		if (Carry.bEscaped)
		{
			Carry.Carried = CountCarriedItems(Character);
			++Escaped;
		}
		States.Add(State);
		Controllers.Add(Cast<ADimhallowPlayerController>(It->Get()));
	}

	// 아이템은 사람마다 들고 다닙니다. 이긴 판에서 탈출한 사람은 들고 나온 것을 그대로 갖고, 못 나온 사람은 모두 잃습니다.
	// 진 판(전멸·포기)은 모두 잃고, 대신 처음처럼 기본 아이템(손전등)을 다시 받습니다
	TSet<TWeakObjectPtr<APlayerState>> Everyone;
	for (ADimhallowPlayerState* State : States) Everyone.Add(State);
	if (Outcome == ERoundOutcome::Victory) RecordLoadouts(World, Everyone, true);
	else if (ARoomBank* Room = ARoomBank::Get(World))
		for (ADimhallowPlayerState* State : States) Room->GetLedger()->SetLoadout(GetPlayerKey(State), GetStartingLoadout());

	// 판매 리프트에 판 돈은 그때그때 방 돈에 들어갔습니다. 이기면 기본 보상에 살아 나온 사람 수만큼 더해 방 돈에 넣습니다.
	const UShopSettings* Settings = UShopSettings::Get();
	const ARoundState* Round = ARoundState::Find(World);
	const int32 Reward = Outcome == ERoundOutcome::Victory ? Settings->VictoryRewardBase + Settings->VictoryRewardPerEscaped * Escaped : 0;
	ARoomBank* Bank = ARoomBank::Get(World);
	EQuotaResult QuotaResult = EQuotaResult::Ongoing;
	int32 QuotaTotal = Round ? Round->QuotaProgress : 0;
	const int32 RoundQuota = Bank ? Bank->GetQuota() : 0;
	const int32 RoundsUsed = Bank ? Bank->GetQuotaRoundsPlayed() + 1 : 0;
	if (Bank)
	{
		Bank->SetPurchases(FItemCounts());
		Bank->AddMoney(Reward);
		// 할당량은 여러 판에 걸쳐 모읍니다. 탈출한 판에서 번 돈만 쌓이고, 진 판도 한 판을 씁니다
		const bool bWon = Outcome == ERoundOutcome::Victory;
		if (!bWon) QuotaTotal = Bank->GetQuotaBanked();
		QuotaResult = Bank->FinishQuotaRound(bWon ? QuotaTotal : INDEX_NONE);
		// 판이 정상적으로 끝났을 때만 저장합니다. 판 도중의 변화는 여기서 처음 파일에 남습니다.
		Bank->Commit();
	}

	// 로비로 돌아가서 보여 줄 결산 내용. 모두 같은 내용이고, 자기 줄에만 표시가 붙습니다.
	FRoundSummary Summary;
	Summary.bVictory = Outcome == ERoundOutcome::Victory;
	Summary.SoldValue = Round ? Round->SoldValue : 0;
	Summary.ItemsSold = Round ? Round->SoldCount : 0;
	Summary.VictoryReward = Reward;
	Summary.SaleReward = Round ? Round->EarnedPaid : 0;
	Summary.Quota = RoundQuota;
	Summary.QuotaProgress = QuotaTotal;
	Summary.NextQuota = Bank ? Bank->GetQuota() : 0;
	Summary.QuotaRoundsPlayed = RoundsUsed;
	Summary.QuotaRounds = Settings->QuotaRounds;
	Summary.bQuotaFilled = QuotaResult == EQuotaResult::Filled;
	Summary.RoomMoney = Bank ? Bank->GetMoney() : 0;
	Summary.bRoomWiped = QuotaResult == EQuotaResult::Failed;
	if (Round) Summary.DurationSeconds = FMath::Max(0, FMath::RoundToInt32(World->GetTimeSeconds() - Round->RoundStartTime));
	for (TActorIterator<AGeneratorActor> It(World); It; ++It)
	{
		++Summary.GeneratorsTotal;
		if (It->IsPowered()) ++Summary.GeneratorsPowered;
	}
	for (int32 Index = 0; Index < States.Num(); ++Index)
	{
		FRoundSummaryPlayer& Row = Summary.Players.AddDefaulted_GetRef();
		Row.Name = States[Index]->GetPlayerName();
		Row.bEscaped = Players[Index].bEscaped;
	}
	for (int32 Index = 0; Index < States.Num(); ++Index)
	{
		if (ADimhallowPlayerController* PC = Controllers[Index])
		{
			FRoundSummary Mine = Summary;
			Mine.Players[Index].bSelf = true;
			PC->ClientReceiveRoundSummary(Mine);
		}
	}
	UE_LOG(LogDimhallow, Log, TEXT("[Shop][Server] Round settled: escaped %d/%d, reward %d, room money %d"),
		Escaped, States.Num(), Reward, Summary.RoomMoney);
}

TArray<AItemBase*> FShopRules::SpawnItemsInFront(UWorld* World, const FTransform& Start, const TArray<TSubclassOf<AItemBase>>& Items)
{
	TArray<AItemBase*> Spawned;
	if (!World) return Spawned;
	for (const TSubclassOf<AItemBase>& ItemClass : Items)
	{
		if (!ItemClass) continue;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AItemBase* Item = World->SpawnActor<AItemBase>(ItemClass, Start, Params)) Spawned.Add(Item);
	}
	LayOutItemsInFront(World, Start, Spawned);
	return Spawned;
}

TArray<AItemBase*> FShopRules::SpawnMergingAmmo(UWorld* World, const FTransform& Where, const TArray<TSubclassOf<AItemBase>>& Items)
{
	TArray<AItemBase*> Spawned;
	if (!World) return Spawned;
	AAmmoItem* AmmoBox = nullptr;
	for (const TSubclassOf<AItemBase>& ItemClass : Items)
	{
		if (!ItemClass) continue;
		// 탄약은 첫 상자에 나머지 상자의 탄 수를 더해 한 상자로 만듭니다
		if (AmmoBox && ItemClass->IsChildOf(AAmmoItem::StaticClass()))
		{
			AmmoBox->AddShells(GetDefault<AAmmoItem>(ItemClass)->GetShellCount());
			continue;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AItemBase* Item = World->SpawnActor<AItemBase>(ItemClass, Where, Params);
		if (!Item) continue;
		if (AAmmoItem* Ammo = Cast<AAmmoItem>(Item)) AmmoBox = Ammo;
		Spawned.Add(Item);
	}
	return Spawned;
}

void FShopRules::LayOutItemsInFront(UWorld* World, const FTransform& Start, const TArray<AItemBase*>& Items)
{
	if (!World || Items.Num() == 0) return;
	const UShopSettings* Settings = UShopSettings::Get();
	const FVector Forward = Start.GetRotation().GetForwardVector().GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	const int32 PerRow = FMath::Max(1, Settings->ItemsPerRow);

	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		AItemBase* Item = Items[Index];
		if (!IsValid(Item)) continue;
		// 시작 위치 앞에 줄을 지어 놓고, 한 줄이 차면 더 앞쪽에 다음 줄을 놓습니다.
		const int32 Row = Index / PerRow;
		const int32 InRow = FMath::Min(PerRow, Items.Num() - Row * PerRow);
		const float Side = (Index % PerRow - (InRow - 1) * 0.5f) * Settings->ItemLayoutSpacing;
		const FVector Spot = Start.GetLocation() + Forward * (Settings->ItemLayoutDistance + Row * Settings->ItemLayoutSpacing) + Right * Side;
		Item->SetActorLocationAndRotation(Spot, Start.Rotator());

		// 아이템은 물리가 없으므로 바닥을 찾아 메시 밑면이 바닥에 닿게 둡니다. 바닥이 없으면 그 높이에 둡니다.
		FHitResult Floor;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(ShopItemFloor), false, Item);
		const UStaticMeshComponent* Mesh = Item->GetItemMesh();
		if (Mesh && Mesh->GetStaticMesh() && World->LineTraceSingleByChannel(Floor, Spot + FVector(0, 0, 100), Spot - FVector(0, 0, 400), ECC_Visibility, Query))
		{
			const FBoxSphereBounds Bounds = Mesh->GetStaticMesh()->GetBounds().TransformBy(FTransform(FQuat::Identity, FVector::ZeroVector, Mesh->GetRelativeScale3D()));
			const FVector Center = Floor.ImpactPoint + FVector(0, 0, Bounds.BoxExtent.Z + 3.0f);
			Item->SetActorLocationAndRotation(Center - Bounds.Origin, FRotator::ZeroRotator);
		}
	}
}

TArray<TSubclassOf<AItemBase>> FShopRules::ExpandCounts(const FItemCounts& Counts)
{
	TArray<TSubclassOf<AItemBase>> Items;
	for (const TPair<TSubclassOf<AItemBase>, int32>& Pair : Counts)
		for (int32 Index = 0; Index < Pair.Value; ++Index) Items.Add(Pair.Key);
	return Items;
}

TArray<FSavedItem> FShopRules::GetStartingLoadout()
{
	TArray<FSavedItem> Items;
	for (const TSubclassOf<AItemBase>& Kind : ExpandCounts(GetPlayerStartingItems()))
		if (Kind) Items.AddDefaulted_GetRef().ItemClass = Kind->GetPathName();
	return Items;
}

FString FShopRules::GetPlayerKey(const APlayerState* State)
{
	if (!State) return FString();
	return State->GetUniqueId().IsValid() ? State->GetUniqueId().ToString() : State->GetPlayerName();
}

TArray<FSavedItem> FShopRules::CaptureLoadout(const ADimhallowCharacter* Character)
{
	TArray<FSavedItem> Items;
	const UInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;
	if (!Inventory) return Items;
	for (int32 Index = 0; Index < Inventory->MaxSlots; ++Index)
	{
		const AItemBase* Item = Inventory->GetSlotItem(Index);
		// 유골함·키카드·발전기 배터리·폐기물은 그 판에만 쓰는 것이라 남기지 않습니다
		if (!Item || Item->IsA<ARelicItem>() || Item->IsA<AKeycardItem>() || Item->IsA<ABatteryItem>() || Item->IsA<AWasteItem>() || Item->IsA<AOfferingItem>()) continue;
		FSavedItem& Saved = Items.AddDefaulted_GetRef();
		Saved.ItemClass = Item->GetClass()->GetPathName();
		Saved.Level = Item->GetUpgradeLevel();
		if (const AAmmoItem* Ammo = Cast<AAmmoItem>(Item)) Saved.Shells = Ammo->GetShellCount();
		Saved.Count = Item->GetStackCount();
		if (const ACrowbarItem* Crowbar = Cast<ACrowbarItem>(Item)) Saved.Wear = Crowbar->GetBlowsUsed();
	}
	// 샷건 예비탄은 판마다 기본만큼 다시 받으므로, 그보다 많은 만큼만 총알 상자로 남깁니다
	const int32 ExtraShells = Inventory->GetReserveShells() - Inventory->GetStartingReserveShells();
	const UClass* AmmoClass = UShopSettings::Get()->AmmoItemClass.LoadSynchronous();
	if (AmmoClass && ExtraShells > 0)
	{
		FSavedItem& Saved = Items.AddDefaulted_GetRef();
		Saved.ItemClass = AmmoClass->GetPathName();
		Saved.Shells = ExtraShells;
	}
	return Items;
}

void FShopRules::RestoreLoadout(ADimhallowCharacter* Character, const TArray<FSavedItem>& Items)
{
	UWorld* World = Character ? Character->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_Client) return;
	TArray<AItemBase*> Dropped;
	for (const FSavedItem& Saved : Items)
	{
		UClass* Class = FSoftClassPath(Saved.ItemClass).TryLoadClass<AItemBase>();
		if (!Class) continue;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AItemBase* Item = World->SpawnActor<AItemBase>(Class, Character->GetActorTransform(), Params);
		if (!Item) continue;
		Item->SetUpgradeLevel(Saved.Level);
		if (AAmmoItem* Ammo = Cast<AAmmoItem>(Item); Ammo && Saved.Shells > 0) Ammo->SetShellCount(Saved.Shells);
		if (Saved.Count > 1) Item->SetStackCount(Saved.Count);
		if (ACrowbarItem* Crowbar = Cast<ACrowbarItem>(Item); Crowbar && Saved.Wear > 0) Crowbar->SetBlowsUsed(Saved.Wear);
		if (!Character->GetInventory() || Character->GetInventory()->TryAddItem(Item) == INDEX_NONE) Dropped.Add(Item);
	}
	LayOutItemsInFront(World, Character->GetActorTransform(), Dropped);
	UE_LOG(LogDimhallow, Log, TEXT("[Loadout][Server] Gave %s back %d kept items"), *GetNameSafe(Character->GetPlayerState()), Items.Num());
}

void FShopRules::RecordLoadouts(UWorld* World, const TSet<TWeakObjectPtr<APlayerState>>& Players, bool bEscapedOnly)
{
	if (!World || World->GetNetMode() == NM_Client) return;
	ARoomBank* Bank = ARoomBank::Get(World);
	URoomLedger* Ledger = Bank ? Bank->GetLedger() : nullptr;
	if (!Ledger) return;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		APlayerState* State = PC ? PC->PlayerState.Get() : nullptr;
		// 아직 아이템을 돌려받지 않은 사람은 기록하지 않습니다. 빈손으로 덮어쓰면 남긴 아이템을 잃습니다
		if (!State || !Players.Contains(State)) continue;
		const auto* Character = Cast<ADimhallowCharacter>(PC->GetPawn());
		// 로비에서 잠깐 캐릭터가 없을 때(출발 직전 등)는 기록을 건드리지 않습니다. 빈손으로 덮어쓰면 아이템을 잃습니다
		if (!bEscapedOnly && !Character) continue;
		const bool bKeeps = Character && (!bEscapedOnly || Character->HasEscaped());
		Ledger->SetLoadout(GetPlayerKey(State), bKeeps ? CaptureLoadout(Character) : TArray<FSavedItem>());
	}
}

int32 FShopRules::GetSellPrice(const AItemBase* Item)
{
	if (!Item) return 0;
	const UShopSettings* Settings = UShopSettings::Get();
	// 판매 가격표에서 아이템 클래스에 가장 가까운 행을 찾습니다. 블루프린트 자식은 부모 클래스의 행을 물려받습니다
	if (const UDataTable* Table = Settings->SellPriceTable.LoadSynchronous())
	{
		TArray<FItemSellPriceRow*> Rows;
		Table->GetAllRows<FItemSellPriceRow>(TEXT("SellPrice"), Rows);
		for (const UClass* Class = Item->GetClass(); Class && Class != AItemBase::StaticClass()->GetSuperClass(); Class = Class->GetSuperClass())
			for (const FItemSellPriceRow* Row : Rows)
				if (Row && Row->ItemClass.ToSoftObjectPath() == FSoftObjectPath(Class))
					return Row->Price * FMath::Max(Item->GetStackCount(), 1);
	}
	// 표에 없는 판매품은 자기 값을, 그 밖의 물건은 기본값을 받습니다
	if (const AValuableItem* Valuable = Cast<AValuableItem>(Item)) return Valuable->GetPrice();
	return Settings->UnlistedSellPrice * FMath::Max(Item->GetStackCount(), 1);
}
