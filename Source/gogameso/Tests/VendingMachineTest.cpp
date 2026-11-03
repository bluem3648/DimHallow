#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "gogamesoCharacter.h"
#include "gogamesoPlayerState.h"
#include "Inventory/InventoryComponent.h"
#include "Interaction/VendingMachineActor.h"
#include "Items/ItemBase.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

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
	// 시작 돈(PostInitializeComponents)과 안내 문구(ProcessEvent)는 플레이용으로 초기화된 월드에서만 동작합니다.
	World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AgogamesoCharacter* Character = World->SpawnActor<AgogamesoCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	APlayerController* PC = World->SpawnActor<APlayerController>();
	// 테스트 월드에는 게임 모드가 없어서 PlayerState를 직접 붙입니다.
	AgogamesoPlayerState* Wallet = World->SpawnActor<AgogamesoPlayerState>();
	PC->PlayerState = Wallet;
	PC->Possess(Character);
	TestEqual(TEXT("Starts with the starting money"), Wallet->GetMoney(), Wallet->StartingMoney);

	// 앞면(+X)이 캐릭터를 보도록 돌려 세웁니다.
	const FVector Eye = Character->GetPawnViewLocation();
	AVendingMachineActor* Shop = World->SpawnActor<AVendingMachineActor>(AVendingMachineActor::StaticClass(),
		Eye + FVector(140, 0, -120), FRotator(0, 180, 0), Spawn);
	Shop->ItemClass = FlareClass;
	Shop->Price = 40;
	TestFalse(TEXT("Prompt names the item"), Shop->Execute_GetInteractionText(Shop).IsEmpty());

	Wallet->Money = 30;
	TestFalse(TEXT("Not enough money rejected"), Character->ProcessInteractionRequest(Shop));
	TestEqual(TEXT("Rejected purchase keeps the money"), Wallet->GetMoney(), 30);
	TestTrue(TEXT("Rejected purchase gives nothing"), !Character->Inventory->Slots[0] && !Character->Inventory->Slots[1]);

	Wallet->Money = 100;
	TestTrue(TEXT("Affordable purchase accepted"), Character->ProcessInteractionRequest(Shop));
	TestEqual(TEXT("Price taken"), Wallet->GetMoney(), 60);
	AItemBase* Bought = Character->Inventory->Slots[0];
	TestTrue(TEXT("Bought item goes into the inventory"), IsValid(Bought) && Bought->IsA(FlareClass) && Bought->GetHolder() == Character);

	AItemBase* Filler = World->SpawnActor<AItemBase>(FlareClass, FVector(0, 3000, 0), FRotator::ZeroRotator, Spawn);
	Character->Inventory->Slots[1] = Filler;
	const int32 ItemsBefore = [World]() { int32 Count = 0; for (TActorIterator<AItemBase> It(World); It; ++It) ++Count; return Count; }();
	TestTrue(TEXT("Full inventory still buys"), Character->ProcessInteractionRequest(Shop));
	TestEqual(TEXT("Price taken again"), Wallet->GetMoney(), 20);
	AItemBase* Dropped = nullptr;
	for (TActorIterator<AItemBase> It(World); It; ++It)
		if (*It != Bought && *It != Filler) Dropped = *It;
	TestEqual(TEXT("One new item made"), [World]() { int32 Count = 0; for (TActorIterator<AItemBase> It(World); It; ++It) ++Count; return Count; }(), ItemsBefore + 1);
	TestTrue(TEXT("Item is left in front of the machine"), IsValid(Dropped) && !Dropped->GetHolder()
		&& FVector::Dist(Dropped->GetActorLocation(), Shop->GetActorTransform().TransformPosition(Shop->DispenseOffset)) < 1.0f);

	Shop->SetActorLocation(Eye + FVector(600, 0, -120));
	TestFalse(TEXT("Distant machine rejected"), Character->ProcessInteractionRequest(Shop));
	TestEqual(TEXT("Distant purchase keeps the money"), Wallet->GetMoney(), 20);

	// seamless 이동 때 새 PlayerState로 돈이 넘어가는지 확인합니다.
	AgogamesoPlayerState* NextWallet = World->SpawnActor<AgogamesoPlayerState>();
	Wallet->DispatchCopyProperties(NextWallet);
	TestEqual(TEXT("Money carried to the next player state"), NextWallet->GetMoney(), 20);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
