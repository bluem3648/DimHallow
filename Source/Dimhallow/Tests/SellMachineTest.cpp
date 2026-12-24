#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "DimhallowPlayerState.h"
#include "Shop/RoomBank.h"
#include "Kismet/GameplayStatics.h"
#include "Inventory/InventoryComponent.h"
#include "Interaction/SellMachineActor.h"
#include "Items/KeycardItem.h"
#include "Items/RelicItem.h"
#include "Items/ValuableItem.h"
#include "Match/RoundState.h"
#include "Shop/ShopRules.h"
#include "Shop/ShopSettings.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSellMachineTest, "Dimhallow.Interaction.SellMachine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Runs the machine until the plate is back up, so what rode it has been bought or brought back */
static void RunLift(ASellMachineActor* Shop)
{
	for (int32 Step = 0; Step < 400 && Shop->IsRunning(); ++Step) Shop->Tick(0.05f);
}

bool FSellMachineTest::RunTest(const FString& Parameters)
{
	UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	UClass* CoinClass = LoadClass<AValuableItem>(nullptr, TEXT("/Game/Items/BP_Item_Valuable_Coin.BP_Item_Valuable_Coin_C"));
	UClass* TotemClass = LoadClass<AValuableItem>(nullptr, TEXT("/Game/Items/BP_Item_Valuable_Totem.BP_Item_Valuable_Totem_C"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass) || !TestNotNull(TEXT("Coin class"), CoinClass) || !TestNotNull(TEXT("Totem class"), TotemClass)) return false;
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	// 판매 대금 RPC와 안내 문구(ProcessEvent)는 플레이용으로 초기화된 월드에서만 동작합니다.
	World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADimhallowCharacter* Character = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	APlayerController* PC = World->SpawnActor<APlayerController>();
	// 테스트 월드에는 게임 모드가 없어서 PlayerState를 직접 붙입니다.
	ADimhallowPlayerState* State = World->SpawnActor<ADimhallowPlayerState>();
	PC->PlayerState = State;
	PC->Possess(Character);
	UInventoryComponent* Inventory = Character->GetInventory();
	// 판매 대금은 방 돈으로 들어갑니다.
	ARoomBank* Bank = ARoomBank::Get(World);
	if (!TestNotNull(TEXT("Room bank"), Bank)) return false;
	const int32 StartMoney = Bank->GetMoney();

	// 겨누는 방향까지 흉내 내지 않고, 플레이어가 승강판과 버튼을 본 뒤의 처리를 바로 부릅니다.
	ASellMachineActor* Shop = World->SpawnActor<ASellMachineActor>(ASellMachineActor::StaticClass(),
		FVector(400, 0, 0), FRotator::ZeroRotator, Spawn);

	TestFalse(TEXT("Empty hands get a hint"), Shop->Execute_GetInteractionText(Shop).IsEmpty());
	TestFalse(TEXT("Empty hands lay nothing down"), Shop->TryPlace(Character));
	TestFalse(TEXT("Button does nothing with an empty plate outside a round"), Shop->TryPressButton(Character));

	AItemBase* Card = World->SpawnActor<AItemBase>(AKeycardItem::StaticClass(), FVector(0, 3000, 0), FRotator::ZeroRotator, Spawn);
	AValuableItem* Coin = World->SpawnActor<AValuableItem>(CoinClass, FVector(0, 3200, 0), FRotator::ZeroRotator, Spawn);
	TestEqual(TEXT("Card goes into the selected slot"), Inventory->TryAddItem(Card), 0);
	TestEqual(TEXT("Coin goes into the other slot"), Inventory->TryAddItem(Coin), 1);

	// 팔 수 없는 물건도 승강판에는 올라갑니다. 같이 내려갔다가 그대로 다시 올라옵니다.
	TestTrue(TEXT("Card in hand is laid on the plate"), Shop->TryPlace(Character));
	TestNull(TEXT("Card's slot is empty"), Inventory->GetSlotItem(0));
	TestNull(TEXT("Laid down item has no holder"), Card->GetHolder());
	Inventory->ServerSelectSlot_Implementation(1);
	TestTrue(TEXT("Coin in hand is laid on the plate"), Shop->TryPlace(Character));
	const FVector CardPlaced = Card->GetActorLocation();

	const int32 CoinPrice = FShopRules::GetSellPrice(Coin);
	// 판매 대금은 이번 판 정산에 들어가므로, 판이 없으면 버튼이 듣지 않습니다.
	TestFalse(TEXT("Button does nothing outside a round"), Shop->TryPressButton(Character));
	TestTrue(TEXT("Coin stays on the plate outside a round"), IsValid(Coin));

	ARoundState* Round = World->SpawnActor<ARoundState>();
	Round->Quota = 1000;
	TestTrue(TEXT("Button sends the plate down during a round"), Shop->TryPressButton(Character));
	TestTrue(TEXT("Plate is away"), Shop->IsRunning());
	TestFalse(TEXT("Nothing can be laid down while the plate is away"), Shop->TryPlace(Character));
	RunLift(Shop);
	TestFalse(TEXT("Plate comes back up"), Shop->IsRunning());

	TestTrue(TEXT("Sold coin is gone"), !IsValid(Coin) || Coin->IsActorBeingDestroyed());
	TestEqual(TEXT("Coin's price goes to the round's takings"), Round->SoldValue, CoinPrice);
	// 판 값은 전부 바로 방 돈에 들어가고, 할당량에도 같이 쌓입니다
	TestEqual(TEXT("The price counts towards the quota"), Round->QuotaProgress, CoinPrice);
	TestEqual(TEXT("The whole price goes into the room money"), Bank->GetMoney(), StartMoney + CoinPrice);
	TestTrue(TEXT("Card is not bought, it rides back up"), IsValid(Card) && !Card->IsActorBeingDestroyed());
	TestTrue(TEXT("Card is back where it was laid down"), FVector::Dist(Card->GetActorLocation(), CardPlaced) < 1.0f);

	// 중요 아이템으로 지정한 것은 값이 매겨져 있어도 사지 않고 도로 올려 보냅니다.
	Shop->ImportantItemClasses.Add(TotemClass);
	AValuableItem* Totem = World->SpawnActor<AValuableItem>(TotemClass, FVector(0, 3400, 0), FRotator::ZeroRotator, Spawn);
	TestEqual(TEXT("Totem goes into the empty slot"), Inventory->TryAddItem(Totem), 0);
	Inventory->ServerSelectSlot_Implementation(0);
	TestTrue(TEXT("Totem in hand is laid on the plate"), Shop->TryPlace(Character));
	TestTrue(TEXT("Button sends the plate down again"), Shop->TryPressButton(Character));
	RunLift(Shop);
	TestTrue(TEXT("Important item is not bought"), IsValid(Totem) && !Totem->IsActorBeingDestroyed());
	TestEqual(TEXT("Important item adds nothing to the takings"), Round->SoldValue, CoinPrice);

	// 통로는 위쪽 SafeDepth까지만 살아 돌아올 수 있습니다. 탔는지 빠졌는지가 아니라 깊이만 봅니다.
	const float HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	ADimhallowCharacter* Shallow = World->SpawnActor<ADimhallowCharacter>(CharacterClass,
		FVector(400.0f, 0.0f, -Shop->SafeDepth * 0.5f + HalfHeight), FRotator::ZeroRotator, Spawn);
	ADimhallowCharacter* Deep = World->SpawnActor<ADimhallowCharacter>(CharacterClass,
		FVector(400.0f, 0.0f, -Shop->SafeDepth - 150.0f + HalfHeight), FRotator::ZeroRotator, Spawn);
	for (ADimhallowCharacter* Who : {Shallow, Deep})
	{
		APlayerController* ShaftPC = World->SpawnActor<APlayerController>();
		ShaftPC->PlayerState = World->SpawnActor<ADimhallowPlayerState>();
		ShaftPC->Possess(Who);
	}
	TestFalse(TEXT("Both start alive"), Shallow->IsDead() || Deep->IsDead());

	TestTrue(TEXT("Button sends the plate down once more"), Shop->TryPressButton(Character));
	// 판이 안전한 깊이를 지나기 전에는 그 아래를 아무도 보지 않습니다.
	RunLift(Shop);
	TestTrue(TEXT("Past the safe depth nobody comes back"), Deep->IsDead());
	int32 Urns = 0;
	for (TActorIterator<ARelicItem> It(World); It; ++It) if (!It->IsActorBeingDestroyed()) ++Urns;
	TestEqual(TEXT("The urn of whoever died in the shaft comes back up unsold"), Urns, 1);
	TestFalse(TEXT("The top of the shaft is survivable"), Shallow->IsDead());
	TestFalse(TEXT("Standing clear of the opening is never touched"), Character->IsDead());

	// 클리어 정산: 판매 대금은 이미 들어갔고, 승리 보상만 더해집니다. 이 월드의 플레이어 컨트롤러 셋 중 탈출은 한 명입니다.
	Character->EscapeOnServer();
	FShopRules::SettleRound(World, ERoundOutcome::Victory);
	const UShopSettings* Settings = UShopSettings::Get();
	TestEqual(TEXT("Room gets the victory reward on top of the takings"), Bank->GetMoney(),
		StartMoney + Round->SoldValue + Settings->VictoryRewardBase + Settings->VictoryRewardPerEscaped);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
