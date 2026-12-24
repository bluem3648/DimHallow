#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Shop/ShopRules.h"
#include "Shop/ShopSettings.h"
#include "Shop/RoomBank.h"
#include "Kismet/GameplayStatics.h"
#include "DimhallowCharacter.h"
#include "DimhallowPlayerState.h"
#include "Inventory/InventoryComponent.h"
#include "Items/AmmoItem.h"
#include "Items/ItemBase.h"
#include "Items/RelicItem.h"
#include "Match/RoundState.h"
#include "Monster/HealthComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPurchaseCarryOverTest, "Dimhallow.Shop.PurchaseCarryOver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPurchaseCarryOverTest::RunTest(const FString& Parameters)
{
	UClass* Shotgun = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_Shotgun.BP_Item_Shotgun_C"));
	UClass* Flashlight = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_Flashlight.BP_Item_Flashlight_C"));
	UClass* MusicBox = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_MusicBox.BP_Item_MusicBox_C"));
	UClass* Medkit = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_Medkit.BP_Item_Medkit_C"));
	UClass* Ammo = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_Ammo.BP_Item_Ammo_C"));
	if (!TestNotNull(TEXT("Item classes"), Shotgun) || !Flashlight || !MusicBox || !Medkit || !Ammo) return false;

	// 기본 지급 설정: 팀 공용 세트는 없고, 사람마다 손전등 1개
	TestEqual(TEXT("No team starting set"), FShopRules::GetTeamStartingItems().Num(), 0);
	const FItemCounts PerPlayer = FShopRules::GetPlayerStartingItems();
	TestTrue(TEXT("Each player starts with one flashlight only"), PerPlayer.Num() == 1 && PerPlayer.FindRef(Flashlight) == 1);

	// 아래 규칙 검사는 기본 세트가 샷건·손전등·오르골 각 1개였을 때를 가정합니다
	FItemCounts Starting;
	Starting.Add(Shotgun, 1);
	Starting.Add(Flashlight, 1);
	Starting.Add(MusicBox, 1);
	const UShopSettings* Settings = UShopSettings::Get();
	TestEqual(TEXT("A new room starts with 500"), Settings->StartingMoney, 500);
	TestEqual(TEXT("Victory pays 100"), Settings->VictoryRewardBase, 100);
	TestEqual(TEXT("And 50 for each escaped player"), Settings->VictoryRewardPerEscaped, 50);

	// 전원 사망: 들고 있던 것과 관계없이 모두 잃습니다.
	{
		FRoundCarry A; A.bEscaped = false; A.Purchased.Add(Medkit, 2); A.Carried.Add(Medkit, 2);
		const TArray<FItemCounts> Next = FShopRules::ComputeNextPurchases(ERoundOutcome::Defeat, { A }, Starting);
		TestEqual(TEXT("Defeat loses every bought item"), Next[0].Num(), 0);
	}

	// 클리어: 탈출하지 못한 사람은 모두 잃고, 사용한 소모품은 돌아오지 않습니다.
	{
		FRoundCarry A; A.bEscaped = true; A.Purchased.Add(Medkit, 2); A.Carried.Add(Medkit, 1);
		FRoundCarry B; B.bEscaped = false; B.Purchased.Add(Medkit, 3); B.Carried.Add(Medkit, 3);
		const TArray<FItemCounts> Next = FShopRules::ComputeNextPurchases(ERoundOutcome::Victory, { A, B }, Starting);
		TestEqual(TEXT("Used medkit is not given back"), Next[0].FindRef(Medkit), 1);
		TestEqual(TEXT("Player who did not escape loses everything"), Next[1].Num(), 0);
	}

	// 샷건을 1개 더 사서 2개: 1개만 들고 나가면 구매분을 잃고, 2개 다 들고 나가야 1개가 남습니다.
	{
		FRoundCarry A; A.bEscaped = true; A.Purchased.Add(Shotgun, 1); A.Carried.Add(Shotgun, 1);
		TestEqual(TEXT("One of two shotguns out keeps none"),
			FShopRules::ComputeNextPurchases(ERoundOutcome::Victory, { A }, Starting)[0].FindRef(Shotgun), 0);
		A.Carried.Add(Shotgun, 2);
		TestEqual(TEXT("Both shotguns out keeps the bought one"),
			FShopRules::ComputeNextPurchases(ERoundOutcome::Victory, { A }, Starting)[0].FindRef(Shotgun), 1);
	}

	// 기본 아이템만 들고 나가면 구매 목록에 들어가지 않습니다.
	{
		FRoundCarry A; A.bEscaped = true; A.Carried.Add(Flashlight, 1); A.Carried.Add(MusicBox, 1);
		TestEqual(TEXT("Starting items are never kept as bought"),
			FShopRules::ComputeNextPurchases(ERoundOutcome::Victory, { A }, Starting)[0].Num(), 0);
	}

	// 팀 합산: A가 샷건을 사서 팀에 2개, A와 B가 1개씩 들고 탈출하면 산 A가 1개를 지킵니다.
	{
		FRoundCarry A; A.bEscaped = true; A.Purchased.Add(Shotgun, 1); A.Carried.Add(Shotgun, 1);
		FRoundCarry B; B.bEscaped = true; B.Carried.Add(Shotgun, 1);
		const TArray<FItemCounts> Next = FShopRules::ComputeNextPurchases(ERoundOutcome::Victory, { B, A }, Starting);
		TestEqual(TEXT("Non-buyer carries the team's shotgun"), Next[0].FindRef(Shotgun), 0);
		TestEqual(TEXT("Buyer keeps the bought shotgun"), Next[1].FindRef(Shotgun), 1);
	}

	// 실제 인벤토리에서 들고 있는 개수를 셉니다. 시작 예비탄을 넘는 예비탄은 총알 아이템으로 셉니다.
	UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass)) return false;
	const auto Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	// 상금을 보내는 RPC는 플레이용으로 초기화된 월드에서만 실행됩니다.
	World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Character = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	auto* Escaper = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(300, 0, 100), FRotator::ZeroRotator, Spawn);
	auto* PC = World->SpawnActor<APlayerController>();
	auto* State = World->SpawnActor<ADimhallowPlayerState>();
	PC->PlayerState = State; PC->Possess(Character); World->AddController(PC);
	auto* PC2 = World->SpawnActor<APlayerController>();
	auto* State2 = World->SpawnActor<ADimhallowPlayerState>();
	PC2->PlayerState = State2; PC2->Possess(Escaper); World->AddController(PC2);
	State->SetPlayerName(TEXT("Stayer")); State2->SetPlayerName(TEXT("Escaper"));
	UInventoryComponent* Inventory = Character->GetInventory();

	Inventory->TryAddItem(World->SpawnActor<AItemBase>(Medkit, FVector(0, 2000, 0), FRotator::ZeroRotator, Spawn));
	Inventory->TryAddItem(World->SpawnActor<AItemBase>(Shotgun, FVector(0, 2200, 0), FRotator::ZeroRotator, Spawn));
	const int32 ShellsPerAmmo = GetDefault<AAmmoItem>(Ammo)->GetShellCount();
	Inventory->AddReserveShells(ShellsPerAmmo * 3);
	FItemCounts Carried = FShopRules::CountCarriedItems(Character);
	TestEqual(TEXT("Medkit in a slot is counted"), Carried.FindRef(Medkit), 1);
	TestEqual(TEXT("Shotgun in a slot is counted"), Carried.FindRef(Shotgun), 1);
	TestEqual(TEXT("Extra spare shells count as shell items"), Carried.FindRef(Ammo), 3);
	Inventory->TakeReserveShells(Inventory->GetReserveShells());
	TestEqual(TEXT("Spare shells under the start count as none"), FShopRules::CountCarriedItems(Character).FindRef(Ammo), 0);

	// 총이 없으면 총알 상자는 한 칸에 합쳐집니다. 합쳐도 산 상자 수가 줄면 안 되고, 유골함은 다음 판으로 넘어가면 안 됩니다.
	UInventoryComponent* NoGun = Escaper->GetInventory();
	auto Give = [&](UClass* Class) { AItemBase* Item = World->SpawnActor<AItemBase>(Class, FVector(0, 2600, 0), FRotator::ZeroRotator, Spawn); NoGun->TryAddItem(Item); };
	Give(Ammo); Give(Ammo); Give(Ammo); Give(ARelicItem::StaticClass());
	const FItemCounts Stacked = FShopRules::CountCarriedItems(Escaper);
	TestEqual(TEXT("Stacked shell boxes are all counted"), Stacked.FindRef(Ammo), 3);
	TestEqual(TEXT("A dead friend's urn never carries over"), Stacked.FindRef(ARelicItem::StaticClass()), 0);
	for (int32 Index = 0; Index < NoGun->MaxSlots; ++Index)
		if (AItemBase* Item = NoGun->GetSlotItem(Index)) { NoGun->RemoveItem(Item); Item->Destroy(); }

	// 판 정산은 팀 공용 금고에서 합니다. 전원 사망이면 구매 아이템을 모두 잃고 돈은 그대로입니다.
	ARoomBank* Bank = ARoomBank::Get(World);
	if (!TestNotNull(TEXT("Room bank"), Bank)) return false;
	const int32 StartMoney = Bank->GetMoney();
	Bank->AddPurchase(Medkit, 3);
	FShopRules::SettleRound(World, ERoundOutcome::Defeat);
	TestEqual(TEXT("Defeat clears the team's bought items"), Bank->GetPurchases().Num(), 0);
	TestEqual(TEXT("Defeat pays nothing"), Bank->GetMoney(), StartMoney);

	// 클리어: 탈출한 사람이 들고 나온 것만 팀에 남습니다. 보상은 기본 100에 탈출한 사람마다 50입니다.
	Bank->AddPurchase(Medkit, 3);
	Escaper->GetInventory()->TryAddItem(World->SpawnActor<AItemBase>(Medkit, FVector(0, 2400, 0), FRotator::ZeroRotator, Spawn));
	Escaper->EscapeOnServer();
	FShopRules::SettleRound(World, ERoundOutcome::Victory);
	// 아이템은 사람마다 들고 다닙니다. 탈출한 사람은 들고 나온 것을 그대로 갖고, 못 나온 사람은 잃습니다
	URoomLedger* Ledger = Bank->GetLedger();
	const FPlayerLoadout* EscaperItems = Ledger->FindLoadout(FShopRules::GetPlayerKey(State2));
	const FPlayerLoadout* LeftItems = Ledger->FindLoadout(FShopRules::GetPlayerKey(State));
	TestTrue(TEXT("The escaped player keeps the medkit carried out"), EscaperItems && EscaperItems->Items.ContainsByPredicate(
		[&Medkit](const FSavedItem& Item) { return Item.ItemClass == Medkit->GetPathName(); }));
	TestTrue(TEXT("Items of a player who did not escape are lost"), LeftItems && LeftItems->Items.IsEmpty());
	TestEqual(TEXT("The team list of bought items is no longer used"), Bank->GetPurchases().Num(), 0);
	const int32 AfterVictory = StartMoney + Settings->VictoryRewardBase + Settings->VictoryRewardPerEscaped;
	TestEqual(TEXT("Room gets the base reward and one share for the escaped player"), Bank->GetMoney(), AfterVictory);

	TestEqual(TEXT("Won and lost rounds both use up the quota's rounds"), Bank->GetQuotaRoundsPlayed(), 2);
	Ledger->QuotaRoundsPlayed = 0;
	Ledger->QuotaBanked = 300;

	// 판 도중 포기: 전원 사망과 똑같이 정산합니다. 판 중에 쓰고 번 돈은 그대로, 들고 있던 아이템은 모두 잃습니다
	ARoundState* Round = World->SpawnActor<ARoundState>();
	TestTrue(TEXT("Room money is spent during the round"), Bank->TrySpend(100));
	Bank->AddMoney(40);
	FShopRules::SettleAbandonedRound(World);
	TestEqual(TEXT("Giving up keeps the money as it is, with no reward"), Bank->GetMoney(), AfterVictory - 60);
	EscaperItems = Ledger->FindLoadout(FShopRules::GetPlayerKey(State2));
	// 진 판은 모두 잃고 처음처럼 기본 아이템(손전등)만 다시 받습니다
	TestTrue(TEXT("Giving up loses the items carried and gives the starting items again"), EscaperItems
		&& EscaperItems->Items.Num() == FShopRules::GetStartingLoadout().Num()
		&& !EscaperItems->Items.ContainsByPredicate([&Medkit](const FSavedItem& Item) { return Item.ItemClass == Medkit->GetPathName(); }));
	TestTrue(TEXT("The starting items are a flashlight"), FShopRules::GetStartingLoadout().ContainsByPredicate(
		[](const FSavedItem& Item) { return Item.ItemClass.Contains(TEXT("Flashlight")); }));
	Round->Outcome = ERoundOutcome::Playing;
	Bank->AddMoney(60);

	// 포기가 할당량의 첫 판이었습니다. 진 판은 할당량에 쌓이지 않고, 3판 안에 못 채우면 방이 처음으로 돌아갑니다
	TestEqual(TEXT("Giving up uses up one of the quota's rounds"), Bank->GetQuotaRoundsPlayed(), 1);
	Bank->GetLedger()->UnlockedMaps.Add(TEXT("/Game/Test/SomeMap"));
	Round->QuotaProgress = 700;
	FShopRules::SettleRound(World, ERoundOutcome::Defeat);
	TestEqual(TEXT("A lost round uses up another"), Bank->GetQuotaRoundsPlayed(), 2);
	TestEqual(TEXT("What a lost round earned doesn't count towards the quota"), Bank->GetQuotaBanked(), 300);
	TestTrue(TEXT("Room is kept while rounds are left"), Bank->GetLedger()->UnlockedMaps.Num() > 0);
	FShopRules::SettleRound(World, ERoundOutcome::Defeat);
	TestEqual(TEXT("Running out of rounds starts the room over with the starting money"), Bank->GetMoney(), Settings->StartingMoney);
	TestEqual(TEXT("Started over room has no unlocked maps"), Bank->GetLedger()->UnlockedMaps.Num(), 0);
	TestEqual(TEXT("Started over room has all its rounds"), Bank->GetQuotaRoundsPlayed(), 0);
	TestEqual(TEXT("Started over room has nothing towards the quota"), Bank->GetQuotaBanked(), 0);
	Bank->AddMoney(AfterVictory - Settings->StartingMoney);
	Bank->Commit();

	// 이미 결과가 난 판은 다시 되돌리지 않습니다.
	Round->Outcome = ERoundOutcome::Victory;
	Bank->AddMoney(25);
	FShopRules::SettleAbandonedRound(World);
	TestEqual(TEXT("A decided round is not turned back"), Bank->GetMoney(), AfterVictory + 25);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
