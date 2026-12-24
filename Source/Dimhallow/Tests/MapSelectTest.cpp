#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Multiplayer/MultiplayerMapSettings.h"
#include "Shop/RoomBank.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMapSelectTest, "Dimhallow.Shop.MapSelect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMapSelectTest::RunTest(const FString& Parameters)
{
	UMultiplayerMapSettings* Settings = GetMutableDefault<UMultiplayerMapSettings>();
	const TArray<FSelectableMapInfo> OriginalMaps = Settings->SelectableMaps;
	const FString Forest = TEXT("/Game/MapGen/Level/Lv_MapGen_Main");
	TestEqual(TEXT("The forest is the free default map"), Settings->GetDefaultMapPackage(), Forest);

	// 시험용으로 돈 내고 여는 맵을 하나 붙입니다. 끝나면 원래 목록으로 되돌립니다
	const FString Paid = TEXT("/Game/MapGen/Level/Lv_Modules");
	FSelectableMapInfo PaidMap;
	PaidMap.Map = TSoftObjectPtr<UWorld>(FSoftObjectPath(Paid + TEXT(".Lv_Modules")));
	PaidMap.UnlockPrice = 500;
	Settings->SelectableMaps.Add(PaidMap);

	const auto Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	ARoomBank* Bank = ARoomBank::Get(World);
	if (TestNotNull(TEXT("Bank"), Bank))
	{
		Bank->TrySpend(Bank->GetMoney());
		Bank->AddMoney(100);
		TestEqual(TEXT("Nothing picked goes to the forest"), Bank->GetSelectedMap(), Forest);
		TestTrue(TEXT("Free map is open"), Bank->IsMapUnlocked(Forest));
		TestFalse(TEXT("Paid map starts locked"), Bank->IsMapUnlocked(Paid));
		TestFalse(TEXT("A map off the list is never open"), Bank->IsMapUnlocked(TEXT("/Game/Nowhere")));
		TestFalse(TEXT("A locked map cannot be picked"), Bank->TrySelectMap(Paid));
		TestFalse(TEXT("Cannot unlock without the money"), Bank->TryUnlockMap(Paid));
		TestEqual(TEXT("A failed unlock takes nothing"), Bank->GetMoney(), 100);
		TestFalse(TEXT("A map off the list cannot be unlocked"), Bank->TryUnlockMap(TEXT("/Game/Nowhere")));

		Bank->AddMoney(500);
		TestTrue(TEXT("Unlock with enough money"), Bank->TryUnlockMap(Paid));
		TestEqual(TEXT("Unlocking takes the price"), Bank->GetMoney(), 100);
		TestFalse(TEXT("An open map is not paid for twice"), Bank->TryUnlockMap(Paid));
		TestEqual(TEXT("Second unlock takes nothing"), Bank->GetMoney(), 100);
		TestTrue(TEXT("The unlocked map can be picked"), Bank->TrySelectMap(Paid));
		TestEqual(TEXT("The pick is the next map"), Bank->GetSelectedMap(), Paid);
		TestTrue(TEXT("Picking the free map again"), Bank->TrySelectMap(Forest));
		TestEqual(TEXT("The free map is the next map again"), Bank->GetSelectedMap(), Forest);
		Bank->TrySelectMap(Paid);

		// 고른 맵이 목록에서 빠지면 기본 맵으로 갑니다
		Settings->SelectableMaps = OriginalMaps;
		TestEqual(TEXT("A pick taken off the list falls back to the forest"), Bank->GetSelectedMap(), Forest);
		Settings->SelectableMaps.Add(PaidMap);
		TestEqual(TEXT("Back on the list, the pick counts again"), Bank->GetSelectedMap(), Paid);
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);

	// 세이브: 연 맵과 고른 맵이 저장되고, 다시 불러오면 그대로 돌아오며, 판 도중 바뀐 것은 되돌아갑니다
	const FString Slot = TEXT("Room_MapSelectTest");
	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	TestTrue(TEXT("Save written"), URoomSaveSubsystem::WriteSave(Slot, 50, {}, { Paid }, Paid));
	URoomLedger* Ledger = NewObject<URoomLedger>();
	if (TestTrue(TEXT("Save loads"), Ledger->Load(Slot)))
	{
		TestTrue(TEXT("Unlocked maps come back"), Ledger->UnlockedMaps.Num() == 1 && Ledger->UnlockedMaps[0] == Paid);
		TestEqual(TEXT("Picked map comes back"), Ledger->SelectedMap, Paid);
		Ledger->UnlockedMaps.Reset();
		Ledger->SelectedMap = Forest;
		Ledger->Revert();
		TestTrue(TEXT("Revert restores the unlocks"), Ledger->UnlockedMaps.Contains(Paid));
		TestEqual(TEXT("Revert restores the pick"), Ledger->SelectedMap, Paid);
		Ledger->SelectedMap = Forest;
		Ledger->Commit();
		TestEqual(TEXT("Commit writes the pick"), URoomSaveSubsystem::ReadSave(Slot)->SelectedMap, Forest);
	}
	UGameplayStatics::DeleteGameInSlot(Slot, 0);

	Settings->SelectableMaps = OriginalMaps;
	return true;
}
#endif
