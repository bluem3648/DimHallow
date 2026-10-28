#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "gogamesoCharacter.h"
#include "Match/RoundState.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerLifeTest, "gogameso.Match.LifeAndResult",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPlayerLifeTest::RunTest(const FString& Parameters)
{
    UClass* Class = LoadClass<AgogamesoCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
    if (!TestNotNull(TEXT("Character class"), Class)) return false;
    const auto Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
        .RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* A = World->SpawnActor<AgogamesoCharacter>(Class, FVector(0,0,100), FRotator::ZeroRotator, Spawn);
    auto* B = World->SpawnActor<AgogamesoCharacter>(Class, FVector(140,0,100), FRotator::ZeroRotator, Spawn);
    auto* PCA = World->SpawnActor<APlayerController>(); PCA->Possess(A); World->AddController(PCA);
    auto* PCB = World->SpawnActor<APlayerController>(); PCB->Possess(B); World->AddController(PCB);
    auto* Round = World->SpawnActor<ARoundState>();
    Round->Evaluate();
    TestTrue(TEXT("Starts playing"), Round->Outcome == ERoundOutcome::Playing);
    TestTrue(TEXT("First hit downs player"), B->DownPlayer());
    TestFalse(TEXT("Repeated hit ignored"), B->DownPlayer());
    TestFalse(TEXT("Downed cannot act"), B->CanPlay());
    TestFalse(TEXT("Downed cannot self revive"), B->ReviveBy(B));
    Round->Evaluate();
    TestTrue(TEXT("One active rescuer keeps round playing"), Round->Outcome == ERoundOutcome::Playing);
    A->SetActorLocation(FVector(-800,0,100));
    TestFalse(TEXT("Remote revive rejected"), B->ReviveBy(A));
    A->SetActorLocation(FVector(0,0,100));
    PCA->SetIgnoreLookInput(true);
    TestFalse(TEXT("Menu blocks revival"), B->ReviveBy(A));
    PCA->ResetIgnoreLookInput();
    auto* Wall = World->SpawnActor<AActor>();
    auto* Box = NewObject<UBoxComponent>(Wall); Wall->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(10,100,200)); Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionResponseToAllChannels(ECR_Block); Box->RegisterComponent(); Wall->SetActorLocation(FVector(70,0,100));
    TestFalse(TEXT("Wall blocks revival"), B->ReviveBy(A));
    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision); Wall->Destroy();
    TestTrue(TEXT("E interaction revives nearby teammate"), A->ProcessInteractionRequest(B));
    TestTrue(TEXT("Revived can act"), B->CanPlay());
    TestTrue(TEXT("Revived can walk"), B->GetCharacterMovement()->MovementMode == MOVE_Walking);
    TestFalse(TEXT("Duplicate revive rejected"), B->ReviveBy(A));
    B->DownPlayer(); B->BleedOutAt = -1; B->TickLife();
    TestTrue(TEXT("Timeout eliminates"), B->IsEliminated());
    TestFalse(TEXT("Eliminated cannot revive"), B->ReviveBy(A));
    TestFalse(TEXT("Eliminated collision removed"), B->GetActorEnableCollision());
    A->EscapeOnServer(); Round->Evaluate();
    TestTrue(TEXT("One escaped plus one eliminated is defeat"), Round->Outcome == ERoundOutcome::Defeat);
    B->bEliminated = false; B->bEscaped = true; Round->Evaluate();
    TestTrue(TEXT("Result cannot change after finalization"), Round->Outcome == ERoundOutcome::Defeat);
    Round->Destroy();
    Round = World->SpawnActor<ARoundState>(); Round->Evaluate();
    TestTrue(TEXT("Everyone escaped wins"), Round->Outcome == ERoundOutcome::Victory);
    Round->Destroy();
    A->bEscaped = false; B->bEscaped = false; A->OnRep_Life(); B->OnRep_Life();
    Round = World->SpawnActor<ARoundState>();
    A->DownPlayer(); B->DownPlayer(); Round->Evaluate();
    TestTrue(TEXT("All downed loses without waiting for bleedout"), Round->Outcome == ERoundOutcome::Defeat);
    Round->Destroy();
    A->bDowned = false; A->bEscaped = true;
    PCB->UnPossess(); World->RemoveController(PCB);
    Round = World->SpawnActor<ARoundState>(); Round->Evaluate();
    TestTrue(TEXT("Disconnected teammate excluded"), Round->Outcome == ERoundOutcome::Victory);
    TestEqual(TEXT("Remaining roster count"), Round->PlayerCount, 1);
    Round->Destroy();
    auto* Fresh = World->SpawnActor<AgogamesoCharacter>(Class, FVector(0,500,100), FRotator::ZeroRotator, Spawn);
    Round = World->SpawnActor<ARoundState>();
    TestTrue(TEXT("New round has no result"), Round->Outcome == ERoundOutcome::Playing);
    TestTrue(TEXT("New pawn state reset"), Fresh->CanPlay() && !Fresh->IsDowned() && !Fresh->IsEliminated() && !Fresh->HasEscaped());
    GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
    return true;
}
#endif
