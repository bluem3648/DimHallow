#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Interaction/ShoppingCartActor.h"
#include "Shop/RoomBank.h"
#include "Inventory/InventoryComponent.h"
#include "Items/ItemBase.h"
#include "MapGen/StartLiftActor.h"
#include "Match/RoundState.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "PhysicsEngine/BodySetup.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/WorldSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShoppingCartTest, "Dimhallow.Interaction.ShoppingCart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// 카트를 잡고 놓는 규칙과 리프트가 카트를 싣고 다녀오는지만 봅니다. 실제로 굴러가는 모습은 PIE에서 확인합니다(테스트 월드에서는 물리 계산이 돌지 않습니다).
bool FShoppingCartTest::RunTest(const FString& Parameters)
{
	UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	UClass* CoinClass = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_Valuable_Coin.BP_Item_Valuable_Coin_C"));
	UClass* FlareClass = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_Flare.BP_Item_Flare_C"));
	UStaticMesh* LiftMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/MapGen/Modules/Exit/Meshes/SM_Exit_LiftPlatform.SM_Exit_LiftPlatform"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass) || !TestNotNull(TEXT("Coin class"), CoinClass)
		|| !TestNotNull(TEXT("Flare class"), FlareClass) || !TestNotNull(TEXT("Lift mesh"), LiftMesh)) return false;
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(true);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->SetGameState(World->SpawnActor<AGameStateBase>());
	// 테스트 월드에는 게임 모드가 없어서, 액터의 BeginPlay를 직접 돌립니다
	World->GetWorldSettings()->NotifyBeginPlay();
	World->TimeSeconds = 10.0;
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 놓인 카트는 물리를 켠 채 잠들어 있고, 사람은 통과하지 못합니다
	AShoppingCartActor* Cart = World->SpawnActor<AShoppingCartActor>(AShoppingCartActor::StaticClass(), FVector(0, 0, 0), FRotator::ZeroRotator, Spawn);
	UStaticMeshComponent* Body = Cart->GetCartMesh();
	if (!TestTrue(TEXT("The cart has its mesh"), Body->GetStaticMesh() != nullptr)) return false;
	TestTrue(TEXT("The cart has a hollow basket collision (several pieces)"), Body->GetBodySetup() && Body->GetBodySetup()->AggGeom.GetElementCount() >= 6);
	TestTrue(TEXT("A placed cart simulates physics"), Body->IsSimulatingPhysics());
	TestFalse(TEXT("A placed cart starts asleep"), Body->RigidBodyIsAwake());
	TestEqual(TEXT("People bump into the cart"), Body->GetCollisionResponseToChannel(ECC_Pawn), ECR_Block);
	TestEqual(TEXT("The cart is in the line of sight to aim at"), Body->GetCollisionResponseToChannel(ECC_Visibility), ECR_Block);
	TestTrue(TEXT("The cart never tips over"), Body->BodyInstance.bLockXRotation && Body->BodyInstance.bLockYRotation);
	TestTrue(TEXT("The cart weighs what it's set to"), FMath::IsNearlyEqual(Body->GetMass(), Cart->CartMassKg, 0.5f));

	// 맨손으로 손잡이를 잡으면 밀고, 걷는 빠르기가 줄어듭니다
	ADimhallowCharacter* Pusher = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(-150, 0, 90), FRotator::ZeroRotator, Spawn);
	const float WalkCap = Pusher->GetCharacterMovement()->GetMaxSpeed();
	Pusher->ServerStartPushCart_Implementation(Cart);
	TestTrue(TEXT("A bare hand takes the cart"), Pusher->GetPushingCart() == Cart && Cart->GetPushedBy() == Pusher);
	// 잡고 있는 동안은 좌클릭으로 주먹이 나가지 않습니다
	const uint8 Punches = Pusher->PunchCount;
	Pusher->ServerPunch_Implementation();
	TestEqual(TEXT("No punch while holding the cart"), Pusher->PunchCount, Punches);
	TestEqual(TEXT("Pushing caps the walk speed"), Pusher->GetCharacterMovement()->GetMaxSpeed(), FMath::Min(WalkCap, Cart->GetPushMoveSpeed()));
	TestTrue(TEXT("The cart's spot is in front of the pusher"), Cart->GetPushTarget(Pusher).Equals(FVector(-150.0f + Cart->PushHoldDistance, 0.0f, 0.0f), 1.0f));
	Pusher->UpdateCartPushOnServer(0.05f);
	TestTrue(TEXT("Pushing keeps hold while the cart can follow"), Pusher->GetPushingCart() == Cart);
	TestTrue(TEXT("The cart is driven towards its spot"), Body->GetPhysicsLinearVelocity().X < -1.0f);

	// 다른 사람은 이미 밀리는 카트를 잡지 못합니다
	ADimhallowCharacter* Other = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(-150, 120, 90), FRotator::ZeroRotator, Spawn);
	Other->ServerStartPushCart_Implementation(Cart);
	TestTrue(TEXT("A cart someone pushes can't be taken"), Other->GetPushingCart() == nullptr && Cart->GetPushedBy() == Pusher);

	Pusher->ServerStopGrab_Implementation();
	TestTrue(TEXT("Letting go frees the cart"), Pusher->GetPushingCart() == nullptr && Cart->GetPushedBy() == nullptr);
	TestEqual(TEXT("Letting go gives the walk speed back"), Pusher->GetCharacterMovement()->GetMaxSpeed(), WalkCap);

	// 멀리서는 잡지 못하고, 손에 무엇을 들면 놓칩니다
	Other->SetActorLocation(FVector(900, 900, 90));
	Other->ServerStartPushCart_Implementation(Cart);
	TestTrue(TEXT("A cart out of reach can't be taken"), Other->GetPushingCart() == nullptr);
	Pusher->ServerStartPushCart_Implementation(Cart);
	AItemBase* Flare = World->SpawnActor<AItemBase>(FlareClass, FVector(0, 3000, 0), FRotator::ZeroRotator, Spawn);
	TestEqual(TEXT("A flare goes into the selected slot"), Pusher->GetInventory()->TryAddItem(Flare), 0);
	Pusher->UpdateCartPushOnServer(0.05f);
	TestTrue(TEXT("Taking something in hand lets go of the cart"), Pusher->GetPushingCart() == nullptr && Cart->GetPushedBy() == nullptr);
	Pusher->ServerStartPushCart_Implementation(Cart);
	TestTrue(TEXT("A full hand puts its item away and takes the cart"), Pusher->GetPushingCart() == Cart && !Pusher->GetInventory()->GetEquippedItem()
		&& Pusher->GetInventory()->GetSlotItem(0) == Flare);
	Pusher->ServerStopGrab_Implementation();
	Pusher->GetInventory()->RemoveItem(Flare);
	Flare->Destroy();

	// 시선을 휙 돌려도 놓치지 않고, 카트가 벽에 걸려 멀어지면 놓칩니다
	Pusher->ServerStartPushCart_Implementation(Cart);
	TestTrue(TEXT("The emptied hand takes the cart again"), Pusher->GetPushingCart() == Cart);
	Pusher->SetActorRotation(FRotator(0.0f, 180.0f, 0.0f));
	Pusher->UpdateCartPushOnServer(0.05f);
	TestTrue(TEXT("Turning right around keeps hold of the cart"), Pusher->GetPushingCart() == Cart);
	Pusher->SetActorRotation(FRotator::ZeroRotator);
	Pusher->SetActorLocation(FVector(-300, -200, 90));
	Pusher->UpdateCartPushOnServer(0.05f);
	TestTrue(TEXT("A cart left far behind its spot slips out of the hand"), Pusher->GetPushingCart() == nullptr && Cart->GetPushedBy() == nullptr);

	// 리프트가 옮기는 동안은 물리를 멈추고 아무도 잡지 못합니다
	Pusher->SetActorLocation(FVector(-150, 0, 90));
	Pusher->ServerStartPushCart_Implementation(Cart);
	Cart->SetPhysicsFrozen(true);
	TestFalse(TEXT("A carried cart stops simulating"), Body->IsSimulatingPhysics());
	TestTrue(TEXT("Freezing the cart takes it out of the hand"), Cart->GetPushedBy() == nullptr);
	Pusher->UpdateCartPushOnServer(0.05f);
	TestTrue(TEXT("The pusher notices the cart was taken away"), Pusher->GetPushingCart() == nullptr);
	Pusher->ServerStartPushCart_Implementation(Cart);
	TestTrue(TEXT("A carried cart can't be taken"), Pusher->GetPushingCart() == nullptr);
	Cart->SetPhysicsFrozen(false);
	TestTrue(TEXT("A released cart simulates again"), Body->IsSimulatingPhysics());
	Cart->Destroy();

	// 판이 진행되는 맵의 시작 리프트는 옆에 카트를 한 대 세워 둡니다
	ARoundState* Round = World->SpawnActor<ARoundState>();
	AStaticMeshActor* Platform = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FVector(1400, 0, -135), FRotator::ZeroRotator, Spawn);
	Platform->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Platform->GetStaticMeshComponent()->SetStaticMesh(LiftMesh);
	AStartLiftActor* Lift = World->SpawnActor<AStartLiftActor>(AStartLiftActor::StaticClass(), FVector(1400, 0, 0), FRotator::ZeroRotator, Spawn);
	AShoppingCartActor* LiftCart = nullptr;
	// 로비에서 시체 끌기를 고른 방에서는 카트가 나오지 않습니다
	Lift->Destroy();
	for (TActorIterator<AShoppingCartActor> It(World); It; ++It) It->Destroy();
	ARoomBank::Get(World)->SetMonsterDrops(false);
	Lift = World->SpawnActor<AStartLiftActor>(AStartLiftActor::StaticClass(), FVector(1400, 0, 0), FRotator::ZeroRotator, Spawn);
	int32 CorpseModeCarts = 0;
	for (TActorIterator<AShoppingCartActor> It(World); It; ++It) if (!It->IsActorBeingDestroyed()) ++CorpseModeCarts;
	TestEqual(TEXT("No cart in a room that drags bodies"), CorpseModeCarts, 0);
	Lift->Destroy();
	ARoomBank::Get(World)->SetMonsterDrops(true);
	Lift = World->SpawnActor<AStartLiftActor>(AStartLiftActor::StaticClass(), FVector(1400, 0, 0), FRotator::ZeroRotator, Spawn);
	int32 Carts = 0;
	for (TActorIterator<AShoppingCartActor> It(World); It; ++It)
		if (!It->IsActorBeingDestroyed()) { LiftCart = *It; ++Carts; }
	TestEqual(TEXT("One cart stands beside the start lift"), Carts, 1);
	if (!TestNotNull(TEXT("The lift's cart"), LiftCart)) return false;
	TestTrue(TEXT("The cart stands where the lift puts it"), LiftCart->GetActorLocation().Equals(Lift->GetActorTransform().TransformPosition(Lift->CartOffset), 30.0f));

	// 카트째 리프트에 올리면 카트는 같이 다녀오고, 바구니 속 물건만 팝니다
	Lift->RiseStartTime = 1.0;
	Lift->UpdateLift();
	LiftCart->SetActorLocation(Platform->GetActorLocation() + FVector(0, 0, 2));
	AItemBase* Coin = World->SpawnActor<AItemBase>(CoinClass, Platform->GetActorLocation() + FVector(0, 0, 52), FRotator::ZeroRotator, Spawn);
	Pusher->SetActorLocation(Platform->GetActorLocation() + FVector(-150, 0, 90));
	Pusher->ServerStartPushCart_Implementation(LiftCart);
	TestTrue(TEXT("The cart on the lift is pushed"), Pusher->GetPushingCart() == LiftCart);
	TestTrue(TEXT("The lift goes down with a cart on it"), Lift->CallOnServer());
	TestTrue(TEXT("The lift carries the cart"), Lift->CartRiders.Contains(LiftCart));
	TestTrue(TEXT("The cart is let go and frozen for the ride"), LiftCart->GetPushedBy() == nullptr && !LiftCart->GetCartMesh()->IsSimulatingPhysics());
	const float CartStartZ = LiftCart->GetActorLocation().Z;
	for (int32 Step = 0; Step < 10; ++Step) { World->TimeSeconds += 0.05; Lift->Tick(0.05f); }
	TestTrue(TEXT("The cart rides the lift down"), LiftCart->GetActorLocation().Z < CartStartZ - 10.0f);
	TestTrue(TEXT("The cart stays on the deck on the way down"),
		FMath::IsNearlyEqual(LiftCart->GetActorLocation().Z - Platform->GetActorLocation().Z, 2.0f, 1.0f));
	const int32 Steps = FMath::CeilToInt((Lift->GetCallTime() + 1.0f) / 0.05f);
	for (int32 Step = 0; Step < Steps; ++Step) { World->TimeSeconds += 0.05; Lift->Tick(0.05f); }
	TestTrue(TEXT("The coin in the basket is sold"), !IsValid(Coin) || Coin->IsActorBeingDestroyed());
	TestTrue(TEXT("The coin's price goes to the round's takings"), Round->SoldValue > 0);
	TestTrue(TEXT("The cart itself is never sold"), IsValid(LiftCart) && !LiftCart->IsActorBeingDestroyed());
	TestTrue(TEXT("The cart comes back up"), FMath::IsNearlyEqual(LiftCart->GetActorLocation().Z, CartStartZ, 1.0f));
	TestTrue(TEXT("The cart rolls again at the top"), LiftCart->GetCartMesh()->IsSimulatingPhysics() && Lift->CartRiders.Num() == 0);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
