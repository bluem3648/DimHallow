#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Shop/PlayerWallet.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWalletTest, "gogameso.Shop.Wallet",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWalletTest::RunTest(const FString& Parameters)
{
	const FString Id = TEXT("AutomationWalletTest");
	const FString Slot = UPlayerWallet::MakeSlotName(Id);
	TestEqual(TEXT("Slot named after the player id"), Slot, FString(TEXT("Money_AutomationWalletTest")));
	TestEqual(TEXT("Odd characters are made safe for a file name"), UPlayerWallet::MakeSlotName(TEXT("a:b/c")), FString(TEXT("Money_a_b_c")));
	UGameplayStatics::DeleteGameInSlot(Slot, 0);

	// 세이브가 없으면 시작 금액으로 시작하고 바로 저장합니다.
	UPlayerWallet* Wallet = NewObject<UPlayerWallet>();
	Wallet->Load(Id, 1000);
	TestEqual(TEXT("No save starts at the starting money"), Wallet->GetMoney(), 1000);
	TestTrue(TEXT("Starting money is saved"), UGameplayStatics::DoesSaveGameExist(Slot, 0));

	TestTrue(TEXT("Spending within the money works"), Wallet->TrySpend(300));
	TestFalse(TEXT("Spending over the money fails"), Wallet->TrySpend(5000));
	TestFalse(TEXT("Negative spending fails"), Wallet->TrySpend(-10));
	Wallet->Add(1000);
	Wallet->Add(-50);
	TestEqual(TEXT("Money after spending and a reward"), Wallet->GetMoney(), 1700);

	// 게임을 다시 켠 것처럼 새 지갑으로 같은 계정의 돈을 읽습니다.
	UPlayerWallet* Reloaded = NewObject<UPlayerWallet>();
	Reloaded->Load(Id, 1000);
	TestEqual(TEXT("Money is kept after a restart"), Reloaded->GetMoney(), 1700);

	// 다른 계정은 자기 슬롯을 씁니다.
	const FString OtherId = TEXT("AutomationWalletTestOther");
	UGameplayStatics::DeleteGameInSlot(UPlayerWallet::MakeSlotName(OtherId), 0);
	UPlayerWallet* Other = NewObject<UPlayerWallet>();
	Other->Load(OtherId, 1000);
	TestEqual(TEXT("Another account has its own money"), Other->GetMoney(), 1000);

	// 음수 같은 비정상 값은 시작 금액으로 되돌립니다.
	TestTrue(TEXT("Negative save written"), UPlayerWallet::WriteSave(Slot, -500));
	Reloaded->Load(Id, 1000);
	TestEqual(TEXT("Negative save resets to the starting money"), Reloaded->GetMoney(), 1000);

	// 깨진 파일도 시작 금액으로 되돌립니다.
	const FString Path = FPaths::ProjectSavedDir() / TEXT("SaveGames") / (Slot + TEXT(".sav"));
	TestTrue(TEXT("Save file is in the SaveGames folder"), IFileManager::Get().FileExists(*Path));
	FFileHelper::SaveStringToFile(TEXT("not a save game"), *Path);
	Reloaded->Load(Id, 1000);
	TestEqual(TEXT("Broken save resets to the starting money"), Reloaded->GetMoney(), 1000);

	// 중간에 잘린 파일과, 표식 없이 저장된 다른 형식의 세이브도 시작 금액으로 되돌립니다.
	TestTrue(TEXT("Valid save written"), UPlayerWallet::WriteSave(Slot, 777));
	TArray<uint8> Bytes;
	UGameplayStatics::LoadDataFromSlot(Bytes, Slot, 0);
	Bytes.SetNum(Bytes.Num() / 2);
	UGameplayStatics::SaveDataToSlot(Bytes, Slot, 0);
	Reloaded->Load(Id, 1000);
	TestEqual(TEXT("Cut off save resets to the starting money"), Reloaded->GetMoney(), 1000);
	auto* Plain = Cast<UMoneySaveGame>(UGameplayStatics::CreateSaveGameObject(UMoneySaveGame::StaticClass()));
	Plain->Money = 5;
	UGameplayStatics::SaveGameToSlot(Plain, Slot, 0);
	Reloaded->Load(Id, 1000);
	TestEqual(TEXT("Save of another format resets to the starting money"), Reloaded->GetMoney(), 1000);
	UPlayerWallet* AfterReset = NewObject<UPlayerWallet>();
	AfterReset->Load(Id, 1000);
	TestEqual(TEXT("Reset value is saved"), AfterReset->GetMoney(), 1000);

	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	UGameplayStatics::DeleteGameInSlot(UPlayerWallet::MakeSlotName(OtherId), 0);
	return true;
}
#endif
