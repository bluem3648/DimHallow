#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Monster/ShotFearMonster.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeerExecutionTest, "Dimhallow.Monster.DeerExecution",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDeerExecutionTest::RunTest(const FString& Parameters)
{
	UClass* Class = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/Variant_Horror/Blueprints/BP_HorrorCharacter.BP_HorrorCharacter_C"));
	if (!TestNotNull(TEXT("Player class"), Class)) return false;
	const auto Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->SetGameInstance(NewObject<UGameInstance>(GEngine));
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->BeginPlay();

	// 던져진 플레이어가 떨어질 바닥
	AActor* Floor = World->SpawnActor<AActor>();
	UBoxComponent* Box = NewObject<UBoxComponent>(Floor);
	Floor->SetRootComponent(Box);
	Box->SetBoxExtent(FVector(2000, 2000, 10));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Box->SetCollisionResponseToAllChannels(ECR_Block);
	Box->RegisterComponent();
	Floor->SetActorLocation(FVector(0, 0, -10));

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Deer = World->SpawnActor<AShotFearMonster>(AShotFearMonster::StaticClass(), FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	auto* Player = World->SpawnActor<ADimhallowCharacter>(Class, FVector(120, 0, 96), FRotator(0, 180, 0), Spawn);
	auto* PC = World->SpawnActor<APlayerController>(); PC->Possess(Player);
	TestNotNull(TEXT("Deer has an execution"), Deer->ExecuteAnimation.Get());
	TestTrue(TEXT("Deer hangs the victim"), Deer->HangsVictim());

	Deer->AttackDirection = FVector::ForwardVector;
	Deer->StartExecution(Player);
	TestTrue(TEXT("Player is caught"), Player->IsBeingExecuted());
	TestFalse(TEXT("Hanging player's position is not sent by the server"), Player->IsReplicatingMovement());
	const float GroundZ = Player->GetActorLocation().Z;

	// 시간표의 한 순간으로 옮겨 놓고 그때의 위치를 계산합니다
	auto At = [&](float Time) { Deer->ExecuteStartTime = World->GetTimeSeconds() - Time; Deer->UpdateExecutionHold(); };
	const FVector HeadAt = Deer->GetMesh()->GetSocketLocation(Deer->HeadBone);
	At(Deer->GetShakeStartTime() + 0.1f);
	const FVector Hung = Player->GetActorLocation();
	TestTrue(TEXT("Player is lifted off the ground on the antlers"), Hung.Z > GroundZ + 50.0f);
	TestTrue(TEXT("Player's eyes stay clear of the deer's head"),
		FVector::Dist(Player->GetPawnViewLocation(), HeadAt) >= Deer->VictimEyeClearance - 1.0f);
	TestTrue(TEXT("Player stays clear of the deer's body"), FVector::Dist2D(Hung, Deer->GetActorLocation()) >= Deer->VictimBodyClearance - 1.0f);
	TestTrue(TEXT("Player hangs limp"), Deer->GetVictimHangAlpha() > 0.99f);
	TestFalse(TEXT("No black screen while hanging"), Deer->ShouldBlackOutVictim(Player->GetPawnViewLocation()));

	At(Deer->GetReleaseTime() + 0.01f);
	At(Deer->GetLandTime() + 0.05f);
	const FVector Landed = Player->GetActorLocation();
	const FVector Offset = Landed - Deer->GetActorLocation();
	TestTrue(TEXT("Player is flung to the deer's right"), FVector::DotProduct(Offset, Deer->GetActorRightVector()) > Deer->TossDistance * 0.8f);
	TestTrue(TEXT("Player lands on the floor"), FMath::Abs(Landed.Z - Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) < 10.0f);
	TestTrue(TEXT("Screen goes black on landing"), Deer->ShouldBlackOutVictim(Player->GetPawnViewLocation()));

	Deer->FinishExecution();
	TestFalse(TEXT("Player is let go"), Player->IsBeingExecuted());
	TestTrue(TEXT("Player's position is sent again"), Player->IsReplicatingMovement());
	TestTrue(TEXT("Execution downs the player"), Player->IsDowned());

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
