#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Interaction/KeycardDispenserActor.h"
#include "Kismet/GameplayStatics.h"
#include "Match/RoundState.h"
#include "Shop/RoomBank.h"
#include "Shop/ShopRules.h"
#include "Shop/ShopSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuotaTest, "Dimhallow.Shop.Quota",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuotaTest::RunTest(const FString& Parameters)
{
	// 할당량은 인원수와 상관없이 하나를 채울 때마다 정해진 범위에서 무작위로 오릅니다
	const UShopSettings* Settings = UShopSettings::Get();
	TestEqual(TEXT("First round uses the first quota"), FShopRules::GetQuota(0), Settings->FirstQuota);
	TestEqual(TEXT("Growth is added on top"), FShopRules::GetQuota(520), Settings->FirstQuota + 520);
	TestTrue(TEXT("Grows by 250 to 400"), Settings->QuotaIncreaseMin == 250 && Settings->QuotaIncreaseMax == 400);
	TSet<int32> Rolls;
	bool bInRange = true;
	for (int32 Try = 0; Try < 500; ++Try)
	{
		const int32 Roll = FShopRules::RollQuotaIncrease();
		bInRange &= Roll >= Settings->QuotaIncreaseMin && Roll <= Settings->QuotaIncreaseMax && Roll % 10 == 0;
		Rolls.Add(Roll);
	}
	TestTrue(TEXT("Every increase is a multiple of 10 within the range"), bInRange);
	TestTrue(TEXT("The increase varies"), Rolls.Num() > 5);
	TestEqual(TEXT("A broken count never lowers it"), FShopRules::GetQuota(-3), Settings->FirstQuota);

	// 할당량 50에 100을 팔면 할당량은 50에서 멈춥니다(돈 100은 따로 전부 방 돈에 들어갑니다)
	int32 Progress = 0;
	TestEqual(TEXT("Only what fits counts"), FShopRules::CountTowardsQuota(100, 50, Progress), 50);
	TestEqual(TEXT("Quota is filled to the top"), Progress, 50);
	TestEqual(TEXT("A filled quota counts nothing more"), FShopRules::CountTowardsQuota(30, 50, Progress), 0);
	Progress = 10;
	TestEqual(TEXT("Under the quota it all counts"), FShopRules::CountTowardsQuota(20, 50, Progress), 20);
	TestEqual(TEXT("And it adds up"), Progress, 30);
	TestEqual(TEXT("Nothing earned is nothing"), FShopRules::CountTowardsQuota(0, 50, Progress), 0);

	TestEqual(TEXT("The keycard needs a fifth of the quota"), FShopRules::GetKeycardTarget(1000), 200);
	TestEqual(TEXT("A fifth is rounded up"), FShopRules::GetKeycardTarget(1301), 261);

	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ARoomBank* Bank = ARoomBank::Get(World);
	if (!TestNotNull(TEXT("Room bank"), Bank)) return false;

	// 키카드: 이번 판에 번 돈만 봅니다. 앞 판에서 쌓은 돈으로는 나오지 않습니다
	ARoundState* Round = World->SpawnActor<ARoundState>();
	Round->Quota = 1000;
	Round->QuotaProgress = 500;
	TestEqual(TEXT("Money from earlier rounds doesn't print the keycard"), Round->GetKeycardMoneyLeft(), 200);
	Round->AddQuotaProgress(150);
	TestEqual(TEXT("Less than a fifth isn't enough"), Round->GetKeycardMoneyLeft(), 50);
	Round->AddQuotaProgress(50);
	TestEqual(TEXT("A fifth earned this round is"), Round->GetKeycardMoneyLeft(), 0);
	TestFalse(TEXT("The quota itself isn't filled yet"), Round->IsQuotaMet());
	// 마지막 판에 모자랄 때만 "지금 나가면 방이 초기화됩니다"라고 알립니다
	TestFalse(TEXT("No warning while rounds are left"), Round->WouldLeavingWipeRoom());
	Round->QuotaRound = UShopSettings::Get()->QuotaRounds;
	TestTrue(TEXT("Leaving the last round short is warned about"), Round->WouldLeavingWipeRoom());
	Round->QuotaProgress = Round->Quota;
	TestFalse(TEXT("No warning once the quota is filled"), Round->WouldLeavingWipeRoom());
	Round->QuotaProgress = 700;
	Round->QuotaRound = 1;
	TestEqual(TEXT("Both rounds' money counts"), Round->QuotaProgress, 700);
	Round->EarnedPaid = 0;
	Round->QuotaProgress = 950;
	Round->AddQuotaProgress(60);
	TestEqual(TEXT("Filling the quota is enough even under a fifth"), Round->GetKeycardMoneyLeft(), 0);

	// 3판에 걸쳐 모으기: 탈출한 판만 쌓이고, 일찍 채워도 3판을 다 쓸 때까지 그대로입니다
	const int32 Quota = Settings->FirstQuota;
	TestTrue(TEXT("First round leaves the quota open"), Bank->FinishQuotaRound(Quota / 2) == EQuotaResult::Ongoing);
	TestEqual(TEXT("A won round's money stays"), Bank->GetQuotaBanked(), Quota / 2);
	TestTrue(TEXT("A lost round leaves it open"), Bank->FinishQuotaRound(INDEX_NONE) == EQuotaResult::Ongoing);
	TestEqual(TEXT("A lost round adds nothing"), Bank->GetQuotaBanked(), Quota / 2);
	TestEqual(TEXT("Both rounds are used up"), Bank->GetQuotaRoundsPlayed(), 2);
	TestTrue(TEXT("Filling it on the last round clears it"), Bank->FinishQuotaRound(Quota) == EQuotaResult::Filled);
	TestEqual(TEXT("One quota filled"), Bank->GetClearedQuotas(), 1);
	const int32 Second = Bank->GetQuota();
	TestTrue(TEXT("The next quota is higher by an amount in the range"), Second >= Quota + Settings->QuotaIncreaseMin && Second <= Quota + Settings->QuotaIncreaseMax);
	TestTrue(TEXT("The next quota starts from nothing"), Bank->GetQuotaBanked() == 0 && Bank->GetQuotaRoundsPlayed() == 0);

	// 첫 판에 채우면: 할당량은 그대로 두고, 다음 판은 시작부터 키카드가 나옵니다. 그 뒤에 져도 채운 것은 남습니다
	TestTrue(TEXT("A quota filled early stays"), Bank->FinishQuotaRound(Second) == EQuotaResult::Ongoing);
	TestEqual(TEXT("It isn't replaced by the next one yet"), Bank->GetQuota(), Second);
	ARoundState* Open = World->SpawnActor<ARoundState>();
	Open->Quota = 1000;
	Open->StartKeycard();
	TestEqual(TEXT("An unfilled quota starts without a keycard"), Open->KeycardState, EKeycardState::Waiting);
	World->SpawnActor<AKeycardDispenserActor>();
	Open->bQuotaFilledBefore = true;
	Open->StartKeycard();
	TestEqual(TEXT("A quota filled earlier starts with the keycard ready"), Open->KeycardState, EKeycardState::Ready);
	TestTrue(TEXT("Losing after filling it keeps it filled"), Bank->FinishQuotaRound(INDEX_NONE) == EQuotaResult::Ongoing);
	TestTrue(TEXT("The next quota starts once the rounds are used up"), Bank->FinishQuotaRound(INDEX_NONE) == EQuotaResult::Filled);
	TestEqual(TEXT("Two quotas filled"), Bank->GetClearedQuotas(), 2);
	EQuotaResult Last = EQuotaResult::Ongoing;
	for (int32 Played = 0; Played < Settings->QuotaRounds; ++Played) Last = Bank->FinishQuotaRound(1);
	TestTrue(TEXT("Escaping every round without filling it still ends the room"), Last == EQuotaResult::Failed);
	TestEqual(TEXT("The room is back to the first quota"), Bank->GetQuota(), Quota);

	// 이어하기: 모은 돈, 쓴 판 수, 오른 할당량이 세이브에 남습니다
	const FString Slot = TEXT("AutomationTest_Quota");
	TestTrue(TEXT("Save written"), URoomSaveSubsystem::WriteSave(Slot, 10, {}, {}, FString(), 1, {}, false, true, 420, 2, 330));
	URoomLedger* Loaded = NewObject<URoomLedger>();
	TestTrue(TEXT("Save read back"), Loaded->Load(Slot));
	TestTrue(TEXT("The quota goes on where it was left"), Loaded->QuotaBanked == 420 && Loaded->QuotaRoundsPlayed == 2 && Loaded->QuotaGrowth == 330);
	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
