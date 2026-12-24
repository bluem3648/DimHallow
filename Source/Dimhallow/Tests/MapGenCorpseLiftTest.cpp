#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "MapGen/MapGenAnchorSlot.h"
#include "MapGen/MapGenDirector.h"
#include "MapGen/MapGenModuleSet.h"
#include "Shop/RoomBank.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMapGenCorpseLiftTest, "Dimhallow.MapGen.CorpseLift",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace
{
	// 메인 맵(Lv_MapGen_Main)의 슬롯 배치표입니다. 단위 m. MapGenDirectorTest와 같은 값입니다
	struct FCorpseTestSlot { int32 Index; EMapGenSlotSize Size; bool bRequired; float X; float Y; };
	const FCorpseTestSlot CorpseTestSlots[] = {
		{ 0, EMapGenSlotSize::L, true, -280, 260 }, { 1, EMapGenSlotSize::L, true, 300, -270 },
		{ 2, EMapGenSlotSize::M, true, 0, 0 }, { 3, EMapGenSlotSize::M, true, -300, -200 },
		{ 4, EMapGenSlotSize::M, true, 270, 220 }, { 5, EMapGenSlotSize::M, true, 50, -340 },
		{ 6, EMapGenSlotSize::M, true, -50, 330 }, { 7, EMapGenSlotSize::S, false, -360, 30 },
		{ 8, EMapGenSlotSize::S, false, 360, -20 }, { 9, EMapGenSlotSize::S, false, 140, 120 },
		{ 10, EMapGenSlotSize::S, false, -140, -90 }, { 11, EMapGenSlotSize::S, false, 160, -140 },
		{ 12, EMapGenSlotSize::L, true, -250, -330 }, { 13, EMapGenSlotSize::M, true, -370, -90 },
		{ 14, EMapGenSlotSize::M, true, -170, 90 }, { 15, EMapGenSlotSize::M, true, 180, -300 },
		{ 16, EMapGenSlotSize::M, true, 150, 340 }, { 17, EMapGenSlotSize::S, false, -80, 180 },
	};

	void AddTestModule(UMapGenModuleSet* Set, const TCHAR* Id, EMapGenSlotSize Size, EMapGenModuleRole Role, int32 MaxCount = 3)
	{
		FMapGenModuleEntry& Entry = Set->Modules.AddDefaulted_GetRef();
		Entry.Id = Id;
		Entry.Size = Size;
		Entry.Role = Role;
		Entry.MaxCount = MaxCount;
		Entry.Level = TSoftObjectPtr<UWorld>(FSoftObjectPath(FString::Printf(TEXT("/Game/Test/Lv_%s.Lv_%s"), Id, Id)));
	}

	FString DescribeLayout(const TArray<FMapGenSlotAssignment>& Assignments)
	{
		FString Out;
		for (const FMapGenSlotAssignment& Entry : Assignments) Out += FString::Printf(TEXT("%d:%s "), Entry.SlotIndex, *Entry.ModuleId.ToString());
		return Out;
	}
}

bool FMapGenCorpseLiftTest::RunTest(const FString& Parameters)
{
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

	TMap<int32, FVector2D> SlotPlace;
	for (const FCorpseTestSlot& Slot : CorpseTestSlots)
	{
		AMapGenAnchorSlot* Actor = World->SpawnActor<AMapGenAnchorSlot>(FVector(Slot.X * 100, Slot.Y * 100, 0), FRotator::ZeroRotator);
		Actor->SizeGrade = Slot.Size;
		Actor->SlotIndex = Slot.Index;
		Actor->bCanHostRequired = Slot.bRequired;
		SlotPlace.Add(Slot.Index, FVector2D(Slot.X * 100, Slot.Y * 100));
	}

	// 판매기 모듈이 없는 목록과 있는 목록을 같은 시드로 비교합니다
	UMapGenModuleSet* Without = NewObject<UMapGenModuleSet>();
	AddTestModule(Without, TEXT("Exit"), EMapGenSlotSize::L, EMapGenModuleRole::Exit);
	AddTestModule(Without, TEXT("Generator"), EMapGenSlotSize::M, EMapGenModuleRole::Generator);
	AddTestModule(Without, TEXT("Shelter"), EMapGenSlotSize::M, EMapGenModuleRole::Shelter);
	AddTestModule(Without, TEXT("Forest_S"), EMapGenSlotSize::S, EMapGenModuleRole::Normal, 6);
	AddTestModule(Without, TEXT("Forest_M"), EMapGenSlotSize::M, EMapGenModuleRole::Normal, 9);
	AddTestModule(Without, TEXT("Forest_L"), EMapGenSlotSize::L, EMapGenModuleRole::Normal, 3);
	UMapGenModuleSet* With = DuplicateObject(Without, GetTransientPackage());
	AddTestModule(With, TEXT("CorpseLift"), EMapGenSlotSize::S, EMapGenModuleRole::CorpseLift, 2);

	AMapGenDirector* Director = World->SpawnActor<AMapGenDirector>();
	Director->StartCount = 0;

	TSet<FString> PairsSeen;
	for (int32 Seed = 1; Seed <= 100; ++Seed)
	{
		Director->ModuleSet = Without;
		Director->SetCorpseLiftModules(false);
		const FString Plain = DescribeLayout(Director->ComputeAssignments(Seed));

		// 꺼져 있으면 판매기 모듈이 목록에 있어도 예전과 똑같은 맵입니다
		Director->ModuleSet = With;
		TestEqual(FString::Printf(TEXT("Seed %d off is the same map as before"), Seed), DescribeLayout(Director->ComputeAssignments(Seed)), Plain);

		Director->SetCorpseLiftModules(true);
		const TArray<FMapGenSlotAssignment> Layout = Director->ComputeAssignments(Seed);
		TArray<int32> Lifts;
		FVector2D Shelter(ForceInit);
		for (const FMapGenSlotAssignment& Entry : Layout)
		{
			if (Entry.Role == EMapGenModuleRole::CorpseLift) Lifts.Add(Entry.SlotIndex);
			if (Entry.Role == EMapGenModuleRole::Shelter) Shelter = SlotPlace.FindRef(Entry.SlotIndex);
		}
		if (!TestEqual(FString::Printf(TEXT("Seed %d places two corpse lifts"), Seed), Lifts.Num(), 2)) continue;
		for (const FMapGenSlotAssignment& Entry : Layout)
			TestTrue(FString::Printf(TEXT("Seed %d corpse lift on an S slot"), Seed), Entry.Role != EMapGenModuleRole::CorpseLift || Entry.Size == EMapGenSlotSize::S);

		// 따로 계산한 가장 좋은 묶음 점수의 80% 이상이어야 합니다
		auto Score = [&](const FVector2D& A, const FVector2D& B)
		{
			return FMath::Min3(FVector2D::Distance(A, Shelter), FVector2D::Distance(B, Shelter), FVector2D::Distance(A, B));
		};
		float Best = 0.0f;
		for (const FCorpseTestSlot& A : CorpseTestSlots)
			for (const FCorpseTestSlot& B : CorpseTestSlots)
				if (A.Index < B.Index && A.Size == EMapGenSlotSize::S && B.Size == EMapGenSlotSize::S)
					Best = FMath::Max(Best, Score(SlotPlace[A.Index], SlotPlace[B.Index]));
		const float Got = Score(SlotPlace[Lifts[0]], SlotPlace[Lifts[1]]);
		TestTrue(FString::Printf(TEXT("Seed %d corpse lifts %.0fm out, best %.0fm"), Seed, Got / 100.0f, Best / 100.0f), Got >= Best * Director->CorpseLiftScoreShare - 1.0f);
		PairsSeen.Add(FString::Printf(TEXT("%d-%d"), Lifts[0], Lifts[1]));
	}
	TestTrue(FString::Printf(TEXT("Corpse lifts are not always in the same two slots (%d pairs seen)"), PairsSeen.Num()), PairsSeen.Num() >= 3);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);

	// 방 세이브에 설정이 남습니다
	const FString Slot = TEXT("Test_CorpseLiftSetting");
	TestTrue(TEXT("Save written"), URoomSaveSubsystem::WriteSave(Slot, 10, {}, {}, FString(), 0, {}, 0, true));
	const URoomSaveGame* Read = URoomSaveSubsystem::ReadSave(Slot);
	TestTrue(TEXT("Corpse lift setting comes back from the save"), Read && Read->bCorpseLiftModules);
	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	return true;
}
#endif
