#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Shop/ShopRules.h"
#include "Shop/ShopSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FQuotaTest, "Dimhallow.Shop.Quota",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FQuotaTest::RunTest(const FString& Parameters)
{
	// 할당량은 인원수와 상관없이 클리어할 때마다 오릅니다
	const UShopSettings* Settings = UShopSettings::Get();
	TestEqual(TEXT("First round uses the first quota"), FShopRules::GetQuota(0), Settings->FirstQuota);
	TestEqual(TEXT("Each clear raises the quota"), FShopRules::GetQuota(2), Settings->FirstQuota + 2 * Settings->QuotaIncrease);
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
	return true;
}
#endif
