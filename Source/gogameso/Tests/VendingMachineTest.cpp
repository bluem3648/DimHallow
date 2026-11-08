#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "gogamesoCharacter.h"
#include "gogamesoPlayerState.h"
#include "Inventory/InventoryComponent.h"
#include "Interaction/VendingMachineActor.h"
#include "Items/ItemBase.h"
#include "Shop/PlayerWallet.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVendingMachineTest, "gogameso.Interaction.VendingMachine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FVendingMachineTest::RunTest(const FString& Parameters)
{
	UClass* CharacterClass = LoadClass<AgogamesoCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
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
	AgogamesoCharacter* Character = World->SpawnActor<AgogamesoCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	APlayerController* PC = World->SpawnActor<APlayerController>();
	// 테스트 월드에는 게임 모드가 없어서 PlayerState를 직접 붙입니다.
	AgogamesoPlayerState* State = World->SpawnActor<AgogamesoPlayerState>();
	PC->PlayerState = State;
	PC->Possess(Character);

	// 돈은 각자의 PC에 저장됩니다. 테스트 전용 슬롯의 지갑을 내 PC 지갑으로 씁니다.
	const FString TestId = TEXT("AutomationVendingTest");
	UGameplayStatics::DeleteGameInSlot(UPlayerWallet::MakeSlotName(TestId), 0);
	UPlayerWallet* Wallet = NewObject<UPlayerWallet>();
	Wallet->Load(TestId, 30);
	UWalletSubsystem::TestWallet = Wallet;

	// 앞면(+X)이 캐릭터를 보도록 돌려 세웁니다.
	const FVector Eye = Character->GetPawnViewLocation();
	AVendingMachineActor* Shop = World->SpawnActor<AVendingMachineActor>(AVendingMachineActor::StaticClass(),
		Eye + FVector(140, 0, -120), FRotator(0, 180, 0), Spawn);
	Shop->ItemClass = FlareClass;
	Shop->Price = 40;
	TestTrue(TEXT("Prompt says the money is not enough"), Shop->Execute_GetInteractionText(Shop).ToString().Contains(TEXT("부족")));

	// 내 PC에서 돈을 확인하고 뺍니다. 모자라면 아무것도 바뀌지 않습니다.
	TestFalse(TEXT("Not enough money is not paid"), Shop->TryPayLocally());
	TestEqual(TEXT("Unpaid purchase keeps the money"), Wallet->GetMoney(), 30);

	Wallet->Add(70);
	TestTrue(TEXT("Affordable item is paid"), Shop->TryPayLocally());
	TestEqual(TEXT("Price taken from the own money"), Wallet->GetMoney(), 60);

	// 서버는 돈을 보지 않고 구매 목록에만 추가합니다. 인벤토리에는 넣지 않습니다.
	const int32 ItemsBefore = [World]() { int32 Count = 0; for (TActorIterator<AItemBase> It(World); It; ++It) ++Count; return Count; }();
	TestTrue(TEXT("Purchase recorded on the server"), Character->ProcessInteractionRequest(Shop));
	TestTrue(TEXT("Second purchase recorded"), Character->ProcessInteractionRequest(Shop));
	TestEqual(TEXT("Bought items counted by kind"), State->GetPurchaseCount(FlareClass), 2);
	TestEqual(TEXT("One entry per kind"), State->GetPurchases().Num(), 1);
	TestTrue(TEXT("Nothing goes into the inventory"), !Character->Inventory->Slots[0] && !Character->Inventory->Slots[1]);
	TestEqual(TEXT("No item is made"), [World]() { int32 Count = 0; for (TActorIterator<AItemBase> It(World); It; ++It) ++Count; return Count; }(), ItemsBefore);

	Shop->SetActorLocation(Eye + FVector(600, 0, -120));
	TestFalse(TEXT("Distant machine rejected"), Character->ProcessInteractionRequest(Shop));
	TestEqual(TEXT("Rejected purchase is not recorded"), State->GetPurchaseCount(FlareClass), 2);
	// 서버가 거절하면 내 PC에서 낸 돈을 돌려받습니다.
	Shop->RefundLocally();
	TestEqual(TEXT("Refund gives the price back"), Wallet->GetMoney(), 100);

	// 방이 유지되는 동안 seamless 이동 때 새 PlayerState로 구매 목록이 넘어갑니다.
	AgogamesoPlayerState* NextState = World->SpawnActor<AgogamesoPlayerState>();
	State->DispatchCopyProperties(NextState);
	TestEqual(TEXT("Bought items carried to the next player state"), NextState->GetPurchaseCount(FlareClass), 2);

	UWalletSubsystem::TestWallet.Reset();
	UGameplayStatics::DeleteGameInSlot(UPlayerWallet::MakeSlotName(TestId), 0);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
