#include "Shop/ShopRules.h"
#include "Shop/ShopSettings.h"
#include "gogamesoCharacter.h"
#include "gogamesoPlayerState.h"
#include "gogameso.h"
#include "Inventory/InventoryComponent.h"
#include "Items/AmmoItem.h"
#include "Items/ItemBase.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "gogamesoPlayerController.h"
#include "Match/RoundSummary.h"
#include "Interaction/GeneratorActor.h"
#include "EngineUtils.h"
#include "MapGen/MapGenDirector.h"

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

FItemCounts FShopRules::CountCarriedItems(const AgogamesoCharacter* Character)
{
	FItemCounts Counts;
	const UInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;
	if (!Inventory) return Counts;
	for (int32 Index = 0; Index < Inventory->MaxSlots; ++Index)
		if (const AItemBase* Item = Inventory->GetSlotItem(Index)) Counts.FindOrAdd(Item->GetClass())++;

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

FItemCounts FShopRules::GetTeamStartingItems(const UWorld* World)
{
	// 생성 맵은 시작 모듈에 실제로 놓은 기본 아이템(맵 생성기의 StartingItems)을 씁니다. 상점 설정 목록과 따로 관리되면
	// 한쪽에만 있는 아이템(지도 등)을 들고 나갔을 때 산 물건으로 잘못 남기 때문입니다.
	if (const AMapGenDirector* Director = AMapGenDirector::Find(World))
	{
		FItemCounts Counts;
		for (const TSubclassOf<AItemBase>& Kind : Director->StartingItems)
			if (Kind) Counts.FindOrAdd(Kind)++;
		return Counts;
	}
	return GetTeamStartingItems();
}

void FShopRules::SettleAbandonedRound(UWorld* World)
{
	if (!World || World->GetNetMode() == NM_Client) return;
	const ARoundState* Round = ARoundState::Find(World);
	if (!Round || Round->Outcome != ERoundOutcome::Playing) return;

	// 판 도중에 로비로 돌아가면 그 순간 살아 있는 사람(탈출한 사람 포함)만 산 아이템을 지킵니다.
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		auto* State = PC ? PC->GetPlayerState<AgogamesoPlayerState>() : nullptr;
		const auto* Character = PC ? Cast<AgogamesoCharacter>(PC->GetPawn()) : nullptr;
		if (!State) continue;
		const bool bAlive = IsValid(Character) && !Character->IsDowned() && !Character->IsDead();
		UE_LOG(Loggogameso, Log, TEXT("[Shop][Server] Left mid-round: %s %s bought items"),
			*State->GetPlayerName(), bAlive ? TEXT("keeps") : TEXT("loses"));
		if (!bAlive) State->ClearPurchases();
	}
}

void FShopRules::SettleRound(UWorld* World, ERoundOutcome Outcome)
{
	if (!World || World->GetNetMode() == NM_Client || Outcome == ERoundOutcome::Playing) return;

	TArray<AgogamesoPlayerState*> States;
	TArray<AgogamesoPlayerController*> Controllers;
	TArray<FRoundCarry> Players;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		auto* State = PC ? PC->GetPlayerState<AgogamesoPlayerState>() : nullptr;
		if (!State) continue;
		const auto* Character = Cast<AgogamesoCharacter>(PC->GetPawn());
		FRoundCarry& Carry = Players.AddDefaulted_GetRef();
		Carry.bEscaped = IsValid(Character) && Character->HasEscaped();
		for (const FPurchasedItem& Entry : State->GetPurchases()) Carry.Purchased.Add(Entry.ItemClass, Entry.Count);
		if (Carry.bEscaped) Carry.Carried = CountCarriedItems(Character);
		States.Add(State);
		Controllers.Add(Cast<AgogamesoPlayerController>(It->Get()));
	}

	const TArray<FItemCounts> Next = ComputeNextPurchases(Outcome, Players, GetTeamStartingItems(World));
	// 판매기에 판 상품 값은 누가 팔았든 팀 전체 몫입니다. 클리어하면 살아서 탈출한 사람마다 그 합을 받습니다.
	const ARoundState* Round = ARoundState::Find(World);
	const int32 Sold = Round ? Round->SoldValue : 0;
	const int32 Bonus = UShopSettings::Get()->VictoryReward;
	const int32 Reward = Bonus + Sold;

	// 로비로 돌아가서 보여 줄 결산 내용. 팀원별 결과와 판 기록은 모두 같고, 받은 돈만 사람마다 다릅니다.
	FRoundSummary Summary;
	Summary.bVictory = Outcome == ERoundOutcome::Victory;
	Summary.SoldValue = Sold;
	Summary.ItemsSold = Round ? Round->SoldCount : 0;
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
		States[Index]->SetPurchases(Next[Index]);
		const bool bPaid = Outcome == ERoundOutcome::Victory && Players[Index].bEscaped;
		if (bPaid) States[Index]->GiveMoneyOnServer(Reward);
		if (AgogamesoPlayerController* PC = Controllers[Index])
		{
			FRoundSummary Mine = Summary;
			Mine.Players[Index].bSelf = true;
			Mine.VictoryReward = bPaid ? Bonus : 0;
			Mine.SaleReward = bPaid ? Sold : 0;
			PC->ClientReceiveRoundSummary(Mine);
		}
		UE_LOG(Loggogameso, Log, TEXT("[Shop][Server] Round settled for %s: escaped=%d, kinds kept=%d, sold value=%d"),
			*States[Index]->GetPlayerName(), Players[Index].bEscaped ? 1 : 0, Next[Index].Num(), Sold);
	}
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
