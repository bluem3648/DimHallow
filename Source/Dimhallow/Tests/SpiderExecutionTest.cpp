#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Monster/SoundSeekerMonster.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSpiderExecutionTest, "Dimhallow.Monster.SpiderExecution",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSpiderExecutionTest::RunTest(const FString& Parameters)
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

	// 잡혀 있는 동안 서 있을 바닥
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
	auto* Spider = World->SpawnActor<ASoundSeekerMonster>(ASoundSeekerMonster::StaticClass(), FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	auto* Player = World->SpawnActor<ADimhallowCharacter>(Class, FVector(160, 0, 96), FRotator(0, 180, 0), Spawn);
	auto* PC = World->SpawnActor<APlayerController>(); PC->Possess(Player);
	TestNotNull(TEXT("Spider has an execution"), Spider->ExecuteAnimation.Get());

	Spider->AttackDirection = FVector::ForwardVector;
	Spider->StartExecution(Player);
	TestTrue(TEXT("Player is caught"), Player->IsBeingExecuted());
	const float GroundZ = Player->GetActorLocation().Z;

	// 시간표의 한 순간으로 옮겨 놓고 그때의 위치와 화면 효과를 봅니다
	auto At = [&](float Time) { Spider->ExecuteStartTime = World->GetTimeSeconds() - Time; Spider->UpdateExecutionHold(); };

	At(0.0f);
	TestTrue(TEXT("Player starts where the grab caught them, in front"),
		FVector::DotProduct(Player->GetActorLocation() - Spider->GetActorLocation(), Spider->GetActorForwardVector()) > Spider->WrapHoldDistance);
	TestTrue(TEXT("No blood before a hand takes hold"), Spider->GetVictimHurtFlash() < KINDA_SMALL_NUMBER);

	At(Spider->WrapTimes[0] + Spider->WrapReachTime);
	TestTrue(TEXT("Blood flashes as the first hand takes hold"), Spider->GetVictimHurtFlash() > 0.3f);
	TestFalse(TEXT("No black screen while the hands take hold"), Spider->ShouldBlackOutVictim(Player->GetPawnViewLocation()));

	At(Spider->WrapPullTime.Y + 0.01f);
	const FVector Held = Player->GetActorLocation();
	TestTrue(TEXT("Player is pulled in against the body"),
		FMath::Abs(FVector::Dist2D(Held, Spider->GetActorLocation()) - Spider->WrapHoldDistance) < 5.0f);
	TestTrue(TEXT("Player is lifted a little off the ground"), FMath::Abs(Held.Z - (GroundZ + Spider->WrapLift)) < 2.0f);
	TestTrue(TEXT("Player still faces the spider"),
		FVector::DotProduct(Player->GetActorForwardVector(), (Spider->GetActorLocation() - Held).GetSafeNormal2D()) > 0.9f);

	At(Spider->FaceCoverStart);
	TestFalse(TEXT("Not dark yet as the hands come for the face"), Spider->ShouldBlackOutVictim(Player->GetPawnViewLocation()));
	At(Spider->GetFaceCoveredTime() + 0.01f);
	TestTrue(TEXT("Dark once the last hand covers the face"), Spider->ShouldBlackOutVictim(Player->GetPawnViewLocation()));
	TestTrue(TEXT("The face stays covered for a moment before letting go"), Spider->GetExecuteDuration() > Spider->GetFaceCoveredTime());

	Spider->FinishExecution();
	TestFalse(TEXT("Player is let go"), Player->IsBeingExecuted());
	TestTrue(TEXT("Execution downs the player"), Player->IsDowned());

	// 라운드가 끝나는 등으로 중간에 놓아주면 다치지 않습니다
	auto* Second = World->SpawnActor<ADimhallowCharacter>(Class, FVector(-160, 0, 96), FRotator::ZeroRotator, Spawn);
	auto* PC2 = World->SpawnActor<APlayerController>(); PC2->Possess(Second);
	Spider->FinishAttack();
	Spider->AttackDirection = -FVector::ForwardVector;
	Spider->StartExecution(Second);
	TestTrue(TEXT("Second player is caught"), Second->IsBeingExecuted());
	Spider->ReleaseExecution();
	TestFalse(TEXT("Released player is let go"), Second->IsBeingExecuted());
	TestFalse(TEXT("Released player is not downed"), Second->IsDowned());

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
