#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Multiplayer/GameSettingsWidget.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPushToTalkKeyTest, "Dimhallow.Settings.PushToTalkKey", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPushToTalkKeyTest::RunTest(const FString& Parameters)
{
    // 입력 매핑 에셋의 이동 키와 코드에서 연결한 키를 모두 사용 중으로 찾아야 합니다.
    for (const FKey& Key : { EKeys::W, EKeys::A, EKeys::S, EKeys::D })
        TestEqual(FString::Printf(TEXT("%s is used for moving"), *Key.ToString()), UGameSettingsWidget::FindKeyUse(Key), FString(TEXT("이동")));
    TestEqual(TEXT("E is used for interacting"), UGameSettingsWidget::FindKeyUse(EKeys::E), FString(TEXT("상호작용")));
    TestEqual(TEXT("Left click is used for items"), UGameSettingsWidget::FindKeyUse(EKeys::LeftMouseButton), FString(TEXT("아이템 사용")));
    TestEqual(TEXT("Tab opens the menu"), UGameSettingsWidget::FindKeyUse(EKeys::Tab), FString(TEXT("메뉴")));
    // 기본 말하기 키는 비어 있어야 합니다.
    TestTrue(TEXT("V is free"), UGameSettingsWidget::FindKeyUse(EKeys::V).IsEmpty());
    // 매핑 에셋의 나머지 키는 결과를 로그로 남겨 확인합니다.
    for (const FKey& Key : { EKeys::LeftShift, EKeys::F, EKeys::C, EKeys::SpaceBar, EKeys::Q })
        AddInfo(FString::Printf(TEXT("%s -> '%s'"), *Key.ToString(), *UGameSettingsWidget::FindKeyUse(Key)));
    return true;
}
#endif
