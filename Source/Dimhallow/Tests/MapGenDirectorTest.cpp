#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "MapGen/MapGenAnchorSlot.h"
#include "MapGen/MapGenDirector.h"
#include "MapGen/MapGenModuleSet.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMapGenAssignmentTest, "Dimhallow.MapGen.Assignment",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace
{
    // 메인 맵(Lv_MapGen_Main)과 같은 슬롯 배치표입니다. 단위 m, 원점 중심.
    struct FTestSlot { int32 Index; EMapGenSlotSize Size; bool bRequired; float X; float Y; };
    const FTestSlot TestSlots[] = {
        { 0, EMapGenSlotSize::L, true, -280, 260 }, { 1, EMapGenSlotSize::L, true, 300, -270 },
        { 2, EMapGenSlotSize::M, true, 0, 0 }, { 3, EMapGenSlotSize::M, true, -300, -200 },
        { 4, EMapGenSlotSize::M, true, 270, 220 }, { 5, EMapGenSlotSize::M, true, 50, -340 },
        { 6, EMapGenSlotSize::M, false, -50, 330 }, { 7, EMapGenSlotSize::S, false, -360, 30 },
        { 8, EMapGenSlotSize::S, false, 360, -20 }, { 9, EMapGenSlotSize::S, false, 140, 120 },
        { 10, EMapGenSlotSize::S, false, -140, -90 }, { 11, EMapGenSlotSize::S, false, 160, -140 },
        // 2026-11-26에 더한 6개. 쉘터 셋과 새 모듈 다섯 종이 들어갈 자리다
        { 12, EMapGenSlotSize::L, true, -250, -330 }, { 13, EMapGenSlotSize::M, true, -370, -90 },
        { 14, EMapGenSlotSize::M, true, -170, 90 }, { 15, EMapGenSlotSize::M, true, 180, -300 },
        { 16, EMapGenSlotSize::M, true, 150, 340 }, { 17, EMapGenSlotSize::S, false, -80, 180 },
    };

    FString Describe(const TArray<FMapGenSlotAssignment>& Assignments)
    {
        FString Out;
        for (const FMapGenSlotAssignment& Entry : Assignments)
            Out += FString::Printf(TEXT("%d:%s "), Entry.SlotIndex, *Entry.ModuleId.ToString());
        return Out;
    }
}

bool FMapGenAssignmentTest::RunTest(const FString& Parameters)
{
    UMapGenModuleSet* ModuleSet = LoadObject<UMapGenModuleSet>(nullptr, TEXT("/Game/MapGen/Data/DA_MapGen_Modules.DA_MapGen_Modules"));
    if (!TestNotNull(TEXT("Module set"), ModuleSet)) return false;

    const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
        .RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

    TMap<int32, const FTestSlot*> SlotByIndex;
    for (const FTestSlot& Slot : TestSlots)
    {
        AMapGenAnchorSlot* Actor = World->SpawnActor<AMapGenAnchorSlot>(FVector(Slot.X * 100, Slot.Y * 100, 0), FRotator::ZeroRotator);
        Actor->SizeGrade = Slot.Size;
        Actor->SlotIndex = Slot.Index;
        Actor->bCanHostRequired = Slot.bRequired;
        SlotByIndex.Add(Slot.Index, &Slot);
    }
    AMapGenDirector* Director = World->SpawnActor<AMapGenDirector>();
    Director->ModuleSet = ModuleSet;
    TestEqual(TEXT("Director found in world"), AMapGenDirector::Find(World), Director);

    // 같은 시드는 항상 같은 배치
    const TArray<FMapGenSlotAssignment> First = Director->ComputeAssignments(1001);
    const TArray<FMapGenSlotAssignment> Again = Director->ComputeAssignments(1001);
    TestEqual(TEXT("Same seed gives the same layout"), Describe(First), Describe(Again));

    // 시드가 다르면 배치가 바뀜
    bool bAnyDifferent = false;
    for (int32 Seed : { 2002, 3003, 4004, 5005 })
        bAnyDifferent |= Describe(Director->ComputeAssignments(Seed)) != Describe(First);
    TestTrue(TEXT("Different seeds change the layout"), bAnyDifferent);

    bool bHasShelterModule = false;
    for (const FMapGenModuleEntry& Module : ModuleSet->Modules)
        bHasShelterModule |= Module.Role == EMapGenModuleRole::Shelter;

    // 여러 시드에서 규칙 확인
    for (int32 Seed = 1; Seed <= 50; ++Seed)
    {
        const TArray<FMapGenSlotAssignment> Layout = Director->ComputeAssignments(Seed);
        int32 Exits = 0, Generators = 0, Starts = 0;
        const FTestSlot* ExitSlot = nullptr;
        const FTestSlot* StartSlot = nullptr;
        TMap<FName, int32> Counts;
        TSet<int32> UsedSlots;
        for (const FMapGenSlotAssignment& Entry : Layout)
        {
            const FTestSlot* Slot = SlotByIndex.FindRef(Entry.SlotIndex);
            if (!TestNotNull(TEXT("Assigned slot exists"), Slot)) continue;
            const FMapGenModuleEntry& Module = ModuleSet->Modules[Entry.ModuleIndex];
            TestEqual(FString::Printf(TEXT("Seed %d slot %d grade matches"), Seed, Entry.SlotIndex), Module.Size, Slot->Size);
            TestFalse(FString::Printf(TEXT("Seed %d slot %d used once"), Seed, Entry.SlotIndex), UsedSlots.Contains(Entry.SlotIndex));
            UsedSlots.Add(Entry.SlotIndex);
            if (Module.Role == EMapGenModuleRole::Exit) { ++Exits; ExitSlot = Slot; }
            else if (Module.Role == EMapGenModuleRole::Shelter) { if (++Starts == 1) StartSlot = Slot; }
            else if (Module.Role == EMapGenModuleRole::Generator) ++Generators;
            else ++Counts.FindOrAdd(Module.Id);
            if (Module.Role != EMapGenModuleRole::Normal)
                TestTrue(FString::Printf(TEXT("Seed %d required module on a required slot"), Seed), Slot->bRequired);
        }
        TestEqual(FString::Printf(TEXT("Seed %d one exit"), Seed), Exits, Director->ExitCount);
        TestEqual(FString::Printf(TEXT("Seed %d generators"), Seed), Generators, Director->GeneratorCount);
        // 판은 쉘터에서 시작하므로 쉘터가 탈출구에서 StartMinExitDistance 이상 떨어진 곳 (메인 맵 L 슬롯 셋은 서로 그만큼 떨어져 있음)
        if (bHasShelterModule)
        {
            TestEqual(FString::Printf(TEXT("Seed %d shelters"), Seed), Starts, Director->ShelterCount);
            if (ExitSlot && StartSlot)
            {
                const float Distance = FVector2D::Distance(FVector2D(ExitSlot->X, ExitSlot->Y), FVector2D(StartSlot->X, StartSlot->Y)) * 100;
                TestTrue(FString::Printf(TEXT("Seed %d start %.0fm away from exit"), Seed, Distance / 100), Distance >= Director->StartMinExitDistance);
            }
        }
        TestTrue(FString::Printf(TEXT("Seed %d minimum module count"), Seed), Layout.Num() >= Director->MinModuleCount);
        for (const FMapGenModuleEntry& Module : ModuleSet->Modules)
            if (Module.Role == EMapGenModuleRole::Normal)
                TestTrue(FString::Printf(TEXT("Seed %d %s within MaxCount"), Seed, *Module.Id.ToString()), Counts.FindRef(Module.Id) <= Module.MaxCount);
    }

    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMapGenShelterTest, "Dimhallow.MapGen.ShelterPlacement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMapGenShelterTest::RunTest(const FString& Parameters)
{
    // 쉘터 규칙만 보려고 만든 배치표입니다. 등급을 역할마다 다르게 주어 서로 자리를 뺏지 않게 했습니다.
    // 발전기(S) 셋 옆에 쉘터 자리(M)가 하나씩 있습니다. 쉘터끼리 떨어지는 것이 규칙이라 A 바로 옆 E는 A와 같이
    // 뽑히지 않고, 그 조건을 지키는 자리 중에서는 발전기에 가까운 쪽을 고르므로 멀리 떨어진 D도 뽑히지 않습니다.
    struct FShelterSlot { int32 Index; EMapGenSlotSize Size; float X; float Y; };
    const FShelterSlot Layout[] = {
        { 0, EMapGenSlotSize::L, 400, 400 },                                                 // 탈출구
        { 1, EMapGenSlotSize::S, -300, 0 }, { 2, EMapGenSlotSize::S, 300, 0 },               // 발전기
        { 3, EMapGenSlotSize::S, 0, 300 },
        { 4, EMapGenSlotSize::M, -250, 60 },  // A: 1번 발전기 곁
        { 5, EMapGenSlotSize::M, 250, 60 },   // B: 2번 발전기 곁
        { 6, EMapGenSlotSize::M, 60, 250 },   // C: 3번 발전기 곁
        { 7, EMapGenSlotSize::M, -240, 80 },  // E: A에서 22m, 쉘터끼리 붙으므로 A와 같이 뽑히면 안 됨
        { 8, EMapGenSlotSize::M, 0, -380 },   // D: 어느 발전기와도 멀다
    };

    const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
        .RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

    TMap<int32, FVector2D> SlotPlace;
    for (const FShelterSlot& Slot : Layout)
    {
        AMapGenAnchorSlot* Actor = World->SpawnActor<AMapGenAnchorSlot>(FVector(Slot.X * 100, Slot.Y * 100, 0), FRotator::ZeroRotator);
        Actor->SizeGrade = Slot.Size;
        Actor->SlotIndex = Slot.Index;
        Actor->bCanHostRequired = true;
        SlotPlace.Add(Slot.Index, FVector2D(Slot.X * 100, Slot.Y * 100));
    }

    UMapGenModuleSet* ModuleSet = NewObject<UMapGenModuleSet>();
    auto AddModule = [&](const TCHAR* Id, EMapGenSlotSize Size, EMapGenModuleRole Role)
    {
        FMapGenModuleEntry& Entry = ModuleSet->Modules.AddDefaulted_GetRef();
        Entry.Id = Id;
        Entry.Size = Size;
        Entry.Role = Role;
        // 배치만 계산하므로 레벨은 열지 않습니다. 다만 비어 있으면 후보에서 빠지므로 경로는 채웁니다.
        Entry.Level = TSoftObjectPtr<UWorld>(FSoftObjectPath(FString::Printf(TEXT("/Game/MapGen/Modules/%s/Lv_%s"), Id, Id)));
    };
    AddModule(TEXT("Exit"), EMapGenSlotSize::L, EMapGenModuleRole::Exit);
    AddModule(TEXT("Generator"), EMapGenSlotSize::S, EMapGenModuleRole::Generator);
    AddModule(TEXT("Shelter"), EMapGenSlotSize::M, EMapGenModuleRole::Shelter);

    AMapGenDirector* Director = World->SpawnActor<AMapGenDirector>();
    Director->ModuleSet = ModuleSet;
    // 첫 쉘터는 판이 시작되는 곳이라 탈출구(400, 400)에서 떨어져야 합니다. 이 배치표는 쉘터 근접 규칙만 보므로 그 조건은 끕니다.
    Director->StartMinExitDistance = 0.0f;

    for (int32 Seed = 1; Seed <= 50; ++Seed)
    {
        TArray<FVector2D> Shelters;
        TArray<FVector2D> Generators;
        bool bTookFarSlot = false;
        for (const FMapGenSlotAssignment& Entry : Director->ComputeAssignments(Seed))
        {
            if (Entry.Role == EMapGenModuleRole::Shelter)
            {
                Shelters.Add(SlotPlace.FindRef(Entry.SlotIndex));
                // 발전기에 가까운 자리가 셋이나 비어 있는 동안 D를 집으면 근접 규칙이 듣지 않는 것입니다.
                bTookFarSlot = bTookFarSlot || Entry.SlotIndex == 8;
            }
            else if (Entry.Role == EMapGenModuleRole::Generator) Generators.Add(SlotPlace.FindRef(Entry.SlotIndex));
        }
        TestFalse(FString::Printf(TEXT("Seed %d leaves the slot far from every generator empty"), Seed), bTookFarSlot);
        if (!TestEqual(FString::Printf(TEXT("Seed %d places every shelter"), Seed), Shelters.Num(), Director->ShelterCount)) continue;

        for (int32 i = 0; i < Shelters.Num(); ++i)
        {
            float ToGenerator = TNumericLimits<float>::Max();
            for (const FVector2D& Generator : Generators)
                ToGenerator = FMath::Min(ToGenerator, FVector2D::Distance(Shelters[i], Generator));
            TestTrue(FString::Printf(TEXT("Seed %d shelter %d is %.0fm from a generator"), Seed, i, ToGenerator / 100.0f),
                ToGenerator <= Director->ShelterMaxGeneratorDistance);

            for (int32 j = i + 1; j < Shelters.Num(); ++j)
            {
                const float Gap = FVector2D::Distance(Shelters[i], Shelters[j]);
                TestTrue(FString::Printf(TEXT("Seed %d shelters %d and %d are %.0fm apart"), Seed, i, j, Gap / 100.0f),
                    Gap >= Director->ShelterMinSelfDistance);
            }
        }
    }

    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}
#endif
