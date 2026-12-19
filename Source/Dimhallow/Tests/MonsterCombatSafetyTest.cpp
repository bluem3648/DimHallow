#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Monster/LightFearMonster.h"
#include "Monster/HealthComponent.h"
#include "Match/RoundState.h"
#include "DimhallowCharacter.h"
#include "Components/BoxComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonsterCombatSafetyTest, "Dimhallow.Monster.CombatSafety",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMonsterCombatSafetyTest::RunTest(const FString& Parameters)
{
    auto* Class = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/Variant_Horror/Blueprints/BP_HorrorCharacter.BP_HorrorCharacter_C"));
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
    auto* Player = World->SpawnActor<ADimhallowCharacter>(Class, FVector(120,0,100), FRotator::ZeroRotator, Spawn);
    auto* PC = World->SpawnActor<APlayerController>(); PC->Possess(Player);
    auto* Health = Player->FindComponentByClass<UHealthComponent>();
    AMonsterBase* Monster = World->SpawnActor<ALightFearMonster>(ALightFearMonster::StaticClass(), FVector(0,0,100), FRotator::ZeroRotator, Spawn);
    Monster->AttackHitRadius = 250;
    Monster->AttackDirection = FVector::ForwardVector;
    Monster->AttackDamage = 100;
    auto* Wall = World->SpawnActor<AActor>();
    auto* Box = NewObject<UBoxComponent>(Wall); Wall->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(10,150,200)); Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionResponseToAllChannels(ECR_Block); Box->RegisterComponent();
    Wall->SetActorLocation(FVector(60,0,100));
    const float Before = Health->GetCurrentHealth();
    Monster->DealAttackDamage();
    TestEqual(TEXT("Wall blocks melee damage"), Health->GetCurrentHealth(), Before);
    Box->SetCollisionEnabled(ECollisionEnabled::NoCollision); Wall->Destroy();
    // 한 대를 버틸 체력이 남아 있으면 잡지 않고 공격력만큼 피해만 줍니다
    Monster->AttackDamage = 30;
    Monster->DealAttackDamage();
    TestFalse(TEXT("A hit the player survives doesn't execute"), Monster->IsExecuting());
    TestEqual(TEXT("A hit the player survives only hurts"), Health->GetCurrentHealth(), Before - 30.0f);
    Health->Heal(30.0f);
    Monster->AttackDamage = 100;
    // 달려가며 몸이 돌아간 상태(뒤를 봄)에서 잡아도 처형은 플레이어 쪽을 보고 해야 합니다.
    Monster->SetActorRotation(FRotator(0, 180, 0));
    Monster->DealAttackDamage();
    // a monster with an execution grabs the player instead of hurting them on the hit, and downs them once it lets go
    TestTrue(TEXT("Unobstructed attack catches the player"), Monster->IsExecuting());
    const FVector ToPlayer = (Player->GetActorLocation() - Monster->GetActorLocation()).GetSafeNormal2D();
    TestTrue(TEXT("Execution turns the body to the player"), FVector::DotProduct(Monster->GetActorForwardVector(), ToPlayer) > 0.99f);
    Monster->SetActorRotation(FRotator(0, 90, 0));
    Monster->UpdateExecutionHold();
    TestTrue(TEXT("Body stays facing the player during the execution"), FVector::DotProduct(Monster->GetActorForwardVector(), ToPlayer) > 0.99f);
    Monster->FinishExecution();
    TestTrue(TEXT("Unobstructed attack downs the player"), Health->IsDead());
    // 결과가 정해진 뒤의 공격은 피해를 주지 않습니다. 이미 기절했으므로 판이 끝나기 전에 일으켜 세운 뒤 확인합니다.
    TestTrue(TEXT("Downed player revives"), Player->ReviveOnServer());
    const float Revived = Health->GetCurrentHealth();
    // 멈춘 상태에서 공격을 시작해도 처음부터 추격 속도로 밀고 나가야 합니다(다시 가속하느라 느려지지 않게).
    Monster->bAttacking = false;
    Monster->LastAttackStartTime = -100.0f;
    Monster->GetCharacterMovement()->Velocity = FVector::ZeroVector;
    Monster->StartAttack(Player->GetActorLocation());
    TestTrue(TEXT("Attack from a standstill moves at the chase speed"), Monster->GetVelocity().Size2D() >= Monster->ChaseSpeed - 1.0f);
    Monster->CancelAttack();
    // 빠르게 달리다 플레이어를 지나친 뒤에 공격이 닿아도, 달려온 길 위에 있던 플레이어는 맞아야 합니다.
    Monster->SetActorLocation(FVector(400, 0, 100));
    Monster->AttackDirection = FVector::ForwardVector;
    Monster->AttackStartLocation = FVector(-100, 0, 100);
    Monster->DealAttackDamage();
    TestTrue(TEXT("Player run past during the swing is still caught"), Monster->IsExecuting());
    Monster->FinishExecution();
    TestTrue(TEXT("Downed player revives again"), Player->ReviveOnServer());
    // 달려온 길에서 옆으로 멀리 피한 플레이어는 맞지 않습니다.
    Player->SetActorLocation(FVector(150, 600, 100));
    Monster->AttackStartLocation = FVector(-100, 0, 100);
    Monster->DealAttackDamage();
    TestFalse(TEXT("Player who dodged far to the side is missed"), Monster->IsExecuting());
    Player->SetActorLocation(FVector(120, 0, 100));
    auto* Round = World->SpawnActor<ARoundState>(); Round->Outcome = ERoundOutcome::Victory;
    Monster->DealAttackDamage();
    TestEqual(TEXT("Queued attack after result does no damage"), Health->GetCurrentHealth(), Revived);
    GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
    return true;
}
#endif
