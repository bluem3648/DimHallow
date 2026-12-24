#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "DimhallowPlayerState.h"
#include "Shop/RoomBank.h"
#include "Shop/ShopRules.h"
#include "Shop/ShopSettings.h"
#include "Inventory/InventoryComponent.h"
#include "MapGen/StartLiftActor.h"
#include "Items/KeycardItem.h"
#include "Items/BatteryItem.h"
#include "Items/ValuableItem.h"
#include "Match/RoundState.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStartLiftSellTest, "Dimhallow.Interaction.StartLiftSell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Moves the world clock on and ticks the lift until a whole call (and one it starts on its own) is over */
static void RunLift(UWorld* World, AStartLiftActor* Lift)
{
	const int32 Steps = FMath::CeilToInt((Lift->GetCallTime() * 2.0f + 1.0f) / 0.05f);
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		World->TimeSeconds += 0.05;
		Lift->Tick(0.05f);
	}
}

bool FStartLiftSellTest::RunTest(const FString& Parameters)
{
	UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	UClass* FlareClass = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_Flare.BP_Item_Flare_C"));
	UClass* CoinClass = LoadClass<AValuableItem>(nullptr, TEXT("/Game/Items/BP_Item_Valuable_Coin.BP_Item_Valuable_Coin_C"));
	UClass* TotemClass = LoadClass<AValuableItem>(nullptr, TEXT("/Game/Items/BP_Item_Valuable_Totem.BP_Item_Valuable_Totem_C"));
	UStaticMesh* LiftMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/MapGen/Modules/Exit/Meshes/SM_Exit_LiftPlatform.SM_Exit_LiftPlatform"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass) || !TestNotNull(TEXT("Flare class"), FlareClass)
		|| !TestNotNull(TEXT("Coin class"), CoinClass) || !TestNotNull(TEXT("Totem class"), TotemClass)
		|| !TestNotNull(TEXT("Lift mesh"), LiftMesh)) return false;
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// 리프트 시각표는 서버 시각을 씁니다. 테스트 월드에는 게임 모드가 없어 게임 스테이트를 직접 둡니다.
	World->SetGameState(World->SpawnActor<AGameStateBase>());
	World->TimeSeconds = 10.0;

	ADimhallowCharacter* Character = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	APlayerController* PC = World->SpawnActor<APlayerController>();
	PC->PlayerState = World->SpawnActor<ADimhallowPlayerState>();
	PC->Possess(Character);
	UInventoryComponent* Inventory = Character->GetInventory();
	ARoomBank* Bank = ARoomBank::Get(World);
	if (!TestNotNull(TEXT("Room bank"), Bank)) return false;
	const int32 StartMoney = Bank->GetMoney();

	// 쉘터처럼 리프트를 내려간 자리에 두고, 시작 리프트가 그것을 찾아 맨 위로 올려 둔 상태(시작 연출이 끝난 뒤)로 만듭니다.
	AStaticMeshActor* Platform = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FVector(400, 0, -135), FRotator::ZeroRotator, Spawn);
	Platform->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Platform->GetStaticMeshComponent()->SetStaticMesh(LiftMesh);
	AStartLiftActor* Lift = World->SpawnActor<AStartLiftActor>(AStartLiftActor::StaticClass(), FVector(400, 0, 0), FRotator::ZeroRotator, Spawn);
	Lift->FindLift();
	Lift->RiseStartTime = 1.0;   // 시작 연출(RiseTime)은 월드 시각 10초 전에 끝났습니다
	Lift->UpdateLift();
	TestTrue(TEXT("Lift found its platform"), Lift->LiftActor == Platform);
	TestTrue(TEXT("The opened lift stands at the top"), FMath::IsNearlyEqual(Platform->GetActorLocation().Z, 0.0, 0.5));
	TestTrue(TEXT("The opened lift can be called"), Lift->IsReadyForCall(World->TimeSeconds));

	TestFalse(TEXT("Empty hands lay nothing down"), Lift->TryPlace(Character));
	TestFalse(TEXT("Button does nothing with an empty deck outside a round"), Lift->TryPressButton(Character));

	AItemBase* Flare = World->SpawnActor<AItemBase>(FlareClass, FVector(0, 3000, 0), FRotator::ZeroRotator, Spawn);
	AValuableItem* Coin = World->SpawnActor<AValuableItem>(CoinClass, FVector(0, 3200, 0), FRotator::ZeroRotator, Spawn);
	TestEqual(TEXT("Flare goes into the selected slot"), Inventory->TryAddItem(Flare), 0);
	TestEqual(TEXT("Coin goes into the other slot"), Inventory->TryAddItem(Coin), 1);

	// 판매품이 아닌 조명탄도 가격표의 값으로 팝니다.
	TestTrue(TEXT("Flare in hand is laid on the deck"), Lift->TryPlace(Character));
	TestNull(TEXT("Flare's slot is empty"), Inventory->GetSlotItem(0));
	TestNull(TEXT("Laid down item has no holder"), Flare->GetHolder());
	Inventory->ServerSelectSlot_Implementation(1);
	TestTrue(TEXT("Coin in hand is laid on the deck"), Lift->TryPlace(Character));
	const FVector FlarePlaced = Flare->GetActorLocation();
	TestTrue(TEXT("Laid down items lie on the deck"), FMath::Abs(FlarePlaced.X - 400.0) < 190.0 && FlarePlaced.Z > 0.0 && FlarePlaced.Z < 60.0);

	const int32 CoinPrice = FShopRules::GetSellPrice(Coin);
	const int32 FlarePrice = FShopRules::GetSellPrice(Flare);
	TestNotNull(TEXT("The sell price table is set and loads"), UShopSettings::Get()->SellPriceTable.LoadSynchronous());
	TestTrue(TEXT("A flare, not a valuable, has a sell price"), FlarePrice > 0);
	const int32 Takings = CoinPrice + FlarePrice;
	// 판 값은 이번 판 정산에 들어가므로, 판이 없으면 버튼이 듣지 않습니다.
	TestFalse(TEXT("Button does nothing outside a round"), Lift->TryPressButton(Character));

	ARoundState* Round = World->SpawnActor<ARoundState>();
	TestTrue(TEXT("Button sends the lift down during a round"), Lift->TryPressButton(Character));
	TestFalse(TEXT("The lift is away"), Lift->IsReadyForCall(World->TimeSeconds));
	TestFalse(TEXT("A second press does nothing while it is away"), Lift->TryPressButton(Character));
	// 내려가는 중에는 물건이 리프트와 같이 내려갑니다
	for (int32 Step = 0; Step < 10; ++Step) { World->TimeSeconds += 0.05; Lift->Tick(0.05f); }
	TestTrue(TEXT("The flare rides the lift down"), Flare->GetActorLocation().Z < FlarePlaced.Z - 10.0);
	TestTrue(TEXT("The flare stays on the deck on the way down"),
		FMath::IsNearlyEqual(Flare->GetActorLocation().Z - Platform->GetActorLocation().Z, FlarePlaced.Z, 1.0));
	RunLift(World, Lift);
	TestTrue(TEXT("The lift comes back up"), Lift->IsReadyForCall(World->TimeSeconds));

	TestTrue(TEXT("Sold coin is gone"), !IsValid(Coin) || Coin->IsActorBeingDestroyed());
	TestTrue(TEXT("Sold flare is gone"), !IsValid(Flare) || Flare->IsActorBeingDestroyed());
	TestEqual(TEXT("Both prices go to the round's takings"), Round->SoldValue, Takings);
	TestEqual(TEXT("The price fills the quota first"), Round->QuotaProgress, FMath::Min(Takings, Round->Quota));
	TestEqual(TEXT("The whole price goes into the room money at once"), Bank->GetMoney(), StartMoney + Takings);
	TestEqual(TEXT("The round records what it paid in"), Round->EarnedPaid, Takings);

	// 중요 아이템으로 지정한 것은 값이 매겨져 있어도 팔지 않고 도로 올려 보냅니다.
	Lift->ImportantItemClasses.Add(TotemClass);
	AValuableItem* Totem = World->SpawnActor<AValuableItem>(TotemClass, FVector(0, 3400, 0), FRotator::ZeroRotator, Spawn);
	TestEqual(TEXT("Totem goes into the empty slot"), Inventory->TryAddItem(Totem), 0);
	Inventory->ServerSelectSlot_Implementation(0);
	TestTrue(TEXT("Totem in hand is laid on the deck"), Lift->TryPlace(Character));
	TestTrue(TEXT("Button sends the lift down again"), Lift->TryPressButton(Character));
	RunLift(World, Lift);
	TestTrue(TEXT("Important item is not sold"), IsValid(Totem) && !Totem->IsActorBeingDestroyed());
	TestEqual(TEXT("Important item adds nothing to the takings"), Round->SoldValue, Takings);
	TestEqual(TEXT("The keycard is priced 0 so it's never sold"), FShopRules::GetSellPrice(GetDefault<AKeycardItem>()), 0);

	// 의뢰가 물건을 주문하면 리프트가 혼자 내려갔다가 싣고 올라옵니다(발전기 의뢰의 배터리)
	TestTrue(TEXT("The lift takes a delivery"), Lift->RequestDelivery(ABatteryItem::StaticClass(), 2));
	RunLift(World, Lift);
	int32 Batteries = 0;
	for (TActorIterator<ABatteryItem> It(World); It; ++It)
	{
		++Batteries;
		TestTrue(TEXT("The delivery lies on the deck at the top"), FVector::Dist2D(It->GetActorLocation(), Platform->GetActorLocation()) < 190.0
			&& It->GetActorLocation().Z > Platform->GetActorLocation().Z);
	}
	TestEqual(TEXT("Both batteries come up"), Batteries, 2);
	TestTrue(TEXT("The lift has nothing left to fetch"), Lift->PendingDeliveries.IsEmpty());
	TestFalse(TEXT("Standing clear of the lift is never touched"), Character->IsDead());

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
