#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "NavigationSystem.h"
#include "Encounter/MonsterManager.h"
#include "Monster/MonsterBase.h"

/**
 *  Plays the real generated map and checks that every monster stands on the navmesh once it has been built, so monsters can
 *  path to players. Catches navigation settings that leave the terrain without navmesh (monsters then stand still or slide
 *  slowly at players while attacking).
 *
 *  In a round the encounter director stops monsters far from every player building navmesh, and at the start that is all of them.
 *  The test turns that off while it runs, so the terrain under every monster is checked
 */
namespace MonsterNavigationTest
{
	const TCHAR* GameMap = TEXT("/Game/MapGen/Level/Lv_MapGen_Main");
	/** Every monster has to be on the navmesh within this; past it the test fails */
	constexpr double TimeLimit = 90.0;
	/** Seconds after play starts before the first check, so every monster has spawned and registered its build area */
	constexpr double MinWait = 10.0;

	/** Lets far monsters stop building navmesh again, or keeps them building. Only in memory: the asset is never saved */
	void SetDistantSleep(bool bSleep) { UMonsterManager::Get()->bSleepDistantNavigation = bSleep; }
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCheckMonstersOnNavMesh, FAutomationTestBase*, Test);

bool FCheckMonstersOnNavMesh::Update()
{
	using namespace MonsterNavigationTest;
	UWorld* World = GEditor ? GEditor->PlayWorld.Get() : nullptr;
	const double Elapsed = GetCurrentRunTime();
	if (!World)
	{
		if (Elapsed > 30.0) Test->AddError(TEXT("Play in editor did not start"));
		return Elapsed > 30.0;
	}
	// 먼 괴물의 내비 끄기를 꺼 둡니다. 에셋이 다시 불려 와도 유지되게 매번 씁니다. 디렉터가 다음 주기에 모두 켭니다
	SetDistantSleep(false);
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!Nav)
	{
		Test->AddError(TEXT("The game map has no navigation system"));
		return true;
	}

	// 괴물이 다 나온 뒤, 모두 내비메시 위에 설 때까지 기다립니다. 내비메시는 괴물 주변부터 차례로 만들어집니다.
	if (Elapsed < MinWait) return false;
	int32 Monsters = 0;
	TArray<FString> Stranded;
	for (TActorIterator<AMonsterBase> It(World); It; ++It)
	{
		++Monsters;
		FNavLocation OnNav;
		const FVector Feet = It->GetActorLocation();
		if (!Nav->ProjectPointToNavigation(Feet, OnNav, FVector(80.0f, 80.0f, 250.0f)))
			Stranded.Add(FString::Printf(TEXT("%s at %s"), *It->GetClass()->GetName(), *Feet.ToCompactString()));
	}
	if ((Stranded.Num() > 0 || Monsters == 0) && Elapsed < TimeLimit) return false;
	Test->TestTrue(TEXT("The game map spawned monsters"), Monsters > 0);
	for (const FString& Monster : Stranded)
		Test->AddError(FString::Printf(TEXT("Monster off the navmesh, it can't move: %s"), *Monster));
	Test->AddInfo(FString::Printf(TEXT("%d of %d monsters on the navmesh after %.1f s"), Monsters - Stranded.Num(), Monsters, Elapsed));
	return true;
}

// 게임 맵을 통째로 플레이하는 느린 테스트라 "Dimhallow" 묶음과 따로 돌립니다(Automation RunTests GameMap).
// 묶음 안에서 돌리면 앞선 테스트들이 남긴 임시 월드 때문에 맵을 불러오다 에디터가 멈춥니다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonsterNavigationTest, "GameMap.MonsterNavigation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMonsterNavigationTest::RunTest(const FString& Parameters)
{
	const bool bSleepBefore = UMonsterManager::Get()->bSleepDistantNavigation;
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(MonsterNavigationTest::GameMap));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckMonstersOnNavMesh(this));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([bSleepBefore] { MonsterNavigationTest::SetDistantSleep(bSleepBefore); return true; }));
	return true;
}
#endif
