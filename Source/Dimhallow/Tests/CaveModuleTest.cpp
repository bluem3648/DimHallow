#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "MapGen/MapDebugGameMode.h"
#include "MapGen/MapGenDirector.h"
#include "Editor.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"

namespace CaveModuleTest
{
	const TCHAR* GameMap = TEXT("/Game/MapGen/Level/Lv_MapGen_Main");
	/** The three caves, each forced into its own M slot */
	const TPair<int32, const TCHAR*> Caves[] = { { 2, TEXT("Cave") }, { 3, TEXT("CaveMine") }, { 4, TEXT("CaveDen") } };
	const TCHAR* Names[] = { TEXT("Natural"), TEXT("Mine"), TEXT("Den") };
	/** Seconds the whole test may take */
	constexpr double TimeLimit = 120.0;
	/** Seconds a walk between two stops may take */
	constexpr double WalkLimit = 20.0;
	/** Capsule of the biggest monster (kidnapper, 1.45 times a person), lifted over the bumps of the floor */
	constexpr float MonsterRadius = 52.0f, MonsterHalfHeight = 125.0f;

	/** Places in the cave, in module space (SourceArt/MapGen/Cave/build_cave.py): in at the front, round the hall and the nook, out at the back */
	const FVector Front(2300.0, 60.0, 0.0), Junction(420.0, -60.0, 140.0), Hall(-300.0, 230.0, 30.0), Nook(-1100.0, 800.0, 50.0), Loop(-330.0, -900.0, 45.0), Back(-600.0, -2250.0, 0.0);
	const FVector Route[] = { Junction, Hall, Nook, Hall, Loop, Back };
	/** Places inside the solid rock, at ground height. No navmesh may be there */
	const FVector Rock[] = { FVector(-60.0, 1300.0, 0.0), FVector(900.0, -900.0, 0.0), FVector(900.0, 1000.0, 0.0), FVector(-1350.0, -700.0, 0.0), FVector(0.0, -420.0, 0.0) };
}

/** Walks the player through one cave in a play session and checks the navmesh on the way */
class FWalkCaves : public IAutomationLatentCommand
{
public:

	FWalkCaves(FAutomationTestBase* InTest, int32 InCave) : Test(InTest), Cave(InCave) {}

	virtual bool Update() override
	{
		using namespace CaveModuleTest;
		const double Now = GetCurrentRunTime();
		UWorld* World = GEditor ? GEditor->PlayWorld.Get() : nullptr;
		const AMapGenDirector* Director = World ? AMapGenDirector::Find(World) : nullptr;
		APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		ACharacter* Player = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
		UNavigationSystemV1* Nav = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
		if (Now > TimeLimit)
		{
			Test->AddError(FString::Printf(TEXT("Out of time at cave %d, stop %d"), Cave, Stop));
			return true;
		}
		if (!Director || !Player || !Nav) return false;
		if (!World->GetAuthGameMode<AMapDebugGameMode>())
		{
			// 괴물 없이 세 굴을 정해진 슬롯에 넣고, 맵 디버그 모드로 다시 엽니다(MapDebug.Start와 같은 방법)
			if (bTraveled) return false;
			TArray<FMapGenSlotOverride> Slots;
			for (const TPair<int32, const TCHAR*>& Each : Caves)
			{
				FMapGenSlotOverride& Slot = Slots.AddDefaulted_GetRef();
				Slot.SlotIndex = Each.Key;
				Slot.ModuleId = FName(Each.Value);
			}
			World->ServerTravel(AMapDebugGameMode::MakeURL(GameMap, 12345, Slots, true, false));
			bTraveled = true;
			return false;
		}
		if (!Director->IsMapReady()) return false;

		const TCHAR* Name = Caves[Cave].Value;
		const FMapGenSlotAssignment* Slot = Director->GetAssignments().FindByPredicate([&](const FMapGenSlotAssignment& A) { return A.SlotIndex == Caves[Cave].Key; });
		if (!Slot || Slot->ModuleId != FName(Name))
		{
			Test->AddError(FString::Printf(TEXT("%s is not in slot %d"), Name, Caves[Cave].Key));
			return true;
		}
		const FTransform Place = Slot->Transform;
		const float Half = Player->GetSimpleCollisionHalfHeight();

		if (Stop == INDEX_NONE)
		{
			// 굴 앞에 세우고, 내비메시가 뒷문까지 이어질 때까지 기다립니다
			if (!bPlaced)
			{
				Player->TeleportTo(Place.TransformPosition(Hall) + FVector(0.0, 0.0, Half + 20.0), FRotator::ZeroRotator, false, true);
				bPlaced = true;
				Since = Now;
				return false;
			}
			UNavigationPath* Way = UNavigationSystemV1::FindPathToLocationSynchronously(World, Place.TransformPosition(Front), Place.TransformPosition(Back));
			const bool bWhole = Way && Way->IsValid() && !Way->IsPartial();
			if ((!bWhole || Now - Since < 4.0) && Now - Since < 25.0) return false;
			Test->TestTrue(FString::Printf(TEXT("%s: the navmesh runs from the front mouth to the back one"), Name), bWhole);
			CheckCave(*World, *Nav, *Player, Place, Name);
			Player->TeleportTo(Place.TransformPosition(Front) + FVector(0.0, 0.0, Half + 20.0), FRotator::ZeroRotator, false, true);
			Stop = 0;
			Path.Reset();
			return false;
		}

		// 경로의 꺾이는 점을 따라 실제 이동 입력으로 걷습니다
		const FVector Goal = Place.TransformPosition(Route[Stop]);
		if (Path.Num() == 0)
		{
			UNavigationPath* Way = UNavigationSystemV1::FindPathToLocationSynchronously(World, Player->GetActorLocation() - FVector(0.0, 0.0, Half), Goal);
			if (Way && Way->IsValid() && !Way->IsPartial()) Path = Way->PathPoints;
			if (Path.Num() == 0) Path = { Goal };
			Point = 0;
			Since = Now;
		}
		while (Point < Path.Num() && FVector::Dist2D(Player->GetActorLocation(), Path[Point]) < 45.0) ++Point;
		if (Point < Path.Num() && Now - Since < WalkLimit)
		{
			Player->AddMovementInput((Path[Point] - Player->GetActorLocation()).GetSafeNormal2D(), 1.0f, true);
			return false;
		}
		const FVector Here = Place.InverseTransformPosition(Player->GetActorLocation());
		FString Why;
		if (Point < Path.Num())
		{
			// 무엇에 막혔는지 적어 둡니다
			FHitResult Hit;
			FCollisionQueryParams Query(SCENE_QUERY_STAT(CaveModuleTest), false, Player);
			const FVector Step = (Path[Point] - Player->GetActorLocation()).GetSafeNormal2D() * 60.0;
			World->SweepSingleByChannel(Hit, Player->GetActorLocation(), Player->GetActorLocation() + Step, FQuat::Identity, ECC_Pawn, Player->GetCapsuleComponent()->GetCollisionShape(), Query);
			Why = FString::Printf(TEXT(", heading for %s, blocked by %s at %s, normal %s"), *Place.InverseTransformPosition(Path[Point]).ToCompactString(), *GetNameSafe(Hit.GetActor()),
				*Place.InverseTransformPosition(Hit.ImpactPoint).ToCompactString(), *Hit.ImpactNormal.ToCompactString());
		}
		Test->TestTrue(FString::Printf(TEXT("%s: walked to stop %d (stands at %s%s)"), Name, Stop, *Here.ToCompactString(), *Why), Point >= Path.Num());
		Test->TestTrue(FString::Printf(TEXT("%s: feet on the cave floor at stop %d"), Name, Stop), FMath::Abs(Here.Z - Half - Route[Stop].Z) < 45.0);
		Path.Reset();
		return ++Stop >= UE_ARRAY_COUNT(Route);
	}

private:

	/** Checks what needs no walking: room for the biggest monster along every path, and no navmesh inside the rock */
	void CheckCave(UWorld& World, UNavigationSystemV1& Nav, const ACharacter& Player, const FTransform& Place, const TCHAR* Name)
	{
		using namespace CaveModuleTest;
		FVector From = Front;
		for (const FVector& To : Route)
		{
			UNavigationPath* Way = UNavigationSystemV1::FindPathToLocationSynchronously(&World, Place.TransformPosition(From), Place.TransformPosition(To));
			if (!Test->TestTrue(FString::Printf(TEXT("%s: path to %s"), Name, *To.ToCompactString()), Way && Way->IsValid() && !Way->IsPartial())) return;
			FCollisionQueryParams Query(SCENE_QUERY_STAT(CaveModuleTest), false, &Player);
			const FVector Lift(0.0, 0.0, MonsterHalfHeight + 30.0);
			for (int32 i = 0; i + 1 < Way->PathPoints.Num(); ++i)
			{
				FHitResult Hit;
				// 바닥이 휘어 있으므로 짧게 나눠, 그때그때 내비메시 높이에서 쓸어 봅니다
				const int32 Steps = FMath::Max(1, FMath::CeilToInt32(FVector::Dist(Way->PathPoints[i], Way->PathPoints[i + 1]) / 60.0));
				for (int32 s = 0; s <= Steps; ++s)
				{
					FNavLocation On;
					const FVector P = FMath::Lerp(Way->PathPoints[i], Way->PathPoints[i + 1], double(s) / Steps);
					const FVector Feet = Nav.ProjectPointToNavigation(P, On, FVector(30.0, 30.0, 150.0)) ? On.Location : P;
					if (World.OverlapBlockingTestByChannel(Feet + Lift, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(MonsterRadius, MonsterHalfHeight), Query))
						Tight.AddUnique(Place.InverseTransformPosition(Feet).ToCompactString());
				}
			}
			From = To;
		}
		Test->AddInfo(FString::Printf(TEXT("%s: %d spots where the biggest monster brushes the rock: %s"), Name, Tight.Num(), *FString::Join(Tight, TEXT(" | "))));
		Tight.Reset();
		for (const FVector& Spot : Rock)
		{
			FNavLocation On;
			Test->TestFalse(FString::Printf(TEXT("%s: no navmesh inside the rock at %s"), Name, *Spot.ToCompactString()), Nav.ProjectPointToNavigation(Place.TransformPosition(Spot), On, FVector(60.0, 60.0, 60.0)));
		}
	}

	FAutomationTestBase* Test;
	TArray<FString> Tight;
	TArray<FVector> Path;
	int32 Cave, Stop = INDEX_NONE, Point = 0;
	double Since = 0.0;
	bool bPlaced = false, bTraveled = false;
};

// 게임 맵을 통째로 플레이하는 느린 테스트라 GameMap 묶음에 둡니다(Automation RunTests GameMap)
// 굴마다 하나씩이라 GameMap.CaveModule.Natural / Mine / Den을 따로 돌릴 수 있습니다
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FCaveModuleTest, "GameMap.CaveModule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

void FCaveModuleTest::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	for (int32 i = 0; i < UE_ARRAY_COUNT(CaveModuleTest::Caves); ++i)
	{
		OutNames.Add(CaveModuleTest::Names[i]);
		OutCommands.Add(FString::FromInt(i));
	}
}

bool FCaveModuleTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(CaveModuleTest::GameMap));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FWalkCaves(this, FCString::Atoi(*Parameters)));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}
#endif
