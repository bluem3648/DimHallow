#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Inventory/InventoryComponent.h"
#include "Interaction/InteractionTestActor.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHolsterTest, "Dimhallow.Inventory.Holster",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHolsterTest::RunTest(const FString& Parameters)
{
	// 인벤토리가 가득 차 있어도 X(맨손)로 든 것을 넣을 수 있고, 숫자키·휠로 다시 꺼낼 수 있어야 합니다
	UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr,
		TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	UClass* ItemClass = LoadClass<AInteractionTestActor>(nullptr,
		TEXT("/Game/Interaction/BP_InteractionTest.BP_InteractionTest_C"));
	if (!TestNotNull(TEXT("Character asset"), CharacterClass) || !TestNotNull(TEXT("Item asset"), ItemClass)) return false;
	const UWorld::InitializationValues InitValues = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &InitValues);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADimhallowCharacter* Character = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, SpawnParams);
	if (!TestNotNull(TEXT("Character"), Character)) { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false; }
	// 슬롯 선택은 플레이어가 조종하는 캐릭터만 받습니다
	APlayerController* PC = World->SpawnActor<APlayerController>();
	PC->Possess(Character);
	UInventoryComponent* Inventory = Character->Inventory;
	for (int32 Slot = 0; Slot < Inventory->Slots.Num(); ++Slot)
	{
		AInteractionTestActor* Item = World->SpawnActor<AInteractionTestActor>(ItemClass, FVector(0, 3000, 0), FRotator::ZeroRotator, SpawnParams);
		TestEqual(TEXT("Fills the next slot"), Inventory->TryAddItem(Item), Slot);
	}
	Inventory->ServerSelectSlot_Implementation(1);
	TestNotNull(TEXT("Holding the second slot"), Inventory->GetEquippedItem());

	Inventory->ServerSelectSlot_Implementation(INDEX_NONE);
	TestNull(TEXT("Empty hands with a full inventory"), Inventory->GetEquippedItem());
	TestFalse(TEXT("No slot shows as selected"), Inventory->IsSlotSelected(1));
	TestTrue(TEXT("Every item is still carried"), Inventory->Slots.FindByPredicate([](const TObjectPtr<AItemBase>& Slot) { return !Slot; }) == nullptr);

	// 휠을 굴리면 앞으로는 첫 칸, 뒤로는 마지막 칸부터 다시 꺼냅니다
	Inventory->ServerCycleSlot_Implementation(1);
	TestTrue(TEXT("Wheel forward from empty hands picks slot 1"), Inventory->IsSlotSelected(0) && Inventory->GetEquippedItem());
	Inventory->ServerSelectSlot_Implementation(INDEX_NONE);
	Inventory->ServerCycleSlot_Implementation(-1);
	TestTrue(TEXT("Wheel back from empty hands picks the last slot"), Inventory->IsSlotSelected(Inventory->Slots.Num() - 1));
	Inventory->ServerSelectSlot_Implementation(2);
	TestTrue(TEXT("Number key brings an item back"), Inventory->IsSlotSelected(2) && Inventory->GetEquippedItem());

	// 숫자 키: 이미 든 칸을 한 번 더 누르면 넣고 맨손, 다시 누르면 또 듭니다. 다른 칸 키는 그 칸으로 바꿉니다
	Inventory->ServerToggleSlot_Implementation(0);
	TestTrue(TEXT("A number key picks its slot"), Inventory->IsSlotSelected(0) && Inventory->GetEquippedItem());
	Inventory->ServerToggleSlot_Implementation(0);
	TestNull(TEXT("Pressing the held slot's key again puts it away"), Inventory->GetEquippedItem());
	TestFalse(TEXT("Nothing is selected after putting it away"), Inventory->IsSlotSelected(0));
	Inventory->ServerToggleSlot_Implementation(0);
	TestTrue(TEXT("A third press takes it out again"), Inventory->IsSlotSelected(0) && Inventory->GetEquippedItem());
	Inventory->ServerToggleSlot_Implementation(3);
	TestTrue(TEXT("Another slot's key switches to it"), Inventory->IsSlotSelected(3) && Inventory->GetEquippedItem());
	AItemBase* Fourth = Inventory->Slots[3];
	Inventory->Slots[3] = nullptr;
	Inventory->ServerToggleSlot_Implementation(3);
	TestTrue(TEXT("An empty selected slot's key keeps it selected"), Inventory->SelectedSlotIndex == 3);
	Inventory->Slots[3] = Fourth;

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
