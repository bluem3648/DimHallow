#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Shop/RoomBank.h"
#include "DimhallowCharacter.h"
#include "Items/ItemBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "PhysicsEngine/PhysicsHandleComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/WorldSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FItemPhysicsTest, "Dimhallow.Inventory.ItemPhysics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// 물리가 언제 켜지고 꺼지는지만 봅니다. 실제로 떨어지고 차이는 모습은 PIE에서 확인합니다(테스트 월드에서는 물리 계산이 돌지 않습니다).
bool FItemPhysicsTest::RunTest(const FString& Parameters)
{
	UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	UClass* CoinClass = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_Valuable_Coin.BP_Item_Valuable_Coin_C"));
	UClass* TotemClass = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_Valuable_Totem.BP_Item_Valuable_Totem_C"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass) || !TestNotNull(TEXT("Coin class"), CoinClass)
		|| !TestNotNull(TEXT("Totem class"), TotemClass)) return false;
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(true);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->SetGameState(World->SpawnActor<AGameStateBase>());
	// 테스트 월드에는 게임 모드가 없어서, 액터의 BeginPlay를 직접 돌립니다
	World->GetWorldSettings()->NotifyBeginPlay();
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 맵에 놓인 아이템은 물리를 켠 채 잠들어 있다가, 건드리면 움직입니다
	AItemBase* Coin = World->SpawnActor<AItemBase>(CoinClass, FVector(-300, 0, 80), FRotator::ZeroRotator, Spawn);
	UStaticMeshComponent* CoinMesh = Coin->ItemMesh;
	TestTrue(TEXT("A placed item simulates physics"), CoinMesh->IsSimulatingPhysics());
	TestFalse(TEXT("A placed item starts asleep"), CoinMesh->RigidBodyIsAwake());
	TestEqual(TEXT("Items are physics bodies, so floor and wall checks for WorldStatic skip them"), CoinMesh->GetCollisionObjectType(), ECC_PhysicsBody);
	TestEqual(TEXT("Items stay in the pickup line of sight"), CoinMesh->GetCollisionResponseToChannel(ECC_Visibility), ECR_Block);
	TestEqual(TEXT("Items land on the ground"), CoinMesh->GetCollisionResponseToChannel(ECC_WorldStatic), ECR_Block);
	TestEqual(TEXT("Walkers only overlap items, never get stopped by them"), CoinMesh->GetCollisionResponseToChannel(ECC_Pawn), ECR_Overlap);

	// 버린 아이템은 깨어 있는 물리로 떨어져 자리 잡습니다
	AItemBase* Totem = World->SpawnActor<AItemBase>(TotemClass, FVector(0, 0, 500), FRotator::ZeroRotator, Spawn);
	Totem->OnDropped(FVector(0, 0, 60), FRotator::ZeroRotator);
	TestTrue(TEXT("A dropped item simulates physics"), Totem->ItemMesh->IsSimulatingPhysics());
	TestTrue(TEXT("A dropped item is awake so it falls into place"), Totem->ItemMesh->RigidBodyIsAwake());
	TestTrue(TEXT("A dropped item is where it was put"), Totem->GetActorLocation().Equals(FVector(0, 0, 60), 0.5));

	// 리프트가 실어 가는 동안은 물리를 멈췄다가, 놓아주면 다시 켭니다
	Totem->SetFloorPhysicsFrozen(true);
	TestFalse(TEXT("A carried item stops simulating"), Totem->ItemMesh->IsSimulatingPhysics());
	Totem->SetFloorPhysicsFrozen(false);
	TestTrue(TEXT("A released item simulates again"), Totem->ItemMesh->IsSimulatingPhysics());

	// 줍는 순간 물리를 끄고 손에 붙습니다. 다시 버리면 물리가 돌아옵니다
	ADimhallowCharacter* Walker = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(-200, 300, 100), FRotator::ZeroRotator, Spawn);
	Totem->OnPickedUp(Walker);
	TestFalse(TEXT("A held item doesn't simulate"), Totem->ItemMesh->IsSimulatingPhysics());
	TestTrue(TEXT("A held item is attached to its holder"), Totem->GetAttachParentActor() == Walker);
	Totem->OnDropped(FVector(100, 0, 40), FRotator::ZeroRotator);
	TestTrue(TEXT("A dropped-again item simulates"), Totem->ItemMesh->IsSimulatingPhysics());
	TestTrue(TEXT("A dropped-again item is free of its holder"), Totem->GetAttachParentActor() == nullptr);

	// 서 있는 사람은 아이템을 차지 않습니다
	Totem->OnFloorOverlap(Totem->ItemMesh, Walker, Walker->GetCapsuleComponent(), 0, false, FHitResult());
	TestTrue(TEXT("A standing walker doesn't kick"), Totem->ItemMesh->GetPhysicsLinearVelocity().IsNearlyZero(1.0));

	// 무게: 따로 정하지 않은 판매품은 크기로 어림하고, 정한 아이템은 그 값을 씁니다
	TestTrue(TEXT("A coin weighs little"), Coin->GetItemMassKg() <= 0.5f);
	TestTrue(TEXT("A totem weighs a few kilograms"), Totem->GetItemMassKg() > 2.0f && Totem->GetItemMassKg() < 6.0f);

	// 세게 부딪힐 때만 떨어지는 소리가 나고, 곧바로 겹쳐 나지 않습니다
	Totem->NextLandingTime = 0.0;
	Totem->OnFloorHit(Totem->ItemMesh, nullptr, nullptr, FVector(0, 0, 50.0f * Totem->GetItemMassKg()), FHitResult());
	TestEqual(TEXT("A soft touch lands silently"), Totem->NextLandingTime, 0.0);
	Totem->OnFloorHit(Totem->ItemMesh, nullptr, nullptr, FVector(0, 0, 400.0f * Totem->GetItemMassKg()), FHitResult());
	TestTrue(TEXT("A hard landing is heard"), Totem->NextLandingTime > World->GetTimeSeconds());

	// 맨손으로 손 닿는 곳의 아이템을 잡아 끕니다
	Walker->SetActorLocation(FVector(100, -120, 90));
	// 잡을 때처럼 아이템을 바라봅니다
	{
		FVector Eyes;
		FRotator View;
		Walker->GetActorEyesViewPoint(Eyes, View);
		Walker->SetActorRotation((Totem->ItemMesh->Bounds.Origin - Eyes).Rotation());
	}
	// 로비에서 시체 끌기를 고른 방에서는 우클릭으로 잡지 못합니다. 아이템 물리는 그대로입니다
	ARoomBank::Get(World)->SetMonsterDrops(false);
	Walker->ServerStartGrab_Implementation(Totem);
	TestTrue(TEXT("Rooms that drag bodies can't grab items"), Walker->GrabbedItem == nullptr && Totem->GetGrabbedBy() == nullptr);
	TestTrue(TEXT("Items keep their physics there"), Totem->ItemMesh->IsSimulatingPhysics());
	ARoomBank::Get(World)->SetMonsterDrops(true);
	Walker->ServerStartGrab_Implementation(Totem);
	TestTrue(TEXT("A bare hand grabs a floor item in reach"), Walker->GrabbedItem == Totem && Totem->GetGrabbedBy() == Walker);
	TestTrue(TEXT("The grab handle holds the item's body"), Walker->GrabHandle->GetGrabbedComponent() == Totem->ItemMesh);
	Walker->UpdateGrabOnServer();
	TestTrue(TEXT("Dragging keeps hold while the item follows"), Walker->GrabbedItem == Totem);
	Walker->ServerStopGrab_Implementation();
	TestTrue(TEXT("Letting go releases the item"), Walker->GrabbedItem == nullptr && Totem->GetGrabbedBy() == nullptr && !Walker->GrabHandle->GetGrabbedComponent());

	// 멀리 있거나 너무 무거우면 잡지 못합니다
	Walker->SetActorLocation(FVector(900, 900, 90));
	Walker->ServerStartGrab_Implementation(Totem);
	TestTrue(TEXT("An item out of reach can't be grabbed"), Walker->GrabbedItem == nullptr);
	Walker->SetActorLocation(FVector(100, -120, 90));
	Walker->GrabMaxMassKg = 1.0f;
	Walker->GrabDragMaxMassKg = 1.0f;
	Walker->ServerStartGrab_Implementation(Totem);
	TestTrue(TEXT("An item heavier than the hand can drag can't be grabbed"), Walker->GrabbedItem == nullptr);
	Walker->GrabDragMaxMassKg = 60.0f;

	// 들어 올리기엔 무거우면 손잡이 없이 바닥을 따라 끌고, 그동안 걸음이 느려집니다
	Walker->ServerStartGrab_Implementation(Totem);
	TestTrue(TEXT("A heavy item is dragged along the ground"), Walker->GrabbedItem == Totem && !Walker->GrabHandle->GetGrabbedComponent());
	TestTrue(TEXT("Dragging a heavy item slows the walk"), Walker->GetGrabDragMoveSpeed() > 0.0f && Walker->GetGrabDragMoveSpeed() <= Walker->GrabDragMoveSpeedLight);
	Walker->UpdateGrabOnServer(0.1f);
	TestTrue(TEXT("Dragging keeps hold of a heavy item close by"), Walker->GrabbedItem == Totem);
	Walker->SetActorLocation(FVector(900, -120, 90));
	Walker->UpdateGrabOnServer(0.3f);
	TestTrue(TEXT("A heavy item left far behind is not dropped at once"), Walker->GrabbedItem == Totem);
	Walker->UpdateGrabOnServer(0.3f);
	TestTrue(TEXT("A heavy item left behind slips out after a moment"), Walker->GrabbedItem == nullptr && Walker->GetGrabDragMoveSpeed() < 0.0f);
	Walker->SetActorLocation(FVector(100, -120, 90));
	Walker->GrabMaxMassKg = 15.0f;

	// 끌던 아이템을 누가 집어 가면 손에서 놓칩니다
	Walker->ServerStartGrab_Implementation(Totem);
	ADimhallowCharacter* Taker = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(200, 200, 100), FRotator::ZeroRotator, Spawn);
	Totem->OnPickedUp(Taker);
	Walker->UpdateGrabOnServer();
	TestTrue(TEXT("A dragged item picked up by someone else slips out of the hand"), Walker->GrabbedItem == nullptr && !Walker->GrabHandle->GetGrabbedComponent());

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
