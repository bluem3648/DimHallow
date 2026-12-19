#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Monster/LightFearMonster.h"
#include "Monster/KidnapperMonster.h"
#include "Monster/FaceClingerMonster.h"
#include "DimhallowCharacter.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

// 배회하다 맞은 괴물은 멈칫한 뒤 맞은 쪽으로 한 번만 휘두르고 다시 배회합니다. 쫓던 괴물은 그대로 쫓습니다
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonsterSwingBackTest, "Dimhallow.Monster.SwingBack",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMonsterSwingBackTest::RunTest(const FString& Parameters)
{
    auto* Class = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/Variant_Horror/Blueprints/BP_HorrorCharacter.BP_HorrorCharacter_C"));
    if (!TestNotNull(TEXT("Player class"), Class)) return false;
    const auto Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
        .RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    World->SetGameInstance(NewObject<UGameInstance>(GEngine));
    FURL URL;
    URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
    World->SetGameMode(URL);
    World->InitializeActorsForPlay(URL);
    World->BeginPlay();
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    // 괴물 뒤쪽(-X)에서 때립니다
    auto* Player = World->SpawnActor<ADimhallowCharacter>(Class, FVector(-600, 0, 100), FRotator::ZeroRotator, Spawn);
    auto* PC = World->SpawnActor<APlayerController>(); PC->Possess(Player);
    AMonsterBase* Monster = World->SpawnActor<ALightFearMonster>(ALightFearMonster::StaticClass(), FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
    Monster->MaxHealth = Monster->HitPoints = 1000.0f;
    auto Hit = [&]()
    {
        // 지난 멈칫의 면역이 끝난 뒤 맞습니다
        Monster->StunEndTime = -100.0f;
        UGameplayStatics::ApplyDamage(Monster, 10.0f, PC, Player, UDamageType::StaticClass());
    };

    TestEqual(TEXT("Monster starts out wandering"), Monster->GetState(), EMonsterState::Wander);
    Hit();
    TestTrue(TEXT("A hit while wandering stuns"), Monster->IsStunned());
    TestFalse(TEXT("A hit while wandering doesn't start a hunt"), Monster->IsHunting());
    TestFalse(TEXT("No swing while still flinching"), Monster->IsAttacking());
    TestFalse(TEXT("A swing back is waiting for the flinch to end"), Monster->SwingBackAim.IsZero());

    // 멈칫이 끝나면 때린 쪽으로 한 번 휘두릅니다
    Monster->StunEndTime = -100.0f;
    TestTrue(TEXT("Swings back once the flinch is over"), Monster->TrySwingBack());
    TestTrue(TEXT("The swing back is an attack"), Monster->IsAttacking());
    TestTrue(TEXT("The swing faces where the blow came from"), FVector::DotProduct(Monster->AttackDirection, FVector(-1, 0, 0)) > 0.99f);
    TestFalse(TEXT("Only one swing back per hit"), Monster->TrySwingBack());

    // 휘두르기가 끝나면 쫓지 않고 배회로 돌아갑니다. 그 뒤에 눈앞에 플레이어가 보이면 평소처럼 알아채므로, 확인하는 동안은 시야 밖으로 뺍니다
    Player->SetActorLocation(FVector(-6000, 0, 100));
    Monster->FinishAttack();
    TestFalse(TEXT("The swing is over"), Monster->IsAttacking());
    TestEqual(TEXT("Back to wandering after the swing back"), Monster->GetState(), EMonsterState::Wander);
    TestFalse(TEXT("Not hunting after the swing back"), Monster->IsHunting());

    // 되받아 휘두르던 중에 또 맞으면 멈칫한 뒤 다시 되받아칩니다
    Hit();
    Monster->StunEndTime = -100.0f;
    TestTrue(TEXT("Swings back at the second hit"), Monster->TrySwingBack());
    Hit();
    TestFalse(TEXT("A hit during the swing back queues another"), Monster->SwingBackAim.IsZero());
    Monster->StunEndTime = -100.0f;
    TestTrue(TEXT("Swings back again"), Monster->TrySwingBack());
    Monster->FinishAttack();
    TestEqual(TEXT("Back to wandering after the second swing back"), Monster->GetState(), EMonsterState::Wander);

    // 쫓던 중에 맞으면 되받아치지 않고 그대로 쫓습니다
    Monster->SetState(EMonsterState::Chase);
    Hit();
    TestTrue(TEXT("A hit while chasing leaves no swing back"), Monster->SwingBackAim.IsZero());
    TestEqual(TEXT("Still chasing after the hit"), Monster->GetState(), EMonsterState::Chase);

    // 휘둘러 공격하지 않는 괴물은 되받아치지 않습니다
    TestFalse(TEXT("The kidnapper never swings back"), GetDefault<AKidnapperMonster>()->bSwingBackWhenHit);
    TestFalse(TEXT("The face clinger never swings back"), GetDefault<AFaceClingerMonster>()->bSwingBackWhenHit);
    TestTrue(TEXT("Other monsters swing back"), GetDefault<ALightFearMonster>()->bSwingBackWhenHit);

    GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
    return true;
}
#endif
