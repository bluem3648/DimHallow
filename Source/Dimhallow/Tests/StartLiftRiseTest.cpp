#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "MapGen/StartLiftActor.h"
#include "Items/CrowbarItem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStartLiftRiseTest, "Dimhallow.Interaction.StartLiftRise",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// 시작 연출로 올라가는 동안 발판에 버린 물건은 발판에 붙어 같이 올라가고, 다 올라가면 다시 물리로 놓입니다.
// 리프트는 매 프레임 자리를 옮길 뿐이라, 붙잡지 않으면 올라오는 발판에 파묻혀 아래로 빠집니다(2026-12-19 PIE에서 쇠지렛대가 빠짐)
bool FStartLiftRiseTest::RunTest(const FString& Parameters)
{
	UClass* CrowbarClass = ACrowbarItem::StaticClass();
	UStaticMesh* LiftMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/MapGen/Modules/Exit/Meshes/SM_Exit_LiftPlatform.SM_Exit_LiftPlatform"));
	if (!TestNotNull(TEXT("Lift mesh"), LiftMesh)) return false;
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(true);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->SetGameState(World->SpawnActor<AGameStateBase>());
	World->TimeSeconds = 10.0;
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AStaticMeshActor* Platform = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FVector(400, 0, -135), FRotator::ZeroRotator, Spawn);
	Platform->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Platform->GetStaticMeshComponent()->SetStaticMesh(LiftMesh);
	AStartLiftActor* Lift = World->SpawnActor<AStartLiftActor>(AStartLiftActor::StaticClass(), FVector(400, 0, 0), FRotator::ZeroRotator, Spawn);
	Lift->FindLift();
	// 지금 막 올라가기 시작합니다
	Lift->RiseStartTime = World->TimeSeconds;
	auto Step = [World, Lift](float Seconds)
	{
		for (float Done = 0.0f; Done < Seconds; Done += 0.05f) { World->TimeSeconds += 0.05; Lift->Tick(0.05f); }
	};
	Step(1.5f);
	const float Rising = Platform->GetActorLocation().Z;
	TestTrue(TEXT("The lift is partway up"), Rising > -135.0f && Rising < -5.0f);

	// 올라가는 발판에 쇠지렛대를 버립니다
	AItemBase* Crowbar = World->SpawnActor<AItemBase>(CrowbarClass, FVector(0, 3000, 0), FRotator::ZeroRotator, Spawn);
	Crowbar->OnDropped(Platform->GetActorLocation() + FVector(60, 0, 8), FRotator::ZeroRotator);
	TestTrue(TEXT("A dropped item starts with physics"), Crowbar->GetItemMesh()->IsSimulatingPhysics());
	Step(0.1f);
	TestTrue(TEXT("The rising lift takes hold of what lands on its deck"), Lift->Riders.Contains(Crowbar));
	TestFalse(TEXT("Its physics is off while the lift carries it"), Crowbar->GetItemMesh()->IsSimulatingPhysics());
	const float Above = Crowbar->GetActorLocation().Z - Platform->GetActorLocation().Z;
	Step(2.0f);
	TestTrue(TEXT("The lift kept rising"), Platform->GetActorLocation().Z > Rising + 10.0f);
	TestTrue(TEXT("The item rises with the deck instead of sinking through it"),
		FMath::IsNearlyEqual(Crowbar->GetActorLocation().Z - Platform->GetActorLocation().Z, Above, 1.0f));

	// 다 올라가면 놓아줍니다
	Step(Lift->RiseTime);
	TestTrue(TEXT("The lift is up"), FMath::IsNearlyEqual(Platform->GetActorLocation().Z, 0.0f, 0.5f));
	TestTrue(TEXT("At the top the lift lets go"), Lift->Riders.Num() == 0 && Lift->bRiseCarryDone);
	TestTrue(TEXT("The item has physics again"), Crowbar->GetItemMesh()->IsSimulatingPhysics());
	TestTrue(TEXT("The item is still on the deck"), FMath::IsNearlyEqual(Crowbar->GetActorLocation().Z - Platform->GetActorLocation().Z, Above, 1.0f));

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStartLiftRailButtonTest, "Dimhallow.Interaction.StartLiftRailButton",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// 쉘터 리프트(SM_Shelter_StartLift)는 앞쪽도 난간이 둘러 있고 가운데만 뚫려 있으며, 버튼은 통로 옆 난간 위 상자에 밖을 보고 붙습니다.
// 그래서 팔 물건만 올려 두고 리프트 밖에서 버튼을 누를 수 있습니다(2026-12-19)
bool FStartLiftRailButtonTest::RunTest(const FString& Parameters)
{
	UStaticMesh* LiftMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/MapGen/Modules/Shelter/Meshes/SM_Shelter_StartLift.SM_Shelter_StartLift"));
	if (!TestNotNull(TEXT("Shelter lift mesh"), LiftMesh)) return false;
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(true);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* Platform = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FVector(400, 0, 0), FRotator::ZeroRotator, Spawn);
	Platform->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	// 갓 가져온 메시는 충돌 데이터를 늦게 만들 수 있어, 먼저 만들어 두고 몸을 다시 만듭니다
	if (UBodySetup* Body = LiftMesh->GetBodySetup()) Body->CreatePhysicsMeshes();
	Platform->GetStaticMeshComponent()->SetStaticMesh(LiftMesh);
	Platform->GetStaticMeshComponent()->RecreatePhysicsState();
	AStartLiftActor* Lift = World->SpawnActor<AStartLiftActor>(AStartLiftActor::StaticClass(), FVector(400, 0, 0), FRotator::ZeroRotator, Spawn);
	Lift->FindLift();
	TestTrue(TEXT("The start lift drives the shelter's lift mesh"), Lift->LiftActor == Platform);
	Lift->PlaceButtonPost();
	Lift->UpdateLift();

	// 리프트에는 버튼이 없고, 앞 난간 바깥 바닥에 선 기둥에 버튼이 붙습니다(2026-12-20). 통로는 막지 않습니다.
	// 바닥이 없는 이 월드에서는 기둥이 다 올라간 발판 높이에 섭니다
	const FVector Top = Platform->GetActorLocation() + FVector(0.0f, 0.0f, Lift->LiftTravel);
	const FVector Button = Lift->ButtonHit->GetComponentLocation() - Top;
	TestTrue(TEXT("The button stands in front of the front railing, outside the deck"), Button.X > 215.0f && Button.X < 320.0f);
	TestTrue(TEXT("The button is beside the walk-on gap, not in it"), FMath::Abs(Button.Y) > 65.0f && FMath::Abs(Button.Y) < 120.0f);
	TestTrue(TEXT("The button is at hand height"), Button.Z > 100.0f && Button.Z < 140.0f);
	TestTrue(TEXT("The button mesh shows"), Lift->LiftButton->IsVisible());
	TestTrue(TEXT("The button post shows"), Lift->ButtonPost->IsVisible() && Lift->ButtonPost->GetStaticMesh() != nullptr);
	TestTrue(TEXT("The post stands on the floor in front of the lift"),
		FMath::IsNearlyEqual(Lift->ButtonPost->GetComponentLocation().Z, Top.Z, 1.0f));

	// 리프트가 내려가 있어도(판매하러 내려간 동안) 버튼은 제자리에 있습니다
	const FVector ButtonBefore = Lift->ButtonHit->GetComponentLocation();
	Platform->SetActorLocation(Platform->GetActorLocation() - FVector(0.0f, 0.0f, 200.0f));
	Lift->UpdateLift();
	TestTrue(TEXT("The button stays put while the lift travels"), Lift->ButtonHit->GetComponentLocation().Equals(ButtonBefore, 0.1f));
	Platform->SetActorLocation(Platform->GetActorLocation() + FVector(0.0f, 0.0f, 200.0f));

	// 앞 난간은 가운데만 뚫려 있습니다: 가운데로는 걸어 들어가고, 양옆은 막힙니다.
	// 몸이 쓰는 단순 충돌(상자)을 보려고 사람 굵기의 공으로 쓸어 봅니다. 선 하나는 난간 살 사이로 빠집니다
	auto Blocked = [World, Platform](float Y)
	{
		const FVector From = Platform->GetActorLocation() + FVector(260.0f, Y, 50.0f);
		FHitResult Hit;
		return World->SweepSingleByChannel(Hit, From, From - FVector(120.0f, 0.0f, 0.0f), FQuat::Identity, ECC_Pawn,
			FCollisionShape::MakeSphere(20.0f)) && Hit.GetActor() == Platform;
	};
	TestFalse(TEXT("The middle of the front is open"), Blocked(0.0f));
	TestTrue(TEXT("The front railing blocks to the left of the gap"), Blocked(-130.0f));
	TestTrue(TEXT("The front railing blocks to the right of the gap"), Blocked(130.0f));

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
