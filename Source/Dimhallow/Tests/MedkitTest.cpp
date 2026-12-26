#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Inventory/InventoryComponent.h"
#include "Items/MedkitItem.h"
#include "Monster/HealthComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMedkitTest, "Dimhallow.Downed.Medkit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMedkitTest::RunTest(const FString& Parameters)
{
    // 서버 쪽 치료 판정만 검사합니다. 실제 입력과 진행도 표시는 PIE에서 확인합니다.
    UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/Variant_Horror/Blueprints/BP_HorrorCharacter.BP_HorrorCharacter_C"));
    if (!TestNotNull(TEXT("Character class"), CharacterClass)) return false;
    const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
        .RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    // 체력의 OnDeath가 캐릭터에 전달되도록 액터를 초기화합니다. BeginPlay는 호출되지 않습니다.
    World->InitializeActorsForPlay(FURL());
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    // 치료하는 쪽은 +X를 바라보고, 기절한 동료는 그 앞 1.2m에 있습니다.
    auto* Healer = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
    auto* PC = World->SpawnActor<APlayerController>();
    PC->Possess(Healer);
    auto* Patient = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(120, 0, 100), FRotator::ZeroRotator, Spawn);
    auto* PatientPC = World->SpawnActor<APlayerController>();
    PatientPC->Possess(Patient);

    UHealthComponent* PatientHealth = Patient->FindComponentByClass<UHealthComponent>();
    if (!TestNotNull(TEXT("Patient health"), PatientHealth)) return false;
    PatientHealth->CurrentHealth = PatientHealth->MaxHealth;

    auto* Medkit = World->SpawnActor<AMedkitItem>(FVector(0, 500, 0), FRotator::ZeroRotator, Spawn);
    UInventoryComponent* Inventory = Healer->GetInventory();
    TestEqual(TEXT("Medkit goes to slot 1"), Inventory->TryAddItem(Medkit), 0);
    TestTrue(TEXT("Medkit equipped"), Medkit->IsEquipped());
    auto Use = [](AMedkitItem* Item) { static_cast<AItemBase*>(Item)->ServerStartUse_Implementation(); };
    auto Release = [](AMedkitItem* Item) { static_cast<AItemBase*>(Item)->ServerStopUse_Implementation(); };
    // 실제로 기다리지 않고 시작 시각을 당겨서 시간이 지난 것처럼 만듭니다.
    auto Elapse = [](AMedkitItem* Item, float Seconds) { Item->ReviveStartTime -= Seconds; Item->TickRevive(); };

    Use(Medkit);
    TestNull(TEXT("Standing teammate is not a revive target"), Medkit->GetReviveTarget());

    PatientHealth->OnOwnerTakeAnyDamage(Patient, PatientHealth->MaxHealth, nullptr, nullptr, nullptr);
    if (!TestTrue(TEXT("Patient downed"), Patient->IsDowned())) return false;
    TestTrue(TEXT("Downed teammate in front is found"), Medkit->FindReviveTarget() == Patient);

    // 틱 없는 월드에서는 카메라 매니저의 시점이 갱신되지 않으므로 회전 대신 동료를 등 뒤로 옮깁니다.
    Patient->SetActorLocation(FVector(-120, 0, 100));
    TestNull(TEXT("Teammate behind the healer is not found"), Medkit->FindReviveTarget());
    Patient->SetActorLocation(FVector(120, 0, 100));

    // 손을 떼면 중단되고 동료는 그대로 기절해 있습니다.
    Use(Medkit);
    TestTrue(TEXT("Revive starts"), Medkit->GetReviveTarget() == Patient);
    Elapse(Medkit, Medkit->ReviveDuration * 0.5f);
    TestTrue(TEXT("Half way still reviving"), Medkit->GetReviveTarget() == Patient && Patient->IsDowned());
    Release(Medkit);
    TestNull(TEXT("Release cancels"), Medkit->GetReviveTarget());
    TestTrue(TEXT("Cancelled revive keeps teammate downed"), Patient->IsDowned());
    TestEqual(TEXT("Cancelled revive keeps the medkit"), Inventory->GetEquippedItem(), static_cast<AItemBase*>(Medkit));

    // 멀어지면 중단됩니다.
    Use(Medkit);
    Patient->SetActorLocation(FVector(Medkit->ReviveDistance + 200, 0, 100));
    Elapse(Medkit, 0.0f);
    TestNull(TEXT("Moving out of reach cancels"), Medkit->GetReviveTarget());
    Patient->SetActorLocation(FVector(120, 0, 100));

    // 벽 너머로는 치료할 수 없습니다.
    auto* Wall = World->SpawnActor<AActor>();
    auto* Box = NewObject<UBoxComponent>(Wall);
    Wall->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(5, 100, 200));
    Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Box->SetCollisionResponseToAllChannels(ECR_Block);
    Box->RegisterComponent();
    Wall->SetActorLocation(FVector(60, 0, 100));
    TestNull(TEXT("Wall blocks the revive"), Medkit->FindReviveTarget());
    Wall->Destroy();

    // 메뉴를 열면 중단됩니다.
    Use(Medkit);
    PC->SetIgnoreLookInput(true);
    Elapse(Medkit, 0.0f);
    TestNull(TEXT("Menu cancels"), Medkit->GetReviveTarget());
    PC->ResetIgnoreLookInput();

    // 끝까지 누르면 동료가 일어나고 구급상자는 사라집니다.
    Use(Medkit);
    Elapse(Medkit, Medkit->ReviveDuration * 0.5f);
    TestTrue(TEXT("Not done before the duration"), Patient->IsDowned());
    Elapse(Medkit, Medkit->ReviveDuration * 0.5f);
    TestFalse(TEXT("Full duration revives"), Patient->IsDowned());
    TestTrue(TEXT("Medkit used up"), !IsValid(Medkit));
    TestNull(TEXT("Slot emptied"), Inventory->GetEquippedItem());

    // 구급상자를 가진 채 기절하면 스스로 일어날 수 있고, 다른 사람은 치료하지 못합니다.
    TestFalse(TEXT("A standing player has nothing to revive on themselves"), Healer->CanReviveSelf());
    UHealthComponent* HealerHealth = Healer->FindComponentByClass<UHealthComponent>();
    auto DownHealer = [Healer, HealerHealth]()
    {
        HealerHealth->CurrentHealth = HealerHealth->MaxHealth;
        HealerHealth->OnOwnerTakeAnyDamage(Healer, HealerHealth->MaxHealth, nullptr, nullptr, nullptr);
    };
    Medkit = World->SpawnActor<AMedkitItem>();
    Inventory->TryAddItem(Medkit);
    DownHealer();
    TestTrue(TEXT("Downed holder can revive themselves"), Healer->CanReviveSelf());
    TestEqual(TEXT("Downed holder treats themselves"), Medkit->FindReviveTarget(), static_cast<ADimhallowCharacter*>(Healer));
    Use(Medkit);
    TestNotNull(TEXT("Self revive starts while the inventory is locked"), Medkit->GetReviveTarget());
    Elapse(Medkit, Medkit->ReviveDuration);
    TestFalse(TEXT("Full duration gets the holder up"), Healer->IsDowned());
    TestTrue(TEXT("Self revive uses up the medkit"), !IsValid(Medkit));
    DownHealer();
    TestFalse(TEXT("No medkit, no self revive"), Healer->CanReviveSelf());

    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}
#endif
