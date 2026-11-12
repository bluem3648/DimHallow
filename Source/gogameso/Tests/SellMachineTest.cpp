#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "gogamesoCharacter.h"
#include "gogamesoPlayerState.h"
#include "Shop/PlayerWallet.h"
#include "Kismet/GameplayStatics.h"
#include "Inventory/InventoryComponent.h"
#include "Interaction/SellMachineActor.h"
#include "Items/ValuableItem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSellMachineTest, "gogameso.Interaction.SellMachine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSellMachineTest::RunTest(const FString& Parameters)
{
	UClass* CharacterClass = LoadClass<AgogamesoCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	UClass* FlareClass = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_Flare.BP_Item_Flare_C"));
	UClass* SkullClass = LoadClass<AValuableItem>(nullptr, TEXT("/Game/Items/BP_Item_Valuable_Skull.BP_Item_Valuable_Skull_C"));
	UClass* TotemClass = LoadClass<AValuableItem>(nullptr, TEXT("/Game/Items/BP_Item_Valuable_Totem.BP_Item_Valuable_Totem_C"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass) || !TestNotNull(TEXT("Flare class"), FlareClass)
		|| !TestNotNull(TEXT("Skull class"), SkullClass) || !TestNotNull(TEXT("Totem class"), TotemClass)) return false;
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	// 판매 대금 RPC와 안내 문구(ProcessEvent)는 플레이용으로 초기화된 월드에서만 동작합니다.
	World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AgogamesoCharacter* Character = World->SpawnActor<AgogamesoCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	APlayerController* PC = World->SpawnActor<APlayerController>();
	// 테스트 월드에는 게임 모드가 없어서 PlayerState를 직접 붙입니다.
	AgogamesoPlayerState* State = World->SpawnActor<AgogamesoPlayerState>();
	PC->PlayerState = State;
	PC->Possess(Character);
	UInventoryComponent* Inventory = Character->GetInventory();
	// 돈은 각자의 PC에 저장됩니다. 테스트 전용 슬롯의 지갑을 판매 대금을 받는 내 PC 지갑으로 씁니다.
	const FString TestId = TEXT("AutomationSellTest");
	UGameplayStatics::DeleteGameInSlot(UPlayerWallet::MakeSlotName(TestId), 0);
	UPlayerWallet* Wallet = NewObject<UPlayerWallet>();
	Wallet->Load(TestId, 500);
	UWalletSubsystem::TestWallet = Wallet;
	const int32 StartMoney = Wallet->GetMoney();

	// 앞면(+X)이 캐릭터를 보도록 돌려 세웁니다.
	const FVector Eye = Character->GetPawnViewLocation();
	ASellMachineActor* Shop = World->SpawnActor<ASellMachineActor>(ASellMachineActor::StaticClass(),
		Eye + FVector(140, 0, -120), FRotator(0, 180, 0), Spawn);

	TestFalse(TEXT("Empty hands get a hint"), Shop->Execute_GetInteractionText(Shop).IsEmpty());
	TestFalse(TEXT("Empty hands sell nothing"), Character->ProcessInteractionRequest(Shop));

	AItemBase* Flare = World->SpawnActor<AItemBase>(FlareClass, FVector(0, 3000, 0), FRotator::ZeroRotator, Spawn);
	AValuableItem* Skull = World->SpawnActor<AValuableItem>(SkullClass, FVector(0, 3200, 0), FRotator::ZeroRotator, Spawn);
	TestEqual(TEXT("Flare goes into the selected slot"), Inventory->TryAddItem(Flare), 0);
	TestEqual(TEXT("Skull goes into the other slot"), Inventory->TryAddItem(Skull), 1);
	TestFalse(TEXT("Item that is not a valuable is not bought"), Character->ProcessInteractionRequest(Shop));
	TestFalse(TEXT("Valuable not in hand is not bought"), !IsValid(Skull) || Skull->IsActorBeingDestroyed() || Inventory->GetSlotItem(1) != Skull);
	TestEqual(TEXT("Rejected sale keeps the money"), Wallet->GetMoney(), StartMoney);

	Inventory->RemoveItem(Flare);
	Flare->Destroy();
	AValuableItem* Totem = World->SpawnActor<AValuableItem>(TotemClass, FVector(0, 3400, 0), FRotator::ZeroRotator, Spawn);
	TestEqual(TEXT("Totem goes into the selected slot"), Inventory->TryAddItem(Totem), 0);
	TestTrue(TEXT("Totem is in hand"), Inventory->GetEquippedItem() == Totem);
	const FString Prompt = Shop->Execute_GetInteractionText(Shop).ToString();
	TestTrue(TEXT("Prompt shows the price the totem sells for"), Prompt.Contains(FText::AsNumber(Totem->GetPrice()).ToString()));

	const int32 TotemPrice = Totem->GetPrice();
	TestTrue(TEXT("Valuable in hand is bought"), Character->ProcessInteractionRequest(Shop));
	TestEqual(TEXT("Totem's price is paid"), Wallet->GetMoney(), StartMoney + TotemPrice);
	TestTrue(TEXT("Sold totem is gone"), !IsValid(Totem) || Totem->IsActorBeingDestroyed());
	TestNull(TEXT("Totem's slot is empty"), Inventory->GetSlotItem(0));
	TestTrue(TEXT("Skull in the other slot is kept"), Inventory->GetSlotItem(1) == Skull);

	UWalletSubsystem::TestWallet.Reset();
	UGameplayStatics::DeleteGameInSlot(UPlayerWallet::MakeSlotName(TestId), 0);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
