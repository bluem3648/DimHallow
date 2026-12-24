#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Interaction/GeneratorActor.h"
#include "Interaction/KeycardDispenserActor.h"
#include "Items/BatteryItem.h"
#include "Items/KeycardItem.h"
#include "Match/RepairGeneratorsMission.h"
#include "Match/RoundState.h"
#include "Match/SubMission.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionTest, "Dimhallow.Match.Commission",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCommissionTest::RunTest(const FString& Parameters)
{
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

	ADimhallowCharacter* Character = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	APlayerController* PC = World->SpawnActor<APlayerController>();
	PC->Possess(Character);
	ARoundState* Round = World->SpawnActor<ARoundState>();
	Round->Quota = 1000;
	AKeycardDispenserActor* Dispenser = World->SpawnActor<AKeycardDispenserActor>(AKeycardDispenserActor::StaticClass(), FVector(-500, 0, 0), FRotator::ZeroRotator, Spawn);
	TestNull(TEXT("No keycard before anything is earned"), Dispenser->PrintKeycard());

	// 발전기 두 대: 하나는 이미 켜져 있고, 하나는 배터리도 없습니다
	AGeneratorActor* Running = World->SpawnActor<AGeneratorActor>(AGeneratorActor::StaticClass(), FVector(2000, 0, 0), FRotator::ZeroRotator, Spawn);
	AGeneratorActor* Dead = World->SpawnActor<AGeneratorActor>(AGeneratorActor::StaticClass(), FVector(3000, 0, 0), FRotator::ZeroRotator, Spawn);
	Running->DebugInstallBattery();
	Running->DebugSetProgress(1.0f);

	// 의뢰 목록: 설정의 의뢰가 모두(5개보다 적으면 전부) 수주 전 상태로 올라옵니다
	Round->StartSubMissions();
	TestEqual(TEXT("Every commission in the list is offered"), Round->SubMissions.Num(), 2);
	const int32 GeneratorIndex = Round->OfferedSubMissions.IndexOfByPredicate([](const USubMission* Mission) { return Mission && Mission->IsA<URepairGeneratorsMission>(); });
	const int32 SellIndex = Round->OfferedSubMissions.IndexOfByPredicate([](const USubMission* Mission) { return Mission && Mission->IsA<USellValuablesMission>(); });
	if (!TestTrue(TEXT("Both commissions are on the list"), GeneratorIndex != INDEX_NONE && SellIndex != INDEX_NONE)) return false;
	TestEqual(TEXT("The generator commission counts the map's generators"), Round->SubMissions[GeneratorIndex].Target, 2);
	TestEqual(TEXT("Nothing is taken yet"), Round->ActiveSubMission, static_cast<int32>(INDEX_NONE));
	TestFalse(TEXT("Generators stay off the map until the commission is taken"), Round->bGeneratorsOnMap);
	USubMission::Notify(World, SubMissionEvents::ItemSold, nullptr, 3);
	TestEqual(TEXT("A commission not taken counts nothing"), Round->SubMissions[SellIndex].Progress, 0);

	// 발전기 의뢰를 받으면: 지도에 발전기, 모자란 배터리가 도착(리프트 없는 맵은 사람 앞), 이미 켜진 것은 바로 침
	TestTrue(TEXT("The generator commission is taken"), Round->AcceptSubMission(GeneratorIndex));
	TestEqual(TEXT("It is the one in progress"), Round->ActiveSubMission, GeneratorIndex);
	TestTrue(TEXT("Generators show on the map"), Round->bGeneratorsOnMap);
	TestEqual(TEXT("The running generator already counts"), Round->SubMissions[GeneratorIndex].Progress, 1);
	int32 Batteries = 0;
	for (TActorIterator<ABatteryItem> It(World); It; ++It) ++Batteries;
	TestEqual(TEXT("One battery for the generator without one"), Batteries, 1);
	TestFalse(TEXT("Only one commission at a time"), Round->AcceptSubMission(SellIndex));
	Running->DebugSetProgress(1.0f);
	TestEqual(TEXT("A generator reporting again is not counted twice"), Round->SubMissions[GeneratorIndex].Progress, 1);

	// 남은 발전기를 켜면 의뢰가 끝나고 보상이 할당량에 들어갑니다
	Dead->DebugInstallBattery();
	Dead->DebugSetProgress(1.0f);
	TestTrue(TEXT("The generator commission is done"), Round->SubMissions[GeneratorIndex].IsDone());
	TestEqual(TEXT("Its reward counts towards the quota"), Round->QuotaProgress, GetDefault<URepairGeneratorsMission>()->Reward);
	TestEqual(TEXT("Its reward goes into the room money at once"), Round->EarnedPaid, GetDefault<URepairGeneratorsMission>()->Reward);
	// 보상 300은 할당량의 5분의 1(200)을 넘으므로, 할당량이 남아 있어도 키카드가 준비됩니다
	TestEqual(TEXT("A fifth of the quota readies the keycard at the dispenser"), Round->KeycardState, EKeycardState::Ready);
	TestFalse(TEXT("The quota itself is still open"), Round->IsQuotaMet());
	TestEqual(TEXT("Nothing in progress after it is done"), Round->ActiveSubMission, static_cast<int32>(INDEX_NONE));
	TestFalse(TEXT("A done commission cannot be taken again"), Round->AcceptSubMission(GeneratorIndex));

	// 다른 의뢰를 받았다가 포기하면 다시 받을 수 없습니다
	TestTrue(TEXT("The next commission can be taken"), Round->AcceptSubMission(SellIndex));
	USubMission::Notify(World, SubMissionEvents::ItemSold, nullptr, 1);
	TestEqual(TEXT("The taken commission counts"), Round->SubMissions[SellIndex].Progress, 1);
	TestTrue(TEXT("It can be given up"), Round->AbandonSubMission());
	TestEqual(TEXT("It is marked given up"), Round->SubMissions[SellIndex].State, ESubMissionState::Abandoned);
	TestEqual(TEXT("Nothing in progress after giving up"), Round->ActiveSubMission, static_cast<int32>(INDEX_NONE));
	TestFalse(TEXT("A given up commission cannot be taken again"), Round->AcceptSubMission(SellIndex));
	TestFalse(TEXT("Nothing left to give up"), Round->AbandonSubMission());

	// 키카드 발권기: 버튼을 누르면 받침에 한 장 나옵니다
	int32 Cards = 0;
	for (TActorIterator<AKeycardItem> It(World); It; ++It) ++Cards;
	TestEqual(TEXT("Nothing is printed on its own"), Cards, 0);
	const AKeycardItem* Card = Dispenser->PrintKeycard();
	if (TestNotNull(TEXT("The dispenser prints the keycard"), Card))
		TestTrue(TEXT("The card lies on the tray"), FVector::Dist(Card->GetActorLocation(), Dispenser->GetActorTransform().TransformPosition(FVector(25, 0, 74))) < 15.0);
	TestEqual(TEXT("The keycard is delivered"), Round->KeycardState, EKeycardState::Delivered);
	TestNull(TEXT("Only one keycard per round"), Dispenser->PrintKeycard());

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
