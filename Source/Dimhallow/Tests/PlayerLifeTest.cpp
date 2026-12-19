#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Match/RoundState.h"
#include "Inventory/InventoryComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

// Health depletion and medkit reach/consumption are covered by DownedTest and MedkitTest.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerLifeTest, "Dimhallow.Match.LifeAndResult",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPlayerLifeTest::RunTest(const FString& Parameters)
{
    UClass* Class = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
    if (!TestNotNull(TEXT("Character class"), Class)) return false;
    for (int32 Scenario = 0; Scenario < 4; ++Scenario)
    {
        const auto Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
            .RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
        auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        FActorSpawnParameters Spawn;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* A = World->SpawnActor<ADimhallowCharacter>(Class, FVector(0,0,100), FRotator::ZeroRotator, Spawn);
        auto* B = World->SpawnActor<ADimhallowCharacter>(Class, FVector(140,0,100), FRotator::ZeroRotator, Spawn);
        auto* PCA = World->SpawnActor<APlayerController>(); PCA->Possess(A); World->AddController(PCA);
        auto* PCB = World->SpawnActor<APlayerController>(); PCB->Possess(B); World->AddController(PCB);
        auto* Round = World->SpawnActor<ARoundState>();
        Round->Evaluate();
        TestTrue(TEXT("New round starts playing"), Round->Outcome == ERoundOutcome::Playing);
        TestTrue(TEXT("New pawn starts active"), A->CanPlay() && !A->IsDowned() && !A->HasEscaped());
        if (Scenario == 0)
        {
            TestTrue(TEXT("Server down supported"), B->DownPlayer());
            TestFalse(TEXT("Downed cannot act"), B->CanPlay());
            Round->Evaluate();
            TestTrue(TEXT("One rescuer keeps round playing"), Round->Outcome == ERoundOutcome::Playing);
            A->DownPlayer(); Round->Evaluate();
            TestTrue(TEXT("All downed loses"), Round->Outcome == ERoundOutcome::Defeat);
            TestTrue(TEXT("End of round locks inventory"), A->GetInventory()->IsLocked());
            TestFalse(TEXT("Cannot revive after final result"), B->ReviveOnServer());
            A->bDowned = B->bDowned = false;
            A->bEscaped = B->bEscaped = true;
            Round->Evaluate();
            TestTrue(TEXT("Final result cannot be changed"), Round->Outcome == ERoundOutcome::Defeat);
        }
        else if (Scenario == 3)
        {
            // 한 명이라도 탈출하고 나머지가 모두 쓰러지면 승리입니다.
            A->EscapeOnServer(); Round->Evaluate();
            TestTrue(TEXT("Escape with a teammate still up keeps playing"), Round->Outcome == ERoundOutcome::Playing);
            B->DownPlayer(); Round->Evaluate();
            TestTrue(TEXT("One escaped and the rest downed wins"), Round->Outcome == ERoundOutcome::Victory);
            TestEqual(TEXT("Escaped count"), Round->EscapedCount, 1);
        }
        else
        {
            A->EscapeOnServer(); Round->Evaluate();
            TestTrue(TEXT("One escape is not enough"), Round->Outcome == ERoundOutcome::Playing);
            if (Scenario == 1) B->EscapeOnServer();
            else { PCB->UnPossess(); World->RemoveController(PCB); }
            Round->Evaluate();
            TestTrue(TEXT("All remaining players escaped wins"), Round->Outcome == ERoundOutcome::Victory);
            TestEqual(TEXT("Remaining roster count"), Round->PlayerCount, Scenario == 1 ? 2 : 1);
            TestFalse(TEXT("Round no longer accepts play"), ARoundState::IsPlaying(World));
        }
        GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
    }
    return true;
}
#endif
