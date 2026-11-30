#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Shop/RoomBank.h"
#include "Shop/ShopSettings.h"
#include "Items/ItemBase.h"
#include "Match/RoundState.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoomBankTest, "Dimhallow.Shop.RoomBank",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRoomBankTest::RunTest(const FString& Parameters)
{
	UClass* Medkit = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_Medkit.BP_Item_Medkit_C"));
	if (!TestNotNull(TEXT("Medkit class"), Medkit)) return false;

	// 실제 슬롯(Room_1~3)은 건드리지 않도록 테스트 전용 슬롯을 씁니다.
	const FString Slot = TEXT("Room_AutomationTest");
	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	TestEqual(TEXT("Slot names count from 1"), URoomSaveSubsystem::MakeSlotName(0), FString(TEXT("Room_1")));
	TestFalse(TEXT("A slot out of range is empty"), URoomSaveSubsystem::ReadSlotInfo(URoomSaveSubsystem::NumSlots).bUsed);
	TestNull(TEXT("Missing save reads as nothing"), URoomSaveSubsystem::ReadSave(Slot));

	// 쓰고 읽기: 돈, 구매 아이템, 저장 시각이 그대로 돌아옵니다.
	TestTrue(TEXT("Save written"), URoomSaveSubsystem::WriteSave(Slot, 1240, { { Medkit, 2 } }));
	const URoomSaveGame* Saved = URoomSaveSubsystem::ReadSave(Slot);
	if (!TestNotNull(TEXT("Save read back"), Saved)) return false;
	TestEqual(TEXT("Money read back"), Saved->Money, 1240);
	const TArray<FPurchasedItem> Items = URoomSaveSubsystem::ReadPurchases(*Saved);
	TestTrue(TEXT("Bought items read back"), Items.Num() == 1 && Items[0].ItemClass == Medkit && Items[0].Count == 2);
	TestTrue(TEXT("Save time is recent"), (FDateTime::UtcNow() - Saved->SavedAt).GetTotalMinutes() < 5.0);

	// 기록: 판 도중 바뀐 것은 Revert로 버리고, Commit 때만 파일에 남습니다.
	URoomLedger* Ledger = NewObject<URoomLedger>();
	TestTrue(TEXT("Ledger loads the save"), Ledger->Load(Slot));
	TestEqual(TEXT("Ledger money"), Ledger->Money, 1240);
	Ledger->Money = 100;
	Ledger->Revert();
	TestEqual(TEXT("Revert goes back to the saved money"), Ledger->Money, 1240);
	Ledger->Money = 900;
	Ledger->Commit();
	TestEqual(TEXT("Commit writes the file"), URoomSaveSubsystem::ReadSave(Slot)->Money, 900);
	Ledger->Money = 5;
	Ledger->Revert();
	TestEqual(TEXT("Revert after a commit keeps the committed money"), Ledger->Money, 900);

	// 깨진 파일은 읽지 않고, 기록도 바뀌지 않습니다.
	TArray<uint8> Bytes;
	UGameplayStatics::LoadDataFromSlot(Bytes, Slot, 0);
	Bytes.Last() ^= 0xFF;
	UGameplayStatics::SaveDataToSlot(Bytes, Slot, 0);
	TestNull(TEXT("Broken save reads as nothing"), URoomSaveSubsystem::ReadSave(Slot));
	TestFalse(TEXT("Broken save does not load"), Ledger->Load(Slot));
	TestEqual(TEXT("Failed load changes nothing"), Ledger->Money, 900);
	Ledger->Reset(500, FString());
	TestTrue(TEXT("Reset starts over"), Ledger->Money == 500 && Ledger->Purchases.IsEmpty());
	UGameplayStatics::DeleteGameInSlot(Slot, 0);

	// 금고: 서버만 바꾸고, 판이 진행 중일 때는 저장하지 않습니다.
	const auto Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	ARoomBank* Bank = ARoomBank::Get(World);
	if (!TestNotNull(TEXT("Bank made on first use"), Bank)) return false;
	TestEqual(TEXT("The same bank is found again"), ARoomBank::Get(World), Bank);
	TestEqual(TEXT("Bank starts with the starting money"), Bank->GetMoney(), UShopSettings::Get()->StartingMoney);
	Bank->GetLedger()->Reset(300, Slot);
	Bank->PullFromLedger();
	TestFalse(TEXT("Cannot spend a negative amount"), Bank->TrySpend(-5));
	Bank->AddMoney(-50);
	TestEqual(TEXT("Adding a negative amount does nothing"), Bank->GetMoney(), 300);
	Bank->AddMoney(MAX_int32);
	TestEqual(TEXT("Money does not overflow"), Bank->GetMoney(), MAX_int32);
	TestTrue(TEXT("Spend in the lobby"), Bank->TrySpend(MAX_int32 - 200));
	TestEqual(TEXT("Lobby changes are saved at once"), URoomSaveSubsystem::ReadSave(Slot)->Money, 200);
	Bank->AddPurchase(Medkit, 2);
	TestFalse(TEXT("Cannot sell back more than the team has"), Bank->RemovePurchase(Medkit, 3));
	TestTrue(TEXT("Sell back one"), Bank->RemovePurchase(Medkit, 1));
	TestEqual(TEXT("One left"), Bank->GetPurchaseCount(Medkit), 1);

	World->SpawnActor<ARoundState>();
	Bank->AddMoney(70);
	TestEqual(TEXT("Round changes show at once"), Bank->GetMoney(), 270);
	TestEqual(TEXT("Round changes are not saved"), URoomSaveSubsystem::ReadSave(Slot)->Money, 200);
	Bank->Commit();
	TestEqual(TEXT("Settling saves them"), URoomSaveSubsystem::ReadSave(Slot)->Money, 270);

	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
