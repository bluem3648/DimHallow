#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Shop/ShopRules.h"
#include "Shop/ShopSettings.h"
#include "Shop/PlayerWallet.h"
#include "Kismet/GameplayStatics.h"
#include "gogamesoCharacter.h"
#include "gogamesoPlayerState.h"
#include "Inventory/InventoryComponent.h"
#include "Items/AmmoItem.h"
#include "Items/ItemBase.h"
#include "Match/RoundState.h"
#include "Monster/HealthComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPurchaseCarryOverTest, "gogameso.Shop.PurchaseCarryOver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPurchaseCarryOverTest::RunTest(const FString& Parameters)
{
	UClass* Shotgun = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_Shotgun.BP_Item_Shotgun_C"));
	UClass* Flashlight = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_Flashlight.BP_Item_Flashlight_C"));
	UClass* MusicBox = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_MusicBox.BP_Item_MusicBox_C"));
	UClass* Medkit = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_Medkit.BP_Item_Medkit_C"));
	UClass* Ammo = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_Ammo.BP_Item_Ammo_C"));
	if (!TestNotNull(TEXT("Item classes"), Shotgun) || !Flashlight || !MusicBox || !Medkit || !Ammo) return false;

	// 기본 세트 설정: 샷건·손전등·오르골 각 1개 (지도는 아직 없음)
	const FItemCounts Starting = FShopRules::GetTeamStartingItems();
	TestEqual(TEXT("Team starts with one shotgun"), Starting.FindRef(Shotgun), 1);
	TestEqual(TEXT("Team starts with one flashlight"), Starting.FindRef(Flashlight), 1);
	TestEqual(TEXT("Team starts with one music box"), Starting.FindRef(MusicBox), 1);
	TestEqual(TEXT("Three kinds of starting items"), Starting.Num(), 3);
	TestEqual(TEXT("Starting money"), UShopSettings::Get()->StartingMoney, 1000);
	TestEqual(TEXT("Victory reward"), UShopSettings::Get()->VictoryReward, 1000);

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
	UClass* CharacterClass = LoadClass<AgogamesoCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass)) return false;
	const auto Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	// 상금을 보내는 RPC는 플레이용으로 초기화된 월드에서만 실행됩니다.
	World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Character = World->SpawnActor<AgogamesoCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	auto* Escaper = World->SpawnActor<AgogamesoCharacter>(CharacterClass, FVector(300, 0, 100), FRotator::ZeroRotator, Spawn);
	auto* PC = World->SpawnActor<APlayerController>();
	auto* State = World->SpawnActor<AgogamesoPlayerState>();
	PC->PlayerState = State; PC->Possess(Character); World->AddController(PC);
	auto* PC2 = World->SpawnActor<APlayerController>();
	auto* State2 = World->SpawnActor<AgogamesoPlayerState>();
	PC2->PlayerState = State2; PC2->Possess(Escaper); World->AddController(PC2);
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

	// 판 정산: 전원 사망이면 구매 목록이 비고, 클리어면 탈출한 사람만 남깁니다.
	State->AddPurchase(Medkit, 2);
	State2->AddPurchase(Medkit, 1);
	FShopRules::SettleRound(World, ERoundOutcome::Defeat);
	TestEqual(TEXT("Defeat clears the bought items"), State->GetPurchases().Num() + State2->GetPurchases().Num(), 0);

	State->AddPurchase(Medkit, 2);
	State2->AddPurchase(Medkit, 1);
	Escaper->GetInventory()->TryAddItem(World->SpawnActor<AItemBase>(Medkit, FVector(0, 2400, 0), FRotator::ZeroRotator, Spawn));
	Escaper->EscapeOnServer();
	// 상금은 각자의 PC 지갑으로 갑니다. 테스트 전용 지갑 하나로 받은 금액을 확인합니다.
	const FString TestId = TEXT("AutomationCarryOverTest");
	UGameplayStatics::DeleteGameInSlot(UPlayerWallet::MakeSlotName(TestId), 0);
	UPlayerWallet* Wallet = NewObject<UPlayerWallet>();
	Wallet->Load(TestId, 0);
	UWalletSubsystem::TestWallet = Wallet;
	FShopRules::SettleRound(World, ERoundOutcome::Victory);
	TestEqual(TEXT("Player left behind loses the bought items"), State->GetPurchases().Num(), 0);
	TestEqual(TEXT("Escaped player keeps the medkit carried out"), State2->GetPurchaseCount(Medkit), 1);
	TestEqual(TEXT("Only the escaped player gets the victory reward"), Wallet->GetMoney(), UShopSettings::Get()->VictoryReward);
	UWalletSubsystem::TestWallet.Reset();
	UGameplayStatics::DeleteGameInSlot(UPlayerWallet::MakeSlotName(TestId), 0);

	// 판 도중 로비 복귀: 그 순간 살아 있는 사람(탈출 포함)은 산 아이템을 지키고, 기절·사망한 사람은 잃습니다.
	ARoundState* Round = World->SpawnActor<ARoundState>();
	// 기절시키려면 체력 컴포넌트가 있는 실제 게임 캐릭터가 필요합니다.
	UClass* HorrorClass = LoadClass<AgogamesoCharacter>(nullptr, TEXT("/Game/Variant_Horror/Blueprints/BP_HorrorCharacter.BP_HorrorCharacter_C"));
	if (!TestNotNull(TEXT("Horror character class"), HorrorClass)) return false;
	auto* Victim = World->SpawnActor<AgogamesoCharacter>(HorrorClass, FVector(600, 0, 100), FRotator::ZeroRotator, Spawn);
	auto* PC3 = World->SpawnActor<APlayerController>();
	auto* State3 = World->SpawnActor<AgogamesoPlayerState>();
	PC3->PlayerState = State3; PC3->Possess(Victim); World->AddController(PC3);
	State3->AddPurchase(Medkit, 2);
	FShopRules::SettleAbandonedRound(World);
	TestEqual(TEXT("Alive player keeps the bought items when leaving mid-round"), State3->GetPurchaseCount(Medkit), 2);
	UHealthComponent* Health = Victim->FindComponentByClass<UHealthComponent>();
	if (!TestNotNull(TEXT("Health"), Health)) return false;
	Health->CurrentHealth = Health->MaxHealth;
	Health->OnOwnerTakeAnyDamage(Victim, Health->MaxHealth * 2.0f, nullptr, nullptr, nullptr);
	TestTrue(TEXT("Hit downs the player"), Victim->IsDowned());
	Round->Outcome = ERoundOutcome::Victory;
	FShopRules::SettleAbandonedRound(World);
	TestEqual(TEXT("A decided round is not settled again"), State3->GetPurchaseCount(Medkit), 2);
	Round->Outcome = ERoundOutcome::Playing;
	FShopRules::SettleAbandonedRound(World);
	TestEqual(TEXT("Downed player loses the bought items when leaving mid-round"), State3->GetPurchases().Num(), 0);
	TestEqual(TEXT("Escaped player keeps the bought items when leaving mid-round"), State2->GetPurchaseCount(Medkit), 1);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
