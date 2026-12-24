#include "Shop/RoomBank.h"
#include "Dimhallow.h"
#include "Items/ItemBase.h"
#include "Match/RoundState.h"
#include "Shop/ShopSettings.h"
#include "Shop/ShopRules.h"
#include "Multiplayer/MultiplayerMapSettings.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"
#include "Net/UnrealNetwork.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
	/** Marks a room save ("GGRS") */
	constexpr uint32 RoomSaveMagic = 0x53524747;

	/** Bytes before the save game data: magic, data length, CRC of the data */
	constexpr int32 RoomSaveHeaderSize = sizeof(uint32) * 3;

	/** Most of one item kind a save may bring back, so a broken count cannot flood the start of a round */
	constexpr int32 MaxSavedCount = 99;
}

// ---------------------------------------------------------------------------------------------------------------
// URoomLedger

void URoomLedger::Reset(int32 StartingMoney, const FString& InSaveSlot)
{
	SaveSlot = InSaveSlot;
	Money = SavedMoney = FMath::Max(0, StartingMoney);
	Purchases.Reset();
	SavedPurchases.Reset();
	UnlockedMaps.Reset();
	SavedUnlockedMaps.Reset();
	SelectedMap.Reset();
	SavedSelectedMap.Reset();
	ClearedQuotas = SavedClearedQuotas = 0;
	QuotaGrowth = SavedQuotaGrowth = 0;
	QuotaBanked = SavedQuotaBanked = 0;
	QuotaRoundsPlayed = SavedQuotaRoundsPlayed = 0;
	Loadouts.Reset();
	SavedLoadouts.Reset();
	bCorpseLiftModules = bSavedCorpseLiftModules = false;
	bMonsterDrops = bSavedMonsterDrops = true;
}

void URoomLedger::SetLoadout(const FString& PlayerKey, const TArray<FSavedItem>& Items)
{
	if (PlayerKey.IsEmpty()) return;
	FPlayerLoadout* Found = Loadouts.FindByPredicate([&PlayerKey](const FPlayerLoadout& L) { return L.PlayerKey == PlayerKey; });
	if (!Found) { Found = &Loadouts.AddDefaulted_GetRef(); Found->PlayerKey = PlayerKey; }
	Found->Items = Items;
}

bool URoomLedger::AreLoadoutsChanged() const
{
	if (Loadouts.Num() != SavedLoadouts.Num()) return true;
	for (int32 i = 0; i < Loadouts.Num(); ++i)
	{
		const FPlayerLoadout& A = Loadouts[i];
		const FPlayerLoadout& B = SavedLoadouts[i];
		if (A.PlayerKey != B.PlayerKey || A.Items.Num() != B.Items.Num()) return true;
		for (int32 j = 0; j < A.Items.Num(); ++j)
			if (A.Items[j].ItemClass != B.Items[j].ItemClass || A.Items[j].Level != B.Items[j].Level || A.Items[j].Shells != B.Items[j].Shells) return true;
	}
	return false;
}

bool URoomLedger::Load(const FString& InSaveSlot)
{
	const URoomSaveGame* Saved = URoomSaveSubsystem::ReadSave(InSaveSlot);
	if (!Saved || Saved->Money < 0) return false;
	SaveSlot = InSaveSlot;
	Money = SavedMoney = Saved->Money;
	Purchases = SavedPurchases = URoomSaveSubsystem::ReadPurchases(*Saved);
	UnlockedMaps = SavedUnlockedMaps = Saved->UnlockedMaps;
	SelectedMap = SavedSelectedMap = Saved->SelectedMap;
	ClearedQuotas = SavedClearedQuotas = FMath::Max(0, Saved->ClearedRounds);
	QuotaGrowth = SavedQuotaGrowth = FMath::Max(0, Saved->QuotaGrowth);
	QuotaBanked = SavedQuotaBanked = FMath::Max(0, Saved->QuotaBanked);
	QuotaRoundsPlayed = SavedQuotaRoundsPlayed = FMath::Max(0, Saved->QuotaRoundsPlayed);
	Loadouts = SavedLoadouts = Saved->Loadouts;
	bCorpseLiftModules = bSavedCorpseLiftModules = Saved->bCorpseLiftModules;
	bMonsterDrops = bSavedMonsterDrops = Saved->bMonsterDrops;
	return true;
}

void URoomLedger::Commit()
{
	SavedMoney = Money;
	SavedPurchases = Purchases;
	SavedUnlockedMaps = UnlockedMaps;
	SavedSelectedMap = SelectedMap;
	SavedClearedQuotas = ClearedQuotas;
	SavedQuotaGrowth = QuotaGrowth;
	SavedQuotaBanked = QuotaBanked;
	SavedQuotaRoundsPlayed = QuotaRoundsPlayed;
	SavedLoadouts = Loadouts;
	bSavedCorpseLiftModules = bCorpseLiftModules;
	bSavedMonsterDrops = bMonsterDrops;
	if (SaveSlot.IsEmpty()) return;
	if (!URoomSaveSubsystem::WriteSave(SaveSlot, Money, Purchases, UnlockedMaps, SelectedMap, ClearedQuotas, Loadouts, bCorpseLiftModules, bMonsterDrops, QuotaBanked, QuotaRoundsPlayed, QuotaGrowth))
	{
		UE_LOG(LogDimhallow, Error, TEXT("[Money][Server] Could not save %s"), *SaveSlot);
		return;
	}
	UE_LOG(LogDimhallow, Log, TEXT("[Money][Server] Saved %s: money %d, %d kinds bought"), *SaveSlot, Money, Purchases.Num());
}

void URoomLedger::Revert()
{
	Money = SavedMoney;
	Purchases = SavedPurchases;
	UnlockedMaps = SavedUnlockedMaps;
	SelectedMap = SavedSelectedMap;
	ClearedQuotas = SavedClearedQuotas;
	QuotaGrowth = SavedQuotaGrowth;
	QuotaBanked = SavedQuotaBanked;
	QuotaRoundsPlayed = SavedQuotaRoundsPlayed;
	Loadouts = SavedLoadouts;
	bCorpseLiftModules = bSavedCorpseLiftModules;
	bMonsterDrops = bSavedMonsterDrops;
}

// ---------------------------------------------------------------------------------------------------------------
// URoomSaveSubsystem

void URoomSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// 타이틀에서 슬롯을 고르지 않고 바로 연 방(에디터 플레이 등)은 저장하지 않는 시작 금액 방입니다.
	Ledger = NewObject<URoomLedger>(this);
	Ledger->Reset(UShopSettings::Get()->StartingMoney, FString());
}

URoomSaveSubsystem* URoomSaveSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<URoomSaveSubsystem>() : nullptr;
}

FString URoomSaveSubsystem::MakeSlotName(int32 SlotIndex)
{
	return FString::Printf(TEXT("Room_%d"), SlotIndex + 1);
}

FRoomSlotInfo URoomSaveSubsystem::ReadSlotInfo(int32 SlotIndex)
{
	FRoomSlotInfo Info;
	const FString Slot = MakeSlotName(SlotIndex);
	if (SlotIndex < 0 || SlotIndex >= NumSlots || !UGameplayStatics::DoesSaveGameExist(Slot, 0)) return Info;
	const URoomSaveGame* Saved = ReadSave(Slot);
	if (!Saved || Saved->Money < 0) return Info;
	Info.bUsed = true;
	Info.Money = Saved->Money;
	Info.SavedAt = Saved->SavedAt;
	for (const FPurchasedItem& Entry : ReadPurchases(*Saved)) Info.ItemCount += Entry.Count;
	for (const FPlayerLoadout& Loadout : Saved->Loadouts) Info.ItemCount += Loadout.Items.Num();
	return Info;
}

void URoomSaveSubsystem::StartNewRoom(int32 SlotIndex)
{
	// 파일은 로비가 열릴 때 처음 씁니다. 방 만들기에 실패하면 원래 기록이 그대로 남습니다.
	Ledger->Reset(UShopSettings::Get()->StartingMoney, MakeSlotName(FMath::Clamp(SlotIndex, 0, NumSlots - 1)));
	UE_LOG(LogDimhallow, Log, TEXT("[Money] New room in %s with %d"), *Ledger->GetSaveSlot(), Ledger->Money);
}

bool URoomSaveSubsystem::ContinueRoom(int32 SlotIndex)
{
	if (SlotIndex < 0 || SlotIndex >= NumSlots || !Ledger->Load(MakeSlotName(SlotIndex)))
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Money] Could not continue room slot %d"), SlotIndex + 1);
		return false;
	}
	UE_LOG(LogDimhallow, Log, TEXT("[Money] Continuing %s: money %d, %d kinds bought"), *Ledger->GetSaveSlot(), Ledger->Money, Ledger->Purchases.Num());
	return true;
}

bool URoomSaveSubsystem::WriteSave(const FString& Slot, int32 Money, const TArray<FPurchasedItem>& Purchases,
	const TArray<FString>& UnlockedMaps, const FString& SelectedMap, int32 ClearedQuotas, const TArray<FPlayerLoadout>& Loadouts, bool bCorpseLiftModules, bool bMonsterDrops,
	int32 QuotaBanked, int32 QuotaRoundsPlayed, int32 QuotaGrowth)
{
	auto* Data = Cast<URoomSaveGame>(UGameplayStatics::CreateSaveGameObject(URoomSaveGame::StaticClass()));
	Data->Money = Money;
	Data->UnlockedMaps = UnlockedMaps;
	Data->SelectedMap = SelectedMap;
	Data->ClearedRounds = ClearedQuotas;
	Data->QuotaGrowth = QuotaGrowth;
	Data->Loadouts = Loadouts;
	Data->QuotaBanked = QuotaBanked;
	Data->QuotaRoundsPlayed = QuotaRoundsPlayed;
	Data->bCorpseLiftModules = bCorpseLiftModules;
	Data->bMonsterDrops = bMonsterDrops;
	Data->SavedAt = FDateTime::UtcNow();
	for (const FPurchasedItem& Entry : Purchases)
	{
		if (!Entry.ItemClass || Entry.Count <= 0) continue;
		Data->PurchaseClasses.Add(Entry.ItemClass->GetPathName());
		Data->PurchaseCounts.Add(Entry.Count);
	}
	// 엔진은 깨진 세이브를 읽다가 멈출 수 있어서, 데이터 앞에 표식·길이·CRC를 붙여 읽기 전에 검사합니다.
	TArray<uint8> Payload;
	if (!UGameplayStatics::SaveGameToMemory(Data, Payload)) return false;
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes);
	uint32 Magic = RoomSaveMagic;
	uint32 Length = Payload.Num();
	uint32 Crc = FCrc::MemCrc32(Payload.GetData(), Payload.Num());
	Writer << Magic << Length << Crc;
	Bytes.Append(Payload);
	return UGameplayStatics::SaveDataToSlot(Bytes, Slot, 0);
}

URoomSaveGame* URoomSaveSubsystem::ReadSave(const FString& Slot)
{
	TArray<uint8> Bytes;
	if (!UGameplayStatics::LoadDataFromSlot(Bytes, Slot, 0) || Bytes.Num() < RoomSaveHeaderSize) return nullptr;
	FMemoryReader Reader(Bytes);
	uint32 Magic = 0, Length = 0, Crc = 0;
	Reader << Magic << Length << Crc;
	if (Magic != RoomSaveMagic || Length != static_cast<uint32>(Bytes.Num() - RoomSaveHeaderSize)) return nullptr;
	const uint8* Payload = Bytes.GetData() + RoomSaveHeaderSize;
	if (FCrc::MemCrc32(Payload, Length) != Crc) return nullptr;
	const TArray<uint8> Data(Payload, Length);
	return Cast<URoomSaveGame>(UGameplayStatics::LoadGameFromMemory(Data));
}

TArray<FPurchasedItem> URoomSaveSubsystem::ReadPurchases(const URoomSaveGame& Save)
{
	TArray<FPurchasedItem> Result;
	if (Save.PurchaseClasses.Num() != Save.PurchaseCounts.Num()) return Result;
	for (int32 Index = 0; Index < Save.PurchaseClasses.Num(); ++Index)
	{
		UClass* ItemClass = FSoftClassPath(Save.PurchaseClasses[Index]).TryLoadClass<AItemBase>();
		const int32 Count = FMath::Min(Save.PurchaseCounts[Index], MaxSavedCount);
		if (!ItemClass || Count <= 0) continue;
		if (FPurchasedItem* Entry = Result.FindByPredicate([ItemClass](const FPurchasedItem& It) { return It.ItemClass == ItemClass; }))
			Entry->Count = FMath::Min(Entry->Count + Count, MaxSavedCount);
		else
			Result.Add({ ItemClass, Count });
	}
	return Result;
}

// ---------------------------------------------------------------------------------------------------------------
// ARoomBank

ARoomBank::ARoomBank()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(10.0f);
}

void ARoomBank::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// 돈과 구매 목록은 팀 공용이라 모두에게 보냅니다.
	DOREPLIFETIME(ARoomBank, Money);
	DOREPLIFETIME(ARoomBank, Purchases);
	DOREPLIFETIME(ARoomBank, UnlockedMaps);
	DOREPLIFETIME(ARoomBank, SelectedMap);
	DOREPLIFETIME(ARoomBank, bDebugMapMode);
	DOREPLIFETIME(ARoomBank, ClearedQuotas);
	DOREPLIFETIME(ARoomBank, QuotaGrowth);
	DOREPLIFETIME(ARoomBank, QuotaBanked);
	DOREPLIFETIME(ARoomBank, QuotaRoundsPlayed);
	DOREPLIFETIME(ARoomBank, bCorpseLiftModules);
	DOREPLIFETIME(ARoomBank, bMonsterDrops);
}

ARoomBank* ARoomBank::Find(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World) return nullptr;
	for (TActorIterator<ARoomBank> It(World); It; ++It)
		if (IsValid(*It) && !It->IsActorBeingDestroyed()) return *It;
	return nullptr;
}

ARoomBank* ARoomBank::Get(const UObject* WorldContext)
{
	if (ARoomBank* Existing = Find(WorldContext)) return Existing;
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_Client) return nullptr;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ARoomBank* Bank = World->SpawnActor<ARoomBank>(Params);
	if (Bank) Bank->PullFromLedger();
	return Bank;
}

URoomLedger* ARoomBank::GetLedger()
{
	if (!Ledger)
	{
		// 방장의 게임 인스턴스가 맵이 바뀌어도 방 기록을 들고 있습니다. 게임 인스턴스가 없는 테스트 월드는 저장하지 않는 기록을 씁니다.
		if (const URoomSaveSubsystem* Saves = URoomSaveSubsystem::Get(this)) Ledger = Saves->GetLedger();
		if (!Ledger)
		{
			Ledger = NewObject<URoomLedger>(this);
			Ledger->Reset(UShopSettings::Get()->StartingMoney, FString());
		}
	}
	return Ledger;
}

int32 ARoomBank::GetPurchaseCount(TSubclassOf<AItemBase> ItemClass) const
{
	for (const FPurchasedItem& Entry : Purchases)
		if (Entry.ItemClass == ItemClass) return Entry.Count;
	return 0;
}

bool ARoomBank::TrySpend(int32 Amount)
{
	if (!HasAuthority() || Amount < 0) return false;
	URoomLedger* Room = GetLedger();
	if (Room->Money < Amount) return false;
	Room->Money -= Amount;
	PullFromLedger();
	CommitIfSafe();
	return true;
}

void ARoomBank::AddMoney(int32 Amount)
{
	if (!HasAuthority() || Amount <= 0) return;
	URoomLedger* Room = GetLedger();
	// 아주 큰 금액이 더해져도 넘쳐서 음수가 되지 않게 합니다.
	Room->Money = static_cast<int32>(FMath::Min<int64>(static_cast<int64>(Room->Money) + Amount, MAX_int32));
	PullFromLedger();
	CommitIfSafe();
}

void ARoomBank::AddPurchase(TSubclassOf<AItemBase> ItemClass, int32 Count)
{
	if (!HasAuthority() || !ItemClass || Count <= 0) return;
	TArray<FPurchasedItem>& List = GetLedger()->Purchases;
	if (FPurchasedItem* Entry = List.FindByPredicate([ItemClass](const FPurchasedItem& It) { return It.ItemClass == ItemClass; }))
		Entry->Count += Count;
	else
		List.Add({ ItemClass, Count });
	PullFromLedger();
	CommitIfSafe();
}

bool ARoomBank::RemovePurchase(TSubclassOf<AItemBase> ItemClass, int32 Count)
{
	if (!HasAuthority() || !ItemClass || Count <= 0) return false;
	TArray<FPurchasedItem>& List = GetLedger()->Purchases;
	const int32 Index = List.IndexOfByPredicate([ItemClass](const FPurchasedItem& It) { return It.ItemClass == ItemClass; });
	if (Index == INDEX_NONE || List[Index].Count < Count) return false;
	List[Index].Count -= Count;
	if (List[Index].Count <= 0) List.RemoveAt(Index);
	PullFromLedger();
	CommitIfSafe();
	return true;
}

void ARoomBank::SetPurchases(const TMap<TSubclassOf<AItemBase>, int32>& Counts)
{
	if (!HasAuthority()) return;
	TArray<FPurchasedItem>& List = GetLedger()->Purchases;
	List.Reset();
	for (const TPair<TSubclassOf<AItemBase>, int32>& Pair : Counts)
		if (Pair.Key && Pair.Value > 0) List.Add({ Pair.Key, Pair.Value });
	PullFromLedger();
	CommitIfSafe();
}

FString ARoomBank::GetSelectedMap() const
{
	// 고른 맵이 목록에서 빠졌거나 잠겨 있으면 첫 무료 맵으로 갑니다
	return IsMapUnlocked(SelectedMap) ? SelectedMap : GetDefault<UMultiplayerMapSettings>()->GetDefaultMapPackage();
}

bool ARoomBank::IsMapUnlocked(const FString& PackageName) const
{
	const FSelectableMapInfo* Info = GetDefault<UMultiplayerMapSettings>()->FindSelectable(PackageName);
	return Info && (Info->UnlockPrice <= 0 || UnlockedMaps.Contains(PackageName));
}

bool ARoomBank::TryUnlockMap(const FString& PackageName)
{
	const FSelectableMapInfo* Info = GetDefault<UMultiplayerMapSettings>()->FindSelectable(PackageName);
	if (!HasAuthority() || !Info || IsMapUnlocked(PackageName)) return false;
	URoomLedger* Room = GetLedger();
	if (Room->Money < Info->UnlockPrice) return false;
	Room->Money -= Info->UnlockPrice;
	Room->UnlockedMaps.AddUnique(PackageName);
	PullFromLedger();
	CommitIfSafe();
	UE_LOG(LogDimhallow, Log, TEXT("[Money][Server] Unlocked map %s for %d"), *PackageName, Info->UnlockPrice);
	return true;
}

bool ARoomBank::TrySelectMap(const FString& PackageName)
{
	if (!HasAuthority() || !IsMapUnlocked(PackageName)) return false;
	GetLedger()->SelectedMap = PackageName;
	GetLedger()->bDebugMapMode = false;
	PullFromLedger();
	CommitIfSafe();
	UE_LOG(LogDimhallow, Log, TEXT("[Lobby][Server] Picked map %s"), *PackageName);
	return true;
}

void ARoomBank::SetCorpseLiftModules(bool bOn)
{
	if (!HasAuthority() || GetLedger()->bCorpseLiftModules == bOn) return;
	GetLedger()->bCorpseLiftModules = bOn;
	PullFromLedger();
	CommitIfSafe();
	UE_LOG(LogDimhallow, Log, TEXT("[Lobby][Server] Corpse lift modules %s"), bOn ? TEXT("on") : TEXT("off"));
}

bool ARoomBank::IsHaulingOn(const UObject* WorldContext)
{
	const ARoomBank* Room = Find(WorldContext);
	return !Room || Room->AreMonsterDropsOn();
}

void ARoomBank::SetMonsterDrops(bool bOn)
{
	if (!HasAuthority() || GetLedger()->bMonsterDrops == bOn) return;
	GetLedger()->bMonsterDrops = bOn;
	PullFromLedger();
	CommitIfSafe();
	UE_LOG(LogDimhallow, Log, TEXT("[Lobby][Server] Killed monsters pay by %s"), bOn ? TEXT("trophies") : TEXT("dragging bodies"));
}

int32 ARoomBank::GetQuota() const
{
	return FShopRules::GetQuota(QuotaGrowth);
}

EQuotaResult ARoomBank::FinishQuotaRound(int32 Total)
{
	if (!HasAuthority()) return EQuotaResult::Ongoing;
	URoomLedger* Room = GetLedger();
	const int32 Quota = FShopRules::GetQuota(Room->QuotaGrowth);
	const int32 Rounds = FMath::Max(1, UShopSettings::Get()->QuotaRounds);
	if (Total != INDEX_NONE) Room->QuotaBanked = FMath::Clamp(Total, Room->QuotaBanked, FMath::Max(Quota, Room->QuotaBanked));
	++Room->QuotaRoundsPlayed;
	UE_LOG(LogDimhallow, Log, TEXT("[Quota][Server] Round %d of %d %s: quota %d/%d"), Room->QuotaRoundsPlayed, Rounds,
		Total != INDEX_NONE ? TEXT("won") : TEXT("lost"), Room->QuotaBanked, Quota);
	// 일찍 다 채워도 주어진 판을 다 쓸 때까지 같은 할당량을 유지합니다. 남은 판은 마음껏 버는 시간입니다
	if (Room->QuotaRoundsPlayed < Rounds) { PullFromLedger(); return EQuotaResult::Ongoing; }
	if (Room->QuotaBanked >= Quota)
	{
		++Room->ClearedQuotas;
		Room->QuotaGrowth += FShopRules::RollQuotaIncrease();
		Room->QuotaBanked = Room->QuotaRoundsPlayed = 0;
		PullFromLedger();
		UE_LOG(LogDimhallow, Log, TEXT("[Quota][Server] Quota filled: %d filled, next %d"), ClearedQuotas, GetQuota());
		return EQuotaResult::Filled;
	}
	// 주어진 판 안에 할당량을 못 채우면 완전 패배입니다. 같은 슬롯에서 새 방처럼 처음부터 다시 시작합니다
	// 시체 판매기·전리품 드랍 같은 방 설정은 테스트하던 방식이 그대로 이어지도록 남깁니다
	const bool bKeepCorpseLifts = Room->bCorpseLiftModules;
	const bool bKeepMonsterDrops = Room->bMonsterDrops;
	Room->Reset(UShopSettings::Get()->StartingMoney, Room->GetSaveSlot());
	Room->bCorpseLiftModules = bKeepCorpseLifts;
	Room->bMonsterDrops = bKeepMonsterDrops;
	PullFromLedger();
	UE_LOG(LogDimhallow, Log, TEXT("[Quota][Server] Quota not filled in %d rounds: the room starts over"), Rounds);
	return EQuotaResult::Failed;
}

void ARoomBank::Commit()
{
	if (!HasAuthority()) return;
	GetLedger()->Commit();
}

void ARoomBank::Revert()
{
	if (!HasAuthority()) return;
	GetLedger()->Revert();
	PullFromLedger();
	UE_LOG(LogDimhallow, Log, TEXT("[Money][Server] Round left before its end: back to money %d, %d kinds bought"), Money, Purchases.Num());
}

void ARoomBank::PullFromLedger()
{
	if (!HasAuthority()) return;
	const URoomLedger* Room = GetLedger();
	Money = Room->Money;
	Purchases = Room->Purchases;
	UnlockedMaps = Room->UnlockedMaps;
	SelectedMap = Room->SelectedMap;
	bDebugMapMode = Room->bDebugMapMode;
	ClearedQuotas = Room->ClearedQuotas;
	QuotaGrowth = Room->QuotaGrowth;
	QuotaBanked = Room->QuotaBanked;
	QuotaRoundsPlayed = Room->QuotaRoundsPlayed;
	bCorpseLiftModules = Room->bCorpseLiftModules;
	bMonsterDrops = Room->bMonsterDrops;
	ForceNetUpdate();
	OnBankChanged.Broadcast();
}

void ARoomBank::CommitIfSafe()
{
	// 판이 진행 중이면 저장하지 않습니다. 판이 끝나 정산될 때 쓰고, 도중에 나가면 판 시작 전 기록으로 돌아갑니다.
	const ARoundState* Round = ARoundState::Find(GetWorld());
	if (Round && Round->Outcome == ERoundOutcome::Playing) return;
	Commit();
}

void ARoomBank::OnRep_Bank()
{
	OnBankChanged.Broadcast();
}

bool ARoomBank::IsDebugMapMode() const
{
#if UE_BUILD_SHIPPING
	return false;
#else
	return bDebugMapMode;
#endif
}

void ARoomBank::SetDebugMapMode(bool bOn)
{
#if !UE_BUILD_SHIPPING
	if (!HasAuthority()) return;
	// 맵 테스트용 임시 행선지입니다. 세이브에는 남기지 않고 방이 열려 있는 동안만 기억합니다
	GetLedger()->bDebugMapMode = bOn;
	PullFromLedger();
	UE_LOG(LogDimhallow, Log, TEXT("[Lobby][Server] Map debug mode %s"), bOn ? TEXT("on") : TEXT("off"));
#endif
}
