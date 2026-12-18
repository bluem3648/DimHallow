#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Interaction/GeneratorActor.h"
#include "Interaction/InteractionTestActor.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Monster/SoundSourceComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGeneratorRepairTest, "Dimhallow.Generator.Repair",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGeneratorRepairTest::RunTest(const FString& Parameters)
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
	Generator->DebugInstallBattery();
	TestTrue(TEXT("Start repair"), Character->ProcessInteractionRequest(Generator));
	TestFalse(TEXT("Repairing player can't move"), Character->CanMoveInCurrentState());
	TestTrue(TEXT("Active repair emits light and noise"), Generator->RepairLight->IsVisible() && Generator->RepairNoise->IsPlaying());
	Generator->Tick(3.0f);
	// 한 명이 3초 고치면 수리 시간(RepairSeconds) 중 3초만큼 찹니다.
	TestTrue(TEXT("Progress increases"), FMath::IsNearlyEqual(Generator->RepairProgress, 3.0f / Generator->RepairSeconds, 0.0001f));
	Character->NextSkillCheckTime = -1;
	Character->TickRepairOnServer();
	TestTrue(TEXT("Scheduled check active"), Character->SkillCheck.bActive);
	auto Prepare = [&](float Phase)
	{
		++Character->SkillCheck.Id;
		Character->SkillCheck.bActive = true;
		Character->SkillCheck.StartTime = Character->GetRepairClock() - Phase * Character->SkillCheck.Duration;
		Character->SkillCheck.GoodStart = 0.55f;
	};
	Generator->SetProgress(0.5f);
	Prepare(0.60f);
	Character->ServerSubmitSkillCheck_Implementation(Character->SkillCheck.Id, Character->GetRepairClock());
	TestEqual(TEXT("Good success"), Character->SkillCheck.Result, 1);
	TestEqual(TEXT("Good keeps progress"), Generator->RepairProgress, 0.5f);
	Prepare(0.71f);
	const int32 BonusId = Character->SkillCheck.Id;
	Character->ServerSubmitSkillCheck_Implementation(BonusId, Character->GetRepairClock());
	TestEqual(TEXT("Great success"), Character->SkillCheck.Result, 2);
	TestTrue(TEXT("Great adds 5 percent"), FMath::IsNearlyEqual(Generator->RepairProgress, 0.55f));
	Character->ServerSubmitSkillCheck_Implementation(BonusId, Character->GetRepairClock());
	TestTrue(TEXT("Duplicate cannot award again"), FMath::IsNearlyEqual(Generator->RepairProgress, 0.55f));
	Prepare(0.1f);
	Character->ServerSubmitSkillCheck_Implementation(Character->SkillCheck.Id, Character->GetRepairClock());
	TestEqual(TEXT("Bad timing fails"), Character->SkillCheck.Result, 3);
	TestTrue(TEXT("Failure subtracts 8 percent"), FMath::IsNearlyEqual(Generator->RepairProgress, 0.47f, 0.0001f));
	Prepare(0.71f);
	Character->ServerSubmitSkillCheck_Implementation(Character->SkillCheck.Id - 1, Character->GetRepairClock());
	TestTrue(TEXT("Stale ID ignored"), Character->SkillCheck.bActive);
	Character->ServerSubmitSkillCheck_Implementation(Character->SkillCheck.Id, Character->GetRepairClock() + 100);
	TestEqual(TEXT("Forged future fails"), Character->SkillCheck.Result, 3);
	Prepare(1.5f);
	Character->TickRepairOnServer();
	TestEqual(TEXT("Missing input times out"), Character->SkillCheck.Result, 3);
	TestFalse(TEXT("Timed out check closed"), Character->SkillCheck.bActive);
	TestTrue(TEXT("E toggles repair off"), Character->ProcessInteractionRequest(Generator));
	TestNull(TEXT("Stopped repair pointer"), Character->GetRepairGenerator());
	TestTrue(TEXT("Player moves again after stopping"), Character->CanMoveInCurrentState());
	TestFalse(TEXT("Stopping last repairer turns effects off"), Generator->RepairLight->IsVisible() || Generator->RepairNoise->IsPlaying());
	Character->ProcessInteractionRequest(Generator);
	Character->SetActorLocation(FVector(2000, 0, 100));
	Generator->Tick(0.1f);
	TestNull(TEXT("Distance cancels"), Character->GetRepairGenerator());
	Character->SetActorLocation(FVector(0, 0, 100));
	Character->ProcessInteractionRequest(Generator);
	ADimhallowCharacter* Second = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 80, 100), FRotator::ZeroRotator, Spawn);
	APlayerController* SecondPC = World->SpawnActor<APlayerController>();
	SecondPC->Possess(Second);
	TestTrue(TEXT("Second player can repair"), Second->ProcessInteractionRequest(Generator));
	Generator->SetProgress(0);
	Generator->Tick(3.0f);
	TestTrue(TEXT("Two players repair twice as fast"), FMath::IsNearlyEqual(Generator->RepairProgress, 2.0f * 3.0f / Generator->RepairSeconds, 0.0001f));
	SecondPC->SetIgnoreLookInput(true);
	Generator->Tick(0);
	TestNull(TEXT("Menu/input block cancels"), Second->GetRepairGenerator());
	TestTrue(TEXT("Other repairer keeps effects active"), Generator->RepairLight->IsVisible() && Generator->RepairNoise->IsPlaying());
	SecondPC->ResetIgnoreLookInput();
	Second->ProcessInteractionRequest(Generator);
	Second->DropInventoryOnDisconnect();
	TestNull(TEXT("Disconnect cancels repair"), Second->GetRepairGenerator());
	Generator->SetProgress(0.01f);
	Generator->ApplySkillResult(3);
	TestEqual(TEXT("Penalty clamps at zero"), Generator->RepairProgress, 0.0f);
	Generator->SetProgress(0.99f);
	Generator->Tick(1.0f);
	TestTrue(TEXT("Completed generator powered"), Generator->IsPowered());
	// 가동된 발전기는 작업등이 계속 켜져 있고(빛 괴물이 반응), 수리 소음만 멈춥니다.
	TestTrue(TEXT("Completion leaves the work lamp on"), Generator->RepairLight->IsVisible());
	TestFalse(TEXT("Completion stops the repair noise"), Generator->RepairNoise->IsPlaying());
	TestNull(TEXT("Completion stops repair"), Character->GetRepairGenerator());
	TestFalse(TEXT("Powered generator cannot restart"), Character->ProcessInteractionRequest(Generator));
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
