#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "gogamesoCharacter.h"
#include "Inventory/InventoryComponent.h"
#include "Interaction/InteractionTestActor.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDisconnectInventoryTest, "gogameso.Inventory.DisconnectDrop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDisconnectInventoryTest::RunTest(const FString& Parameters)
{
	// 실제 프로젝트의 아이템 기본 메시와 캐릭터 클래스로 서버 배치/보관 로직을 검사합니다.
	UClass* CharacterClass = LoadClass<AgogamesoCharacter>(nullptr,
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
	AgogamesoCharacter* Character = World->SpawnActor<AgogamesoCharacter>(CharacterClass,
		FVector(0, 0, 100), FRotator::ZeroRotator, SpawnParams);
	if (!TestNotNull(TEXT("Character"), Character)) { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false; }
	Character->Inventory->Slots[0] = ItemClass;
	Character->Inventory->Slots[1] = ItemClass;
	TestTrue(TEXT("Both slots dropped on disconnect"), Character->DropInventoryOnDisconnect());
	TestTrue(TEXT("Both slots emptied"), !Character->Inventory->Slots[0] && !Character->Inventory->Slots[1]);
	TestTrue(TEXT("Equipment cleared"), !Character->Inventory->GetEquippedItemClass());
	auto CountItems = [World]() { int32 Count = 0; for (TActorIterator<AInteractionTestActor> It(World); It; ++It) ++Count; return Count; };
	TestEqual(TEXT("Exactly two world items"), CountItems(), 2);
	TestTrue(TEXT("Repeated callback is safe"), Character->DropInventoryOnDisconnect());
	TestEqual(TEXT("Repeated callback does not duplicate"), CountItems(), 2);

	// 바닥이 없으면 데이터를 유지하고, 바닥이 생긴 뒤 재시도할 때 한 번만 생성해야 합니다.
	AgogamesoCharacter* Pending = World->SpawnActor<AgogamesoCharacter>(CharacterClass,
		FVector(2000, 0, 100), FRotator::ZeroRotator, SpawnParams);
	Pending->Inventory->Slots[0] = ItemClass;
	TestFalse(TEXT("No floor delays cleanup"), Pending->DropInventoryOnDisconnect());
	TestTrue(TEXT("Failed drop retains inventory"), Pending->Inventory->Slots[0] == ItemClass);
	TestTrue(TEXT("Waiting character is hidden"), Pending->IsHidden());
	TestEqual(TEXT("Failure spawns nothing"), CountItems(), 2);
	Floor->SetActorLocation(FVector(2000, 0, -10));
	TestTrue(TEXT("Retry after floor appears succeeds"), Pending->Inventory->DropAllItems());
	TestEqual(TEXT("Retry spawns one item"), CountItems(), 3);

	Pending->Inventory->Slots[1] = ItemClass;
	World->bIsTearingDown = true;
	TestTrue(TEXT("World teardown permits pawn destruction"), Pending->DropInventoryOnDisconnect());
	TestEqual(TEXT("World teardown spawns nothing"), CountItems(), 3);
	World->bIsTearingDown = false;
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
