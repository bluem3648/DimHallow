#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Interaction/ExitGateActor.h"
#include "Interaction/GeneratorActor.h"
#include "Inventory/InventoryComponent.h"
#include "Monster/HealthComponent.h"
#include "Match/RoundState.h"
#include <limits>
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Camera/CameraComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDownedTest, "Dimhallow.Downed.Revive",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDownedTest::RunTest(const FString& Parameters)
{
    // 체력 컴포넌트는 공포 캐릭터에만 있습니다.
    UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/Variant_Horror/Blueprints/BP_HorrorCharacter.BP_HorrorCharacter_C"));
    if (!TestNotNull(TEXT("Character class"), CharacterClass)) return false;
    const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
        .RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    // 액터 초기화 전 월드는 스폰 시 PostInitializeComponents를 건너뛰고 델리게이트 같은 스크립트 호출도 막습니다.
    // 체력의 OnDeath가 실제 게임처럼 캐릭터에 전달되도록 초기화합니다. BeginPlay는 여전히 호출되지 않습니다.
    World->InitializeActorsForPlay(FURL());
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Character = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
    auto* PC = World->SpawnActor<APlayerController>();
    PC->SetAsLocalPlayerController();
    PC->Possess(Character);
    // This test world has no local-player startup, so install its camera manager explicitly.
    PC->PlayerCameraManager = World->SpawnActor<APlayerCameraManager>();
    PC->PlayerCameraManager->InitializeFor(PC);
    // BeginPlay 없는 테스트 월드이므로 컨트롤러 목록에 명시적으로 등록합니다.
    World->AddController(PC);
    auto* Other = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 1000, 100), FRotator::ZeroRotator, Spawn);
    auto* OtherPC = World->SpawnActor<APlayerController>();
    OtherPC->Possess(Other);
    World->AddController(OtherPC);
    auto* Exit = World->SpawnActor<AExitGateActor>(AExitGateActor::StaticClass(), Character->GetPawnViewLocation() + FVector(140, 0, 0), FRotator::ZeroRotator, Spawn);
    auto* Generator = World->SpawnActor<AGeneratorActor>(AGeneratorActor::StaticClass(), Character->GetPawnViewLocation() + FVector(0, 140, 0), FRotator::ZeroRotator, Spawn);
    Generator->DebugInstallBattery();
    Generator->SetProgress(1.f);
    Exit->RefreshObjectives();
    TestTrue(TEXT("Exit unlocked"), Exit->IsUnlocked());

    UHealthComponent* Health = Character->FindComponentByClass<UHealthComponent>();
    UHealthComponent* OtherHealth = Other->FindComponentByClass<UHealthComponent>();
    if (!TestNotNull(TEXT("Health"), Health) || !TestNotNull(TEXT("Other health"), OtherHealth)) return false;
    // BeginPlay가 없으므로 시작 체력과 피해 처리를 직접 호출합니다.
    Health->CurrentHealth = Health->MaxHealth;
    OtherHealth->CurrentHealth = OtherHealth->MaxHealth;
    auto Hit = [](UHealthComponent* Target, float Damage)
    {
        Target->OnOwnerTakeAnyDamage(Target->GetOwner(), Damage, nullptr, nullptr, nullptr);
    };

    Hit(Health, std::numeric_limits<float>::quiet_NaN());
    TestEqual(TEXT("NaN damage cannot corrupt health"), Health->GetCurrentHealth(), Health->MaxHealth);
    Hit(Health, std::numeric_limits<float>::infinity());
    TestEqual(TEXT("Infinite damage rejected"), Health->GetCurrentHealth(), Health->MaxHealth);
    TestFalse(TEXT("Alive player cannot be revived"), Character->ReviveOnServer());
    // 블렌드 없이 바로 내려가게 해서 카메라 높이를 확인합니다.
    Character->DownedCameraBlendTime = 0.f;
    const double StandingEyeZ = Character->GetFirstPersonCameraComponent()->GetComponentLocation().Z;
    // 체력 100: 작은 피해는 체력만 깎고, 남은 체력만큼 맞으면 기절합니다
    Hit(Health, 30.0f);
    TestEqual(TEXT("A small hit wears health down"), Health->GetCurrentHealth(), Health->MaxHealth - 30.0f);
    TestFalse(TEXT("A small hit doesn't down the player"), Character->IsDowned());
    Hit(Health, Health->GetCurrentHealth());
    TestTrue(TEXT("Running out of health downs the player"), Character->IsDowned());
    TestEqual(TEXT("Downed view drops toward the floor"), Character->GetFirstPersonCameraComponent()->GetComponentLocation().Z,
        StandingEyeZ - double(Character->DownedCameraDrop), 0.5);
    TestTrue(TEXT("Downed player is out of play"), Character->IsOutOfPlay());
    TestTrue(TEXT("Downed player can move"), Character->CanMoveInCurrentState());
    TestEqual(TEXT("Downed movement uses slow cap"), Character->GetCharacterMovement()->GetMaxSpeed(), Character->GetDownedMoveSpeed());
    // 기절하면 몸이 애니메이션 블루프린트 대신 기어가기 모션을 반복 재생합니다.
    USkeletalMeshComponent* Body = Character->GetMesh();
    TestNotNull(TEXT("Crawl animation assigned by default"), Character->DownedCrawlAnimation.Get());
    TestTrue(TEXT("Downed body plays the crawl"), Character->bPlayingCrawl);
    TestEqual(TEXT("Downed body uses single animation"), Body->GetAnimationMode(), EAnimationMode::AnimationSingleNode);
    TestEqual(TEXT("Downed body plays the crawl asset"), static_cast<const UObject*>(Body->GetSingleNodeInstance() ? Body->GetSingleNodeInstance()->GetAnimationAsset() : nullptr), static_cast<const UObject*>(Character->DownedCrawlAnimation.Get()));
    Character->UpdateDownedAnimation();
    TestEqual(TEXT("Crawl pauses while not moving"), Body->GetPlayRate(), 0.f);
    Character->GetCharacterMovement()->MaxWalkSpeed = 900.f;
    TestEqual(TEXT("Sprint updates cannot override downed cap"), Character->GetCharacterMovement()->GetMaxSpeed(), Character->GetDownedMoveSpeed());
    Character->DoMove(0.f, 1.f);
    TestFalse(TEXT("Downed movement accepts input"), Character->GetPendingMovementInputVector().IsNearlyZero());
    Character->ConsumeMovementInputVector();
    Character->DoJumpStart();
    TestFalse(TEXT("Downed jump rejected"), Character->bPressedJump);
    PC->SetViewTarget(Other);
    Character->RefreshSpectateView();
    TestEqual(TEXT("Downed player keeps own camera"), PC->GetViewTarget(), static_cast<AActor*>(Character));
    Character->UseItemPressed();
    TestEqual(TEXT("Downed click never changes camera"), PC->GetViewTarget(), static_cast<AActor*>(Character));
    TestTrue(TEXT("Downed inventory locked"), Character->GetInventory()->IsLocked());
    TestFalse(TEXT("Downed player cannot escape"), Character->ProcessInteractionRequest(Exit));
    TestFalse(TEXT("Downed player cannot repair"), Generator->CanRepair(Character));
    Exit->RefreshObjectives();
    TestEqual(TEXT("One downed counted"), Exit->GetDownedPlayers(), 1);
    TestFalse(TEXT("One standing player keeps the game going"), Exit->IsTeamWiped());

    Hit(OtherHealth, OtherHealth->MaxHealth);
    Exit->RefreshObjectives();
    TestTrue(TEXT("Everyone downed is a defeat"), Exit->IsTeamWiped());

    TestTrue(TEXT("Downed player revives"), Character->ReviveOnServer());
    TestFalse(TEXT("Revived player standing"), Character->IsDowned());
    TestFalse(TEXT("Revived body stops the crawl"), Character->bPlayingCrawl);
    TestEqual(TEXT("Revived view rises back"), Character->GetFirstPersonCameraComponent()->GetComponentLocation().Z, StandingEyeZ, 0.5);
    TestEqual(TEXT("Revived body returns to its animation blueprint"), Body->GetAnimationMode(), EAnimationMode::AnimationBlueprint);
    TestFalse(TEXT("Revive health restored"), Health->IsDead());
    TestEqual(TEXT("Revive health fraction"), Health->GetCurrentHealth(), Health->MaxHealth * Character->ReviveHealthFraction);
    TestEqual(TEXT("Revived movement restored"), Character->GetCharacterMovement()->MovementMode.GetValue(), MOVE_Walking);
    TestEqual(TEXT("Revived speed restores configured movement"), Character->GetCharacterMovement()->GetMaxSpeed(), Character->GetCharacterMovement()->MaxWalkSpeed);
    Character->DoJumpStart();
    TestTrue(TEXT("Revived jump input accepted"), Character->bPressedJump);
    Character->DoJumpEnd();
    TestFalse(TEXT("Revived inventory unlocked"), Character->GetInventory()->IsLocked());
    TestFalse(TEXT("Duplicate revive denied"), Character->ReviveOnServer());
    Exit->RefreshObjectives();
    TestFalse(TEXT("Revive ends the defeat"), Exit->IsTeamWiped());
    TestEqual(TEXT("One downed left"), Exit->GetDownedPlayers(), 1);

    Hit(Health, Health->MaxHealth);
    TestTrue(TEXT("Revived player can be downed again"), Character->IsDowned());

    Character->ReviveOnServer();
    const float RestoredHealth = Health->GetCurrentHealth();
    Character->EscapeOnServer();
    Hit(Health, Health->MaxHealth);
    TestEqual(TEXT("Escaped player takes no damage"), Health->GetCurrentHealth(), RestoredHealth);
    Other->ReviveOnServer();
    auto* Round = World->SpawnActor<ARoundState>();
    Round->Outcome = ERoundOutcome::Defeat;
    const float OtherBefore = OtherHealth->GetCurrentHealth();
    Hit(OtherHealth, OtherHealth->MaxHealth);
    TestEqual(TEXT("Finished round takes no damage"), OtherHealth->GetCurrentHealth(), OtherBefore);
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}
#endif
