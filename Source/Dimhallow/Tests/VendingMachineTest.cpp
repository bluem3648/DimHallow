#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "DimhallowPlayerState.h"
#include "Inventory/InventoryComponent.h"
#include "Interaction/VendingMachineActor.h"
#include "Items/ItemBase.h"
#include "Shop/RoomBank.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVendingMachineTest, "Dimhallow.Interaction.VendingMachine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVendingMachineTest::RunTest(const FString& Parameters)
{
	UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	UClass* FlareClass = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_Flare.BP_Item_Flare_C"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass) || !TestNotNull(TEXT("Flare class"), FlareClass)) return false;
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	// 안내 문구(ProcessEvent)는 플레이용으로 초기화된 월드에서만 동작합니다.
	World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADimhallowCharacter* Character = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	APlayerController* PC = World->SpawnActor<APlayerController>();
	// 테스트 월드에는 게임 모드가 없어서 PlayerState를 직접 붙입니다.
	ADimhallowPlayerState* State = World->SpawnActor<ADimhallowPlayerState>();
	PC->PlayerState = State;
	PC->Possess(Character);

	// 돈은 방 전체가 함께 씁니다. 게임 인스턴스가 없는 테스트 월드의 금고는 저장하지 않는 시작 금액 방입니다.
	ARoomBank* Bank = ARoomBank::Get(World);
	if (!TestNotNull(TEXT("Room bank"), Bank)) return false;
	TestEqual(TEXT("A new room starts with the starting money"), Bank->GetMoney(), 500);
	TestTrue(TEXT("Room money can be spent"), Bank->TrySpend(Bank->GetMoney() - 30));
	TestFalse(TEXT("More than the room has cannot be spent"), Bank->TrySpend(31));

	// 앞면(+X)이 캐릭터를 보도록 돌려 세웁니다.
	const FVector Eye = Character->GetPawnViewLocation();
	AVendingMachineActor* Shop = World->SpawnActor<AVendingMachineActor>(AVendingMachineActor::StaticClass(),
		Eye + FVector(140, 0, -120), FRotator(0, 180, 0), Spawn);
	Shop->ItemClass = FlareClass;
	Shop->Price = 40;
	TestTrue(TEXT("Prompt says the money is not enough"), Shop->Execute_GetInteractionText(Shop).ToString().Contains(TEXT("부족")));

	// 모자라면 요청을 보내지 않고, 보내더라도 서버가 거절합니다. 돈은 그대로입니다.
	TestFalse(TEXT("Not enough money is not sent"), Shop->CanBuyLocally());
	TestFalse(TEXT("Server turns down a purchase the room cannot afford"), Character->ProcessInteractionRequest(Shop));
	TestEqual(TEXT("Turned down purchase keeps the money"), Bank->GetMoney(), 30);
	TestEqual(TEXT("Turned down purchase records nothing"), Bank->GetPurchaseCount(FlareClass), 0);

	Bank->AddMoney(70);
	TestTrue(TEXT("Affordable item is sent"), Shop->CanBuyLocally());

	// 서버가 방 돈에서 값을 빼고 팀 구매 목록에 추가합니다. 인벤토리에는 넣지 않습니다.
	const int32 ItemsBefore = [World]() { int32 Count = 0; for (TActorIterator<AItemBase> It(World); It; ++It) ++Count; return Count; }();
	TestTrue(TEXT("Purchase recorded on the server"), Character->ProcessInteractionRequest(Shop));
	TestEqual(TEXT("Price taken from the room money"), Bank->GetMoney(), 60);
	TestTrue(TEXT("Second purchase recorded"), Character->ProcessInteractionRequest(Shop));
	TestEqual(TEXT("Second price taken"), Bank->GetMoney(), 20);
	TestEqual(TEXT("Bought items counted by kind"), Bank->GetPurchaseCount(FlareClass), 2);
	TestEqual(TEXT("One entry per kind"), Bank->GetPurchases().Num(), 1);
	TestFalse(TEXT("Third one is more than is left"), Character->ProcessInteractionRequest(Shop));
	TestEqual(TEXT("Nothing taken for the third"), Bank->GetMoney(), 20);
	TestTrue(TEXT("Nothing goes into the inventory"), !Character->Inventory->Slots[0] && !Character->Inventory->Slots[1]);
	TestEqual(TEXT("No item is made"), [World]() { int32 Count = 0; for (TActorIterator<AItemBase> It(World); It; ++It) ++Count; return Count; }(), ItemsBefore);

	Bank->AddMoney(80);
	Shop->SetActorLocation(Eye + FVector(600, 0, -120));
	TestFalse(TEXT("Distant machine rejected"), Character->ProcessInteractionRequest(Shop));
	TestEqual(TEXT("Rejected purchase is not recorded"), Bank->GetPurchaseCount(FlareClass), 2);
	TestEqual(TEXT("Rejected purchase takes no money"), Bank->GetMoney(), 100);

	// 쉘터 자판기는 그 자리에서 건네고, 건넬 수 없으면 돈을 돌려줍니다.
	Shop->SetActorLocation(Eye + FVector(140, 0, -120));
	Shop->bDeliverNow = true;
	// 바닥이 없는 테스트 월드에서는 놓을 자리가 없을 수 있습니다. 건넸으면 값을 내고, 못 건넸으면 돈이 그대로입니다.
	const bool bHanded = Character->ProcessInteractionRequest(Shop);
	TestEqual(TEXT("Shelter purchase is paid only when the item was handed over"), Bank->GetMoney(), bHanded ? 60 : 100);
	TestEqual(TEXT("Shelter purchase is not added to the bought list"), Bank->GetPurchaseCount(FlareClass), 2);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
