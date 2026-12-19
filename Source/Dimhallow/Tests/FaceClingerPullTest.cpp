#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Monster/FaceClingerMonster.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFaceClingerPullTest, "Dimhallow.Monster.FaceClingerPull",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFaceClingerPullTest::RunTest(const FString& Parameters)
{
	UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass)) return false;
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto MakePlayer = [&](const FVector& Where, const FRotator& Facing)
	{
		ADimhallowCharacter* Player = World->SpawnActor<ADimhallowCharacter>(CharacterClass, Where, Facing, Spawn);
		World->SpawnActor<APlayerController>()->Possess(Player);
		return Player;
	};
	// 피해자는 +X를 보고, 떼어 줄 동료는 2m 앞에서 피해자를 봅니다
	ADimhallowCharacter* Victim = MakePlayer(FVector(0, 0, 100), FRotator::ZeroRotator);
	ADimhallowCharacter* Helper = MakePlayer(FVector(200, 0, 100), FRotator(0, 180, 0));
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

	// 다 떼면 바로 사라지지 않고 떼어 준 사람 손에서 발버둥칩니다. 피해자는 그때부터 자유입니다
	Mask->StartPullOnServer(Helper);
	Mask->PullOffIntoHandsOnServer(Helper);
	TestTrue(TEXT("Pulled off into the helper's hands"), Mask->GetHolder() == Helper && !Mask->GetClingVictim());
	TestNull(TEXT("Victim is free once it's in the hands"), Victim->GetClingingMask());
	// 손에 들려 있는 동안은 주변 사람을 노리지 않습니다(바로 원래 얼굴로 다시 달려드는 버그 방지)
	Mask->NextLeapRollTime = -1.0f;
	Mask->LeapChance = 1.0f;
	Mask->UpdateState();
	TestTrue(TEXT("Doesn't leap at anyone while held"), Mask->GetHolder() == Helper && !Mask->GetClingVictim() && !Victim->GetClingingMask());
	Helper->UpdateMaskPull(0.1f);
	TestTrue(TEXT("Helper keeps hold of it while it struggles"), Helper->PulledMask.Get() == Mask && Helper->MaskPullAlpha >= 1.0f);
	// 발버둥이 끝나면 옆으로 뛰어내려 아무에게도 붙지 않거나
	Mask->bHoldEndsOnHolder = false;
	Mask->EndHoldOnServer();
	TestTrue(TEXT("Hopped off: on nobody, held by nobody"), !Mask->GetHolder() && !Mask->GetClingVictim() && !Helper->GetClingingMask());
	TestTrue(TEXT("Hopped off to the side"), FVector::Dist2D(FVector(Mask->HopTo), Helper->GetActorLocation()) > Mask->HopDistance * 0.5f);
	// 떼어 준 사람 얼굴로 옮겨 붙으면 더 빨리(ClingDownTimeOnPuller) 기절합니다
	Mask->LatchForTest(Victim);
	Mask->StartPullOnServer(Helper);
	Mask->PullOffIntoHandsOnServer(Helper);
	Mask->bHoldEndsOnHolder = true;
	Mask->EndHoldOnServer();
	TestTrue(TEXT("Jumped from the hands onto the helper's face"), Mask->GetClingVictim() == Helper && Helper->GetClingingMask() == Mask);
	TestEqual(TEXT("Jumping onto the helper downs them sooner"), Mask->CurrentClingDownTime, Mask->ClingDownTimeOnPuller);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
