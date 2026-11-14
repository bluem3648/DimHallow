#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "gogamesoCharacter.h"
#include "Monster/FaceClingerMonster.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFaceClingerPullTest, "gogameso.Monster.FaceClingerPull",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFaceClingerPullTest::RunTest(const FString& Parameters)
{
	UClass* CharacterClass = LoadClass<AgogamesoCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass)) return false;
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto MakePlayer = [&](const FVector& Where, const FRotator& Facing)
	{
		AgogamesoCharacter* Player = World->SpawnActor<AgogamesoCharacter>(CharacterClass, Where, Facing, Spawn);
		World->SpawnActor<APlayerController>()->Possess(Player);
		return Player;
	};
	// 피해자는 +X를 보고, 떼어 줄 동료는 2m 앞에서 피해자를 봅니다
	AgogamesoCharacter* Victim = MakePlayer(FVector(0, 0, 100), FRotator::ZeroRotator);
	AgogamesoCharacter* Helper = MakePlayer(FVector(200, 0, 100), FRotator(0, 180, 0));
	AFaceClingerMonster* Mask = World->SpawnActor<AFaceClingerMonster>(AFaceClingerMonster::StaticClass(), FVector(500, 500, 100), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("Mask spawned"), Mask)) return false;
	Mask->LatchForTest(Victim);
	TestTrue(TEXT("Mask is on the victim"), Mask->GetClingVictim() == Victim && Victim->GetClingingMask() == Mask);
	TestTrue(TEXT("Victim can still walk slowly before the pull"), Victim->CanMoveInCurrentState());

	Mask->StartPullOnServer(Helper);
	TestTrue(TEXT("Helper is pulling"), Mask->GetPuller() == Helper);
	// 동료는 피해자 정면 PullStanceDistance 앞, 자기 높이에 섭니다
	const FVector Spot = Mask->GetPullSpot();
	TestTrue(TEXT("Stance spot is in front of the victim"), FVector::Dist2D(Spot, FVector(Mask->PullStanceDistance, 0, 0)) < 2.0f);
	TestTrue(TEXT("Stance spot keeps the helper's height"), FMath::IsNearlyEqual(Spot.Z, Helper->GetActorLocation().Z, 1.0f));
	TestEqual(TEXT("No yanking before the hands have a hold"), Mask->GetPullTug(), 0.0f);

	// 매 틱 동료를 찾아 고정합니다
	const float Before = FVector::Dist2D(Helper->GetActorLocation(), Spot);
	for (int32 Step = 0; Step < 10; ++Step) { Helper->UpdateMaskPull(0.1f); Victim->UpdateMaskPull(0.1f); }
	TestTrue(TEXT("Helper knows the mask it pulls"), Helper->PulledMask.Get() == Mask);
	TestTrue(TEXT("Helper can't walk while pulling"), !Helper->CanMoveInCurrentState());
	TestTrue(TEXT("Victim can't walk while being pulled"), !Victim->CanMoveInCurrentState());
	TestTrue(TEXT("Helper steps towards the stance spot"), FVector::Dist2D(Helper->GetActorLocation(), Spot) < Before - 100.0f);
	// 둘이 겹칠 만큼 가까이 서도 피해자가 밀려나지 않아야 손이 가면에 닿습니다
	TestTrue(TEXT("Helper reaches the close stance spot"), FVector::Dist2D(Helper->GetActorLocation(), Spot) < 2.0f);
	TestTrue(TEXT("Victim isn't pushed away by the helper"), FVector::Dist2D(Victim->GetActorLocation(), FVector(0, 0, 100)) < 2.0f);
	FVector A, B;
	TestTrue(TEXT("Grip points found on a worn mask"), Mask->GetGripPoints(A, B));
	TestTrue(TEXT("Grip points sit on either side of the mask"), FVector::Dist(A, B) > 15.0f && FVector::Dist(A, B) < 40.0f);

	// 손을 놓으면 둘 다 다시 움직입니다
	Mask->StopPullOnServer(Helper);
	Helper->UpdateMaskPull(0.1f);
	TestNull(TEXT("Letting go clears the pull"), Mask->GetPuller());
	TestTrue(TEXT("Helper walks again after letting go"), Helper->CanMoveInCurrentState());
	TestTrue(TEXT("Victim walks again after the helper lets go"), Victim->CanMoveInCurrentState());
	TestFalse(TEXT("Letting go early is not a rip"), Helper->bMaskPullRipped);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
