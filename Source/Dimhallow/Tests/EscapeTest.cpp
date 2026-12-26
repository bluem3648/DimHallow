#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Interaction/GeneratorActor.h"
#include "Interaction/ExitGateActor.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEscapeTest, "Dimhallow.Escape.Exit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FEscapeTest::RunTest(const FString& Parameters)
{
    UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
    if (!TestNotNull(TEXT("Character class"), CharacterClass)) return false;
    const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
        .RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Character = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
    auto* PC = World->SpawnActor<APlayerController>();
    PC->Possess(Character);
    // BeginPlay 없는 테스트 월드이므로 컨트롤러 목록에 명시적으로 등록합니다.
    World->AddController(PC);
    auto* Other = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 1000, 100), FRotator::ZeroRotator, Spawn);
    auto* OtherPC = World->SpawnActor<APlayerController>();
    OtherPC->Possess(Other);
    World->AddController(OtherPC);
    const FVector Eye = Character->GetPawnViewLocation();
    auto* Exit = World->SpawnActor<AExitGateActor>(AExitGateActor::StaticClass(), Eye + FVector(140, 0, 0), FRotator::ZeroRotator, Spawn);
    // 제어함이 있는 탈출구는 키카드를 꽂아야만 열립니다. 발전기는 탈출 조건이 아닙니다(발전기 의뢰)
    Exit->SetRequiresKeycard(true);
    TestFalse(TEXT("A keycard exit starts locked"), Exit->IsUnlocked());
    auto* First = World->SpawnActor<AGeneratorActor>(AGeneratorActor::StaticClass(), FVector(1000, 1000, 100), FRotator::ZeroRotator, Spawn);
    auto* Second = World->SpawnActor<AGeneratorActor>(AGeneratorActor::StaticClass(), FVector(1200, 1000, 100), FRotator::ZeroRotator, Spawn);
    First->DebugInstallBattery();
    Second->DebugInstallBattery();
    First->SetProgress(1.f);
    Second->SetProgress(1.f);
    Exit->RefreshObjectives();
    TestEqual(TEXT("Generators are still counted"), Exit->GetPoweredCount(), 2);
    TestFalse(TEXT("Every generator on does not open a keycard exit"), Exit->IsUnlocked());
    TestFalse(TEXT("Locked exit rejects interaction"), Character->ProcessInteractionRequest(Exit));
    Exit->DebugInsertKeycard();
    TestTrue(TEXT("The keycard unlocks the exit"), Exit->IsUnlocked() && Exit->IsKeycardIn());
    Exit->SetRequiresKeycard(false);
    Exit->RefreshObjectives();
    TestTrue(TEXT("An exit without a control box is open"), Exit->IsUnlocked());
    TestFalse(TEXT("Distant player cannot escape"), Other->ProcessInteractionRequest(Exit));
    PC->SetIgnoreLookInput(true);
    TestFalse(TEXT("Menu blocks escape"), Character->ProcessInteractionRequest(Exit));
    PC->ResetIgnoreLookInput();
    auto* Wall = World->SpawnActor<AActor>();
    auto* Box = NewObject<UBoxComponent>(Wall);
    Wall->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(10,100,100));
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionResponseToAllChannels(ECR_Block);
    Box->RegisterComponent();
    Wall->SetActorLocation(Eye + FVector(60,0,0));
    TestFalse(TEXT("Wall blocks escape"), Character->ProcessInteractionRequest(Exit));
    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Wall->Destroy();
    TestTrue(TEXT("Nearby player escapes"), Character->ProcessInteractionRequest(Exit));
    TestTrue(TEXT("Escape recorded"), Character->HasEscaped());
    TestFalse(TEXT("Duplicate escape denied"), Character->ProcessInteractionRequest(Exit));
    TestEqual(TEXT("Movement disabled"), Character->GetCharacterMovement()->MovementMode.GetValue(), MOVE_None);
    TestFalse(TEXT("Escaped player collision disabled"), Character->GetActorEnableCollision());
    TestFalse(TEXT("Other player still playing"), Other->HasEscaped());
    TestFalse(TEXT("Not all escaped yet"), Exit->IsEveryoneEscaped());
    TestEqual(TEXT("One escape counted"), Exit->GetEscapedPlayers(), 1);
    TestFalse(TEXT("Escaped player cannot repair"), First->CanRepair(Character));
    Other->SetActorLocation(Character->GetActorLocation());
    TestTrue(TEXT("Second player escapes"), Other->ProcessInteractionRequest(Exit));
    TestTrue(TEXT("All escaped result"), Exit->IsEveryoneEscaped());
    TestEqual(TEXT("Two escapes counted"), Exit->GetEscapedPlayers(), 2);
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}
#endif
