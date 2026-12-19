#if WITH_DEV_AUTOMATION_TESTS
#include "Items/BatteryItem.h"
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Inventory/InventoryComponent.h"
#include "Interaction/GeneratorActor.h"
#include "Interaction/InteractionTestActor.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGeneratorInteractionTest, "Dimhallow.Interaction.Generator",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGeneratorInteractionTest::RunTest(const FString& Parameters)
{
	UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	UClass* ItemClass = LoadClass<AInteractionTestActor>(nullptr, TEXT("/Game/Interaction/BP_InteractionTest.BP_InteractionTest_C"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass) || !TestNotNull(TEXT("Item class"), ItemClass)) return false;
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADimhallowCharacter* Character = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	APlayerController* PC = World->SpawnActor<APlayerController>();
	PC->Possess(Character);
	const FVector Eye = Character->GetPawnViewLocation();
	AGeneratorActor* Generator = World->SpawnActor<AGeneratorActor>(AGeneratorActor::StaticClass(), Eye + FVector(140, 0, 0), FRotator::ZeroRotator, Spawn);
	TestFalse(TEXT("Invalid target rejected"), Character->ProcessInteractionRequest(nullptr));
	// 배터리를 넣기 전에는 고칠 수 없습니다
	TestFalse(TEXT("No battery, no repair"), Character->ProcessInteractionRequest(Generator));
	UInventoryComponent* Inventory = Character->FindComponentByClass<UInventoryComponent>();
	AItemBase* Other = World->SpawnActor<AItemBase>(ItemClass, FVector(0, 0, -500), FRotator::ZeroRotator, Spawn);
	TestTrue(TEXT("Other item picked up"), Inventory->TryAddItem(Other) != INDEX_NONE);
	ABatteryItem* Battery = World->SpawnActor<ABatteryItem>(ABatteryItem::StaticClass(), FVector(0, 0, -600), FRotator::ZeroRotator, Spawn);
	TestTrue(TEXT("Battery picked up"), Inventory->TryAddItem(Battery) != INDEX_NONE);
	TestTrue(TEXT("Battery goes straight into both hands"), Inventory->GetEquippedItem() == Battery && Inventory->IsHoldingHeavyItem());
	TestTrue(TEXT("Battery holder moves and runs as usual"), Character->GetCarryMoveSpeed() < 0.0f);
	AItemBase* Third = World->SpawnActor<AItemBase>(ItemClass, FVector(0, 0, -700), FRotator::ZeroRotator, Spawn);
	TestEqual(TEXT("Nothing else picked up while holding the battery"), Inventory->TryAddItem(Third), (int32)INDEX_NONE);
	Third->Destroy();
	TestFalse(TEXT("Battery holder cannot repair"), Generator->CanRepair(Character));
	TestTrue(TEXT("Battery goes in"), Generator->InstallBattery(Character));
	TestTrue(TEXT("Generator has its battery"), Generator->HasBattery());
	TestFalse(TEXT("Battery left the hands"), Inventory->IsHoldingHeavyItem());
	Inventory->RemoveItem(Other);
	Other->Destroy();
	TestTrue(TEXT("Nearby generator accepted"), Character->ProcessInteractionRequest(Generator));
	// 수리를 시작하면 비어 있는 수리 자리로 붙습니다. 이후 검사는 원래 자리에서 다시 합니다.
	bool bOnSpot = false;
	for (int32 Index = 0; Index < Generator->GetRepairSpotCount(); ++Index)
		bOnSpot |= FVector::Dist2D(Character->GetActorLocation(), Generator->GetRepairSpotAt(Index).GetLocation()) < 5.0f;
	TestTrue(TEXT("Repair puts the player at a repair spot"), bOnSpot);
	Character->SetActorLocation(FVector(0, 0, 100));
	TestTrue(TEXT("Generator remains in world"), IsValid(Generator) && !Generator->IsActorBeingDestroyed());
	TestTrue(TEXT("Generator does not occupy inventory"), !Character->Inventory->Slots[0] && !Character->Inventory->Slots[1]);
	AInteractionTestActor* FillerA = World->SpawnActor<AInteractionTestActor>(ItemClass, FVector(0, 3000, 0), FRotator::ZeroRotator, Spawn);
	AInteractionTestActor* FillerB = World->SpawnActor<AInteractionTestActor>(ItemClass, FVector(0, 3200, 0), FRotator::ZeroRotator, Spawn);
	Character->Inventory->Slots[0] = FillerA;
	Character->Inventory->Slots[1] = FillerB;
	TestTrue(TEXT("Full inventory still permits generator"), Character->ProcessInteractionRequest(Generator));
	Character->SetActorLocation(FVector(0, 0, 100));
	Character->Inventory->Slots[0] = nullptr;
	Character->Inventory->Slots[1] = nullptr;
	PC->SetIgnoreLookInput(true);
	TestFalse(TEXT("Blocked input rejected"), Character->ProcessInteractionRequest(Generator));
	PC->ResetIgnoreLookInput();
	Generator->SetActorLocation(Eye + FVector(600, 0, 0));
	TestFalse(TEXT("Distant generator rejected"), Character->ProcessInteractionRequest(Generator));
	Generator->SetActorLocation(Eye + FVector(140, 0, 0));
	AActor* Wall = World->SpawnActor<AActor>();
	UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
	Wall->SetRootComponent(Box);
	Box->SetBoxExtent(FVector(10, 100, 100));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionResponseToAllChannels(ECR_Block);
	Box->RegisterComponent();
	// 발전기 받침틀 충돌이 앞으로 120cm 나와 있어서, 벽이 그 앞을 가리도록 발전기를 조금 뒤에 둡니다.
	Generator->SetActorLocation(Eye + FVector(230, 0, 0));
	Wall->SetActorLocation(Eye + FVector(60, 0, 0));
	TestFalse(TEXT("Generator through wall rejected"), Character->ProcessInteractionRequest(Generator));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Wall->Destroy();
	Generator->SetActorLocation(Eye + FVector(600, 0, 0));
	AInteractionTestActor* Item = World->SpawnActor<AInteractionTestActor>(ItemClass, Eye + FVector(100, 0, 0), FRotator::ZeroRotator, Spawn);
	// 렌더링/물리 틱을 실행하지 않는 테스트 월드에서도 동일하게 조회할 수 있는 충돌체입니다.
	// 여기서는 아이템 아트의 콜리전 대신 공통 서버 요청의 획득 분기와 데이터 변경을 검증합니다.
	UBoxComponent* PickupQuery = NewObject<UBoxComponent>(Item);
	PickupQuery->SetupAttachment(Item->GetRootComponent());
	PickupQuery->SetBoxExtent(FVector(10));
	PickupQuery->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	PickupQuery->SetCollisionResponseToAllChannels(ECR_Ignore);
	PickupQuery->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	PickupQuery->RegisterComponent();
	TestTrue(TEXT("Existing pickup still succeeds"), Character->ProcessInteractionRequest(Item));
	TestTrue(TEXT("Pickup stores the actor"), Character->Inventory->Slots[0] == Item);
	TestTrue(TEXT("Picked up actor is kept and held"), IsValid(Item) && Item->GetHolder() == Character);
	TestFalse(TEXT("Duplicate pickup rejected"), Character->ProcessInteractionRequest(Item));
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
