#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Interaction/LandfillPitActor.h"
#include "Inventory/InventoryComponent.h"
#include "Items/WasteItem.h"
#include "Match/DumpWasteMission.h"
#include "Match/RoundState.h"
#include "Match/SubMission.h"
#include "Shop/ShopRules.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLandfillTest, "Dimhallow.Match.Landfill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLandfillTest::RunTest(const FString& Parameters)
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
	Round->Quota = 5000;

	// 폐기물은 팔 수 없고, 판이 끝나도 남지 않습니다
	ASmallWasteItem* Probe = World->SpawnActor<ASmallWasteItem>(ASmallWasteItem::StaticClass(), FVector(0, 0, -900), FRotator::ZeroRotator, Spawn);
	TestEqual(TEXT("Waste sells for nothing"), FShopRules::GetSellPrice(Probe), 0);
	Probe->Destroy();

	// 매립지가 없으면 폐기물 의뢰는 나오지 않습니다
	Round->StartSubMissions();
	TestFalse(TEXT("No landfill, no waste commission"), Round->OfferedSubMissions.ContainsByPredicate([](const USubMission* M) { return M && M->IsA<UDumpWasteMission>(); }));
	Round->OfferedSubMissions.Reset();
	Round->SubMissions.Reset();

	ALandfillPitActor* Pit = World->SpawnActor<ALandfillPitActor>(ALandfillPitActor::StaticClass(), FVector(5000, 0, 0), FRotator::ZeroRotator, Spawn);
	Round->StartSubMissions();
	const int32 Normal = Round->OfferedSubMissions.IndexOfByPredicate([](const USubMission* M) { return M && M->IsA<UDumpWasteNormalMission>(); });
	if (!TestTrue(TEXT("With a landfill the waste commissions are offered"), Normal != INDEX_NONE)) return false;
	const UDumpWasteMission* Mission = Cast<UDumpWasteMission>(Round->OfferedSubMissions[Normal]);
	TestEqual(TEXT("Normal asks for two sacks and a drum"), Round->SubMissions[Normal].Target, 3);
	TestEqual(TEXT("The reward follows from the counts"), Mission->Reward, 2 * Mission->SmallReward + Mission->HeavyReward + Mission->BonusReward);
	const UDumpWasteMission* Hard = Cast<UDumpWasteMission>(*Round->OfferedSubMissions.FindByPredicate([](const USubMission* M) { return M && M->IsA<UDumpWasteHardMission>(); }));
	TestTrue(TEXT("Hard pays more than normal"), Hard && Hard->Reward > Mission->Reward);

	// 수주하면 지도에 매립지가 뜨고 폐기물이 옵니다(리프트 없는 맵은 사람 앞)
	TestTrue(TEXT("The normal waste commission is taken"), Round->AcceptSubMission(Normal));
	TestTrue(TEXT("The landfill shows on the map"), Round->bLandfillOnMap);
	TArray<ASmallWasteItem*> Sacks;
	TArray<AHeavyWasteItem*> Drums;
	for (TActorIterator<ASmallWasteItem> It(World); It; ++It) Sacks.Add(*It);
	for (TActorIterator<AHeavyWasteItem> It(World); It; ++It) Drums.Add(*It);
	TestEqual(TEXT("Two sacks arrive"), Sacks.Num(), 2);
	if (!TestEqual(TEXT("One drum arrives"), Drums.Num(), 1)) return false;

	// 드럼통은 배터리처럼 두 팔로 안고 느려집니다
	UInventoryComponent* Inventory = Character->FindComponentByClass<UInventoryComponent>();
	TestTrue(TEXT("The drum is picked up"), Inventory->TryAddItem(Drums[0]) != INDEX_NONE);
	TestTrue(TEXT("The drum goes straight into both arms"), Inventory->GetEquippedItem() == Drums[0] && Inventory->IsHoldingHeavyItem());
	TestTrue(TEXT("Carrying the drum slows the holder"), Character->GetCarryMoveSpeed() > 0.0f);
	// 들고 있는 동안은 구덩이 위에 있어도 묻히지 않습니다
	Drums[0]->SetActorLocation(Pit->GetActorLocation() + FVector(0, 0, 100));
	TestFalse(TEXT("Held waste is not buried"), Pit->TryBury(Drums[0]));
	// 시험 맵에는 바닥이 없어 내려놓기 대신 손에서 뺍니다
	Inventory->RemoveItem(Drums[0]);
	Drums[0]->OnDropped(Pit->GetActorLocation() + FVector(0, -300, 60));
	TestFalse(TEXT("The drum left the arms"), Inventory->IsHoldingHeavyItem());

	// 구덩이 밖의 폐기물은 묻히지 않고, 안에 놓이면 묻혀서 하나씩 셉니다
	Sacks[0]->SetActorLocation(Pit->GetActorLocation() + FVector(3000, 0, 50));
	TestFalse(TEXT("Waste outside the hollow stays"), Pit->TryBury(Sacks[0]));
	Sacks[0]->SetActorLocation(Pit->GetActorLocation() + FVector(100, 200, 60));
	TestTrue(TEXT("A sack in the hollow is buried"), Pit->TryBury(Sacks[0]));
	TestEqual(TEXT("It counts once"), Round->SubMissions[Normal].Progress, 1);
	// 자루를 맡은 수보다 더 버려도 드럼통 대신 세지 않습니다
	ASmallWasteItem* Extra = World->SpawnActor<ASmallWasteItem>(ASmallWasteItem::StaticClass(), Pit->GetActorLocation() + FVector(0, 0, 60), FRotator::ZeroRotator, Spawn);
	Sacks[1]->SetActorLocation(Pit->GetActorLocation() + FVector(-200, 0, 60));
	Pit->TryBury(Sacks[1]);
	Pit->TryBury(Extra);
	TestEqual(TEXT("Extra sacks do not stand in for the drum"), Round->SubMissions[Normal].Progress, 2);
	TestFalse(TEXT("Not done without the drum"), Round->SubMissions[Normal].IsDone());

	Drums[0]->SetActorLocation(Pit->GetActorLocation() + FVector(0, -300, 60));
	TestTrue(TEXT("The drum is buried"), Pit->TryBury(Drums[0]));
	TestTrue(TEXT("The commission is done"), Round->SubMissions[Normal].IsDone());
	TestEqual(TEXT("Its reward goes into the room at once"), Round->EarnedPaid, Mission->Reward);
	TestFalse(TEXT("The landfill leaves the map when it is done"), Round->bLandfillOnMap);
	int32 Left = 0;
	for (TActorIterator<AWasteItem> It(World); It; ++It) if (IsValid(*It)) ++Left;
	TestEqual(TEXT("Buried waste is gone"), Left, 0);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
