#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Inventory/InventoryComponent.h"
#include "Interaction/InteractionTestActor.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDisconnectInventoryTest, "Dimhallow.Inventory.DisconnectDrop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDisconnectInventoryTest::RunTest(const FString& Parameters)
{
	// 실제 프로젝트의 아이템 기본 메시와 캐릭터 클래스로 서버 배치/보관 로직을 검사합니다.
	UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr,
		TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	UClass* ItemClass = LoadClass<AInteractionTestActor>(nullptr,
		TEXT("/Game/Interaction/BP_InteractionTest.BP_InteractionTest_C"));
	if (!TestNotNull(TEXT("Character asset"), CharacterClass) || !TestNotNull(TEXT("Item asset"), ItemClass)) return false;
	const UWorld::InitializationValues InitValues = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
		ERHIFeatureLevel::Num, &InitValues);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	AActor* Floor = World->SpawnActor<AActor>();
	UBoxComponent* FloorBox = NewObject<UBoxComponent>(Floor);
	Floor->SetRootComponent(FloorBox);
	FloorBox->SetBoxExtent(FVector(500, 500, 10));
	FloorBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	FloorBox->SetCollisionResponseToAllChannels(ECR_Block);
	FloorBox->RegisterComponent();
	Floor->SetActorLocation(FVector(0, 0, -10));
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// 내려놓은 아이템이 바라보는 방향으로 놓이는지 보려고 캐릭터를 90도 돌려 세웁니다.
	ADimhallowCharacter* Character = World->SpawnActor<ADimhallowCharacter>(CharacterClass,
		FVector(0, 0, 100), FRotator(0, 90, 0), SpawnParams);
	if (!TestNotNull(TEXT("Character"), Character)) { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false; }
	// 주운 아이템은 같은 액터가 숨겨진 채 보관되고, 내려놓으면 그 액터가 다시 바닥에 놓입니다.
	auto SpawnItem = [&]() { return World->SpawnActor<AInteractionTestActor>(ItemClass, FVector(0, 3000, 0), FRotator::ZeroRotator, SpawnParams); };
	auto CountItems = [World]() { int32 Count = 0; for (TActorIterator<AInteractionTestActor> It(World); It; ++It) ++Count; return Count; };
	auto CountLying = [World]() { int32 Count = 0; for (TActorIterator<AInteractionTestActor> It(World); It; ++It) if (!It->GetHolder()) ++Count; return Count; };
	AInteractionTestActor* First = SpawnItem();
	AInteractionTestActor* Second = SpawnItem();
	TestEqual(TEXT("First pickup uses slot 1"), Character->Inventory->TryAddItem(First), 0);
	TestEqual(TEXT("Second pickup uses slot 2"), Character->Inventory->TryAddItem(Second), 1);
	TestEqual(TEXT("Picked up items are held"), CountLying(), 0);
	TestTrue(TEXT("Both slots dropped on disconnect"), Character->DropInventoryOnDisconnect());
	TestTrue(TEXT("Both slots emptied"), !Character->Inventory->Slots[0] && !Character->Inventory->Slots[1]);
	TestTrue(TEXT("Equipment cleared"), !Character->Inventory->GetEquippedItem());
	TestEqual(TEXT("Same two actors back in the world"), CountLying(), 2);
	TestTrue(TEXT("Dropped near the character"), FVector::Dist2D(First->GetActorLocation(), Character->GetActorLocation()) < 100.0f);
	TestTrue(TEXT("Dropped item faces where the player looks"), FMath::IsNearlyEqual(First->GetActorRotation().Yaw, 90.0f, 1.0f));
	TestTrue(TEXT("Repeated callback is safe"), Character->DropInventoryOnDisconnect());
	TestEqual(TEXT("No actors created by dropping"), CountItems(), 2);

	// 바닥이 없으면 아이템을 계속 보관하고, 바닥이 생긴 뒤 재시도할 때 내려놓아야 합니다.
	// 이탈 중인 인벤토리는 잠기므로 슬롯을 직접 채웁니다.
	auto Give = [](ADimhallowCharacter* Holder, int32 Slot, AInteractionTestActor* Item)
		{ Holder->Inventory->Slots[Slot] = Item; Item->OnPickedUp(Holder); };
	ADimhallowCharacter* Pending = World->SpawnActor<ADimhallowCharacter>(CharacterClass,
		FVector(2000, 0, 100), FRotator::ZeroRotator, SpawnParams);
	AInteractionTestActor* Third = SpawnItem();
	Give(Pending, 0, Third);
	TestFalse(TEXT("No floor delays cleanup"), Pending->DropInventoryOnDisconnect());
	TestTrue(TEXT("Failed drop retains inventory"), Pending->Inventory->Slots[0] == Third && Third->GetHolder() == Pending);
	TestTrue(TEXT("Waiting character is hidden"), Pending->IsHidden());
	TestEqual(TEXT("Picking up again is blocked while leaving"), Pending->Inventory->TryAddItem(SpawnItem()), (int32)INDEX_NONE);
	Floor->SetActorLocation(FVector(2000, 0, -10));
	TestTrue(TEXT("Retry after floor appears succeeds"), Pending->Inventory->DropAllItems());
	TestTrue(TEXT("Retried item is back in the world"), !Third->GetHolder());

	AInteractionTestActor* Fourth = SpawnItem();
	Give(Pending, 1, Fourth);
	World->bIsTearingDown = true;
	TestTrue(TEXT("World teardown permits pawn destruction"), Pending->DropInventoryOnDisconnect());
	TestTrue(TEXT("World teardown places nothing"), Fourth->GetHolder() == Pending);
	World->bIsTearingDown = false;
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
