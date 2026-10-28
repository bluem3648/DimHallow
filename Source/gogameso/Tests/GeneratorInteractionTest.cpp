#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "gogamesoCharacter.h"
#include "Inventory/InventoryComponent.h"
#include "Interaction/GeneratorActor.h"
#include "Interaction/InteractionTestActor.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGeneratorInteractionTest, "gogameso.Interaction.Generator",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGeneratorInteractionTest::RunTest(const FString& Parameters)
{
	UClass* CharacterClass = LoadClass<AgogamesoCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	UClass* ItemClass = LoadClass<AInteractionTestActor>(nullptr, TEXT("/Game/Interaction/BP_InteractionTest.BP_InteractionTest_C"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass) || !TestNotNull(TEXT("Item class"), ItemClass)) return false;
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AgogamesoCharacter* Character = World->SpawnActor<AgogamesoCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	APlayerController* PC = World->SpawnActor<APlayerController>();
	PC->Possess(Character);
	const FVector Eye = Character->GetPawnViewLocation();
	AGeneratorActor* Generator = World->SpawnActor<AGeneratorActor>(AGeneratorActor::StaticClass(), Eye + FVector(140, 0, 0), FRotator::ZeroRotator, Spawn);
	TestFalse(TEXT("Invalid target rejected"), Character->ProcessInteractionRequest(nullptr));
	TestTrue(TEXT("Nearby generator accepted"), Character->ProcessInteractionRequest(Generator));
	TestTrue(TEXT("Generator remains in world"), IsValid(Generator) && !Generator->IsActorBeingDestroyed());
	TestTrue(TEXT("Generator does not occupy inventory"), !Character->Inventory->Slots[0] && !Character->Inventory->Slots[1]);
	AInteractionTestActor* FillerA = World->SpawnActor<AInteractionTestActor>(ItemClass, FVector(0, 3000, 0), FRotator::ZeroRotator, Spawn);
	AInteractionTestActor* FillerB = World->SpawnActor<AInteractionTestActor>(ItemClass, FVector(0, 3200, 0), FRotator::ZeroRotator, Spawn);
	Character->Inventory->Slots[0] = FillerA;
	Character->Inventory->Slots[1] = FillerB;
	TestTrue(TEXT("Full inventory still permits generator"), Character->ProcessInteractionRequest(Generator));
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
