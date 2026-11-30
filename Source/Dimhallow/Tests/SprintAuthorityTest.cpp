#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Variant_Horror/HorrorCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSprintAuthorityTest, "Dimhallow.Player.SprintAuthority", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSprintAuthorityTest::RunTest(const FString& Parameters)
{
    auto* Class = LoadClass<AHorrorCharacter>(nullptr, TEXT("/Game/Variant_Horror/Blueprints/BP_HorrorCharacter.BP_HorrorCharacter_C"));
    if (!TestNotNull(TEXT("Player class"), Class)) return false;
    const auto Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Player = World->SpawnActor<AHorrorCharacter>(Class);
    auto* PC = World->SpawnActor<APlayerController>(); PC->Possess(Player);
    Player->SprintMeter = Player->SprintTime;
    Player->ServerSetSprinting_Implementation(true);
    TestTrue(TEXT("Server accepts sprint request"), Player->bSprinting);
    TestEqual(TEXT("Server sets sprint speed"), Player->GetCharacterMovement()->MaxWalkSpeed, Player->SprintSpeed);
    Player->GetCharacterMovement()->Velocity = FVector(Player->SprintSpeed,0,0);
    Player->SprintMeter = 0.001f;
    Player->SprintFixedTick();
    TestTrue(TEXT("Server exhaustion forces recovery"), Player->bRecovering);
    TestEqual(TEXT("Recovery speed enforced"), Player->GetCharacterMovement()->MaxWalkSpeed, Player->RecoveringWalkSpeed);
    PC->SetIgnoreLookInput(true);
    Player->SprintFixedTick();
    TestFalse(TEXT("Menu cancels sprint"), Player->bSprinting);
    Player->ServerSetSprinting_Implementation(true);
    TestFalse(TEXT("Menu rejects new sprint"), Player->bSprinting);
    Player->SprintTime = 0;
    Player->SprintFixedTick();
    TestTrue(TEXT("Zero configured capacity remains finite"), FMath::IsFinite(Player->SprintMeter));
    GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
    return true;
}
#endif
