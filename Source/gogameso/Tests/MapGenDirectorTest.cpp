#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "MapGen/MapGenAnchorSlot.h"
#include "MapGen/MapGenDirector.h"
#include "MapGen/MapGenModuleSet.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMapGenAssignmentTest, "gogameso.MapGen.Assignment",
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

    bool bHasStartModule = false;
    for (const FMapGenModuleEntry& Module : ModuleSet->Modules)
        bHasStartModule |= Module.Role == EMapGenModuleRole::Start;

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
            else if (Module.Role == EMapGenModuleRole::Start) { ++Starts; StartSlot = Slot; }
            else if (Module.Role == EMapGenModuleRole::Generator) ++Generators;
            else ++Counts.FindOrAdd(Module.Id);
            if (Module.Role != EMapGenModuleRole::Normal)
                TestTrue(FString::Printf(TEXT("Seed %d required module on a required slot"), Seed), Slot->bRequired);
        }
        TestEqual(FString::Printf(TEXT("Seed %d one exit"), Seed), Exits, Director->ExitCount);
        TestEqual(FString::Printf(TEXT("Seed %d generators"), Seed), Generators, Director->GeneratorCount);
        // 시작 모듈은 하나, 탈출구에서 StartMinExitDistance 이상 떨어진 곳 (메인 맵 슬롯 배치에서는 항상 그런 자리가 있음)
        if (bHasStartModule)
        {
            TestEqual(FString::Printf(TEXT("Seed %d one start"), Seed), Starts, Director->StartCount);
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
#endif
