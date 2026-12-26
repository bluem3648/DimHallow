#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Interaction/ExitGateActor.h"
#include "Interaction/GeneratorActor.h"
#include "Inventory/InventoryComponent.h"
#include "Items/KeycardItem.h"
#include "Map/FieldMapMarkers.h"
#include "MapGen/MapGenAnchorSlot.h"
#include "MapGen/MapGenDirector.h"
#include "MapGen/MapGenModuleSet.h"
#include "Match/RoundState.h"
#include "Multiplayer/PlayerOptions.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFieldMapMarkersTest, "Dimhallow.Map.Markers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace
{
	/** Slot layout of the main map (Lv_MapGen_Main), in metres around the origin. Same table as MapGenDirectorTest */
	struct FMarkerTestSlot { int32 Index; EMapGenSlotSize Size; bool bRequired; float X; float Y; };
	const FMarkerTestSlot MarkerTestSlots[] = {
		{ 0, EMapGenSlotSize::L, true, -280, 260 }, { 1, EMapGenSlotSize::L, true, 300, -270 },
		{ 2, EMapGenSlotSize::M, true, 0, 0 }, { 3, EMapGenSlotSize::M, true, -300, -200 },
		{ 4, EMapGenSlotSize::M, true, 270, 220 }, { 5, EMapGenSlotSize::M, true, 50, -340 },
		{ 6, EMapGenSlotSize::M, false, -50, 330 }, { 7, EMapGenSlotSize::S, false, -360, 30 },
		{ 8, EMapGenSlotSize::S, false, 360, -20 }, { 9, EMapGenSlotSize::S, false, 140, 120 },
		{ 10, EMapGenSlotSize::S, false, -140, -90 }, { 11, EMapGenSlotSize::S, false, 160, -140 },
		{ 12, EMapGenSlotSize::L, true, -250, -330 }, { 13, EMapGenSlotSize::M, true, -370, -90 },
		{ 14, EMapGenSlotSize::M, true, -170, 90 }, { 15, EMapGenSlotSize::M, true, 180, -300 },
		{ 16, EMapGenSlotSize::M, true, 150, 340 }, { 17, EMapGenSlotSize::S, false, -80, 180 },
	};

	/** Returns the mark of this kind standing on Location, or null */
	const FFieldMapMarker* FindMarkerAt(const TArray<FFieldMapMarker>& Markers, EFieldMapMarkerKind Kind, const FVector& Location)
	{
		return Markers.FindByPredicate([&](const FFieldMapMarker& Marker) { return Marker.Kind == Kind && FVector::Dist2D(Marker.Location, Location) < 1.0; });
	}

	/** Counts the marks of this kind */
	int32 CountMarkers(const TArray<FFieldMapMarker>& Markers, EFieldMapMarkerKind Kind)
	{
		return Markers.FilterByPredicate([&](const FFieldMapMarker& Marker) { return Marker.Kind == Kind; }).Num();
	}
}

bool FFieldMapMarkersTest::RunTest(const FString& Parameters)
{
	UMapGenModuleSet* ModuleSet = LoadObject<UMapGenModuleSet>(nullptr, TEXT("/Game/MapGen/Data/DA_MapGen_Modules.DA_MapGen_Modules"));
	if (!TestNotNull(TEXT("Module set"), ModuleSet)) return false;
	UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass)) return false;

	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->SetGameState(World->SpawnActor<AGameStateBase>());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 플레이어 설정의 괴물 표시를 켜 둔 채로 시작합니다. 끝나면 원래대로 돌립니다
	UPlayerOptions* Options = UPlayerOptions::Get();
	const bool bOldShowMonsters = Options->bShowMapMonsters;
	Options->bShowMapMonsters = true;

	for (const FMarkerTestSlot& Slot : MarkerTestSlots)
	{
		AMapGenAnchorSlot* Actor = World->SpawnActor<AMapGenAnchorSlot>(FVector(Slot.X * 100, Slot.Y * 100, 0), FRotator::ZeroRotator);
		Actor->SizeGrade = Slot.Size;
		Actor->SlotIndex = Slot.Index;
		Actor->bCanHostRequired = Slot.bRequired;
	}
	AMapGenDirector* Director = World->SpawnActor<AMapGenDirector>();
	Director->ModuleSet = ModuleSet;
	// 레벨을 불러오지 않고 배치만 정합니다. 지도는 배치만 읽습니다
	Director->Assignments = Director->ComputeAssignments(1001);

	ARoundState* Round = World->SpawnActor<ARoundState>();
	ADimhallowCharacter* Character = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	APlayerController* PC = World->SpawnActor<APlayerController>();
	PC->Possess(Character);
	// 탈출구와 발전기는 실제 게임처럼 모듈 자리에 놓습니다
	for (const FMapGenSlotAssignment& Slot : Director->GetAssignments())
	{
		if (Slot.Role == EMapGenModuleRole::Exit)
			World->SpawnActor<AExitGateActor>(AExitGateActor::StaticClass(), Slot.Transform.GetLocation(), FRotator::ZeroRotator, Spawn);
		if (Slot.Role == EMapGenModuleRole::Generator)
			World->SpawnActor<AGeneratorActor>(AGeneratorActor::StaticClass(), Slot.Transform.GetLocation() + FVector(300, 0, 0), FRotator::ZeroRotator, Spawn);
	}

	UFieldMapSubsystem* FieldMap = World->GetSubsystem<UFieldMapSubsystem>();
	if (!TestNotNull(TEXT("Field map subsystem"), FieldMap))
	{
		Options->bShowMapMonsters = bOldShowMonsters;
		return false;
	}
	TArray<FFieldMapMarker> Markers;
	FieldMap->GatherMarkers(PC, Markers);

	// 1. 놓인 모듈은 숲과 탈출구 말고 모두 지도에 나옵니다. 발전기 자리는 의뢰 전에도 장소로 나옵니다
	int32 Generators = 0, Shelters = 0;
	for (const FMapGenSlotAssignment& Slot : Director->GetAssignments())
	{
		const FVector Location = Slot.Transform.GetLocation();
		const FString Name = FString::Printf(TEXT("slot %d (%s)"), Slot.SlotIndex, *Slot.ModuleId.ToString());
		switch (Slot.Role)
		{
		case EMapGenModuleRole::Generator:
		{
			++Generators;
			const FFieldMapMarker* Marker = FindMarkerAt(Markers, EFieldMapMarkerKind::Area, Location);
			if (TestNotNull(FString::Printf(TEXT("The generator module shows before the commission: %s"), *Name), Marker))
			{
				TestEqual(TEXT("It has the generator picture"), Marker->IconKey, FName(TEXT("Generator")));
				TestEqual(TEXT("It is named"), Marker->Label.ToString(), FString(TEXT("발전기")));
			}
			break;
		}
		case EMapGenModuleRole::Shelter:
		{
			++Shelters;
			const FFieldMapMarker* Marker = FindMarkerAt(Markers, EFieldMapMarkerKind::Start, Location);
			if (TestNotNull(FString::Printf(TEXT("The shelter shows like the old starting point: %s"), *Name), Marker))
			{
				TestEqual(TEXT("It has the starting point's picture"), Marker->IconKey, FName(TEXT("Start")));
				TestFalse(TEXT("It is named"), Marker->Label.IsEmpty());
			}
			TestNull(TEXT("The shelter is not drawn twice"), FindMarkerAt(Markers, EFieldMapMarkerKind::Area, Location));
			break;
		}
		case EMapGenModuleRole::Exit:
			break;
		default:
			if (Director->GetModuleKind(Slot) != TEXT("Forest"))
				TestNotNull(FString::Printf(TEXT("The module shows: %s"), *Name), FindMarkerAt(Markers, EFieldMapMarkerKind::Area, Location));
			break;
		}
	}
	TestTrue(TEXT("The layout has generators"), Generators > 0);
	TestTrue(TEXT("The layout has shelters"), Shelters > 0);
	TestEqual(TEXT("No live generators before the commission"), CountMarkers(Markers, EFieldMapMarkerKind::Generator), 0);

	// 2. 탈출구는 팀의 누군가가 키카드를 줍기 전에는 나오지 않습니다
	TestEqual(TEXT("The exit is hidden before the keycard is picked up"), CountMarkers(Markers, EFieldMapMarkerKind::Exit), 0);
	AKeycardItem* Card = World->SpawnActor<AKeycardItem>(AKeycardItem::StaticClass(), FVector(100, 0, 50), FRotator::ZeroRotator, Spawn);
	TestFalse(TEXT("A keycard lying on the floor shows nothing"), Round->bExitOnMap);
	TestTrue(TEXT("The keycard is picked up"), Character->GetInventory()->TryAddItem(Card) != INDEX_NONE);
	TestTrue(TEXT("Picking it up reveals the exit to the team"), Round->bExitOnMap);
	Markers.Reset();
	FieldMap->GatherMarkers(PC, Markers);
	TestEqual(TEXT("The exit shows after the keycard is picked up"), CountMarkers(Markers, EFieldMapMarkerKind::Exit), 1);
	TestTrue(TEXT("The keycard is dropped"), Character->GetInventory()->DropItem(Card));
	Markers.Reset();
	FieldMap->GatherMarkers(PC, Markers);
	TestEqual(TEXT("The exit stays on the map once revealed"), CountMarkers(Markers, EFieldMapMarkerKind::Exit), 1);

	// 3. 발전기 의뢰를 받으면 실제 발전기가 상태와 함께 나오고, 자리 표시는 빠집니다
	Round->SetGeneratorsOnMap(true);
	Markers.Reset();
	FieldMap->GatherMarkers(PC, Markers);
	TestEqual(TEXT("Every generator shows during the commission"), CountMarkers(Markers, EFieldMapMarkerKind::Generator), Generators);
	TestFalse(TEXT("The generator module mark gives way to the live generator"),
		Markers.ContainsByPredicate([](const FFieldMapMarker& Marker) { return Marker.Kind == EFieldMapMarkerKind::Area && Marker.IconKey == TEXT("Generator"); }));

	// 4. 괴물 표시를 끄면 장소는 물음표가 되지만, 쉘터는 늘 무엇인지 보입니다
	Options->bShowMapMonsters = false;
	Round->SetGeneratorsOnMap(false);
	Markers.Reset();
	FieldMap->GatherMarkers(PC, Markers);
	for (const FFieldMapMarker& Marker : Markers)
	{
		if (Marker.Kind == EFieldMapMarkerKind::Area) TestEqual(TEXT("Hidden places show a question mark"), Marker.IconKey, FName(TEXT("Unknown")));
		if (Marker.Kind == EFieldMapMarkerKind::Start) TestEqual(TEXT("The shelter keeps its picture"), Marker.IconKey, FName(TEXT("Start")));
	}
	TestEqual(TEXT("Every shelter still shows"), CountMarkers(Markers, EFieldMapMarkerKind::Start), Shelters);

	Options->bShowMapMonsters = bOldShowMonsters;
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
