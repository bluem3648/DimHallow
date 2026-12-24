#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Sound/SoundWave.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionSoundsTest, "Dimhallow.Interaction.CommissionSounds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// 의뢰·카트·아이템 물리에 쓰는 소리가 모두 있고, 이어지는 소리만 반복으로 되어 있는지 봅니다
bool FCommissionSoundsTest::RunTest(const FString& Parameters)
{
	const TCHAR* Names[] = { TEXT("Interaction/Ritual_ChantLoop"), TEXT("Interaction/Cart_RollLoop"), TEXT("Items/Heavy_DragLoop"), TEXT("Items/Item_LandLight"),
		TEXT("Items/Item_LandHeavy"), TEXT("Interaction/Ritual_PlaceOffering"), TEXT("Items/Waste_SackDrop"), TEXT("Interaction/Cart_Bump"), TEXT("UI/Commission_Bell"),
		TEXT("Interaction/Ritual_CandleIgnite"), TEXT("Interaction/Ritual_FinishBell"), TEXT("Interaction/Landfill_Bury"), TEXT("Items/Offering_Drop"),
		TEXT("Interaction/Keycard_Print"), TEXT("Interaction/Revive_Switch"), TEXT("Interaction/Lift_Place"), TEXT("Interaction/Lift_Reject"), TEXT("Interaction/Lift_Delivery") };
	for (const TCHAR* Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Audio/%s.%s"), Name, *FPaths::GetCleanFilename(Name));
		const USoundWave* Wave = LoadObject<USoundWave>(nullptr, *Path);
		if (!TestNotNull(*Path, Wave)) continue;
		// 멀리서 시작된 반복 소리도 다가가면 들려야 합니다
		if (Wave->bLooping) TestEqual(*(Path + TEXT(" keeps going out of earshot")), Wave->VirtualizationMode, EVirtualizationMode::PlayWhenSilent);
		TestEqual(*(Path + TEXT(" loops only if it is a loop")), static_cast<bool>(Wave->bLooping), Path.Contains(TEXT("Loop")));
	}
	return true;
}
#endif
