#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Monster/LightFearMonster.h"
#include "Monster/HealthComponent.h"
#include "Match/RoundState.h"
#include "gogamesoCharacter.h"
#include "Components/BoxComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonsterCombatSafetyTest, "gogameso.Monster.CombatSafety",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMonsterCombatSafetyTest::RunTest(const FString& Parameters)
{
    auto* Class = LoadClass<AgogamesoCharacter>(nullptr, TEXT("/Game/Variant_Horror/Blueprints/BP_HorrorCharacter.BP_HorrorCharacter_C"));
    if (!TestNotNull(TEXT("Player class"), Class)) return false;
    const auto Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
        .RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    // Pawn damage requires an authoritative GameMode, even in a transient test world.
    World->SetGameInstance(NewObject<UGameInstance>(GEngine));
    FURL URL;
    URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
    World->SetGameMode(URL);
    World->InitializeActorsForPlay(URL);
    World->BeginPlay();
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Player = World->SpawnActor<AgogamesoCharacter>(Class, FVector(120,0,100), FRotator::ZeroRotator, Spawn);
    auto* PC = World->SpawnActor<APlayerController>(); PC->Possess(Player);
    auto* Health = Player->FindComponentByClass<UHealthComponent>();
    AMonsterBase* Monster = World->SpawnActor<ALightFearMonster>(ALightFearMonster::StaticClass(), FVector(0,0,100), FRotator::ZeroRotator, Spawn);
    Monster->AttackHitRadius = 250;
    Monster->AttackDirection = FVector::ForwardVector;
    Monster->AttackDamage = 10;
    auto* Wall = World->SpawnActor<AActor>();
    auto* Box = NewObject<UBoxComponent>(Wall); Wall->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(10,150,200)); Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionResponseToAllChannels(ECR_Block); Box->RegisterComponent();
    Wall->SetActorLocation(FVector(60,0,100));
    const float Before = Health->GetCurrentHealth();
    Monster->DealAttackDamage();
    TestEqual(TEXT("Wall blocks melee damage"), Health->GetCurrentHealth(), Before);
    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision); Wall->Destroy();
    Monster->DealAttackDamage();
    // a monster with an execution grabs the player instead of hurting them on the hit, and downs them once it lets go
    TestTrue(TEXT("Unobstructed attack catches the player"), Monster->IsExecuting());
    Monster->FinishExecution();
    TestTrue(TEXT("Unobstructed attack downs the player"), Health->IsDead());
    // 결과가 정해진 뒤의 공격은 피해를 주지 않습니다. 이미 기절했으므로 판이 끝나기 전에 일으켜 세운 뒤 확인합니다.
    TestTrue(TEXT("Downed player revives"), Player->ReviveOnServer());
    const float Revived = Health->GetCurrentHealth();
    auto* Round = World->SpawnActor<ARoundState>(); Round->Outcome = ERoundOutcome::Victory;
    Monster->DealAttackDamage();
    TestEqual(TEXT("Queued attack after result does no damage"), Health->GetCurrentHealth(), Revived);
    GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
    return true;
}
#endif
