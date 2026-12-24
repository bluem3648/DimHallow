#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Interaction/RitualAltarActor.h"
#include "Inventory/InventoryComponent.h"
#include "Items/OfferingItem.h"
#include "Match/RitualMission.h"
#include "Match/RoundState.h"
#include "Match/SubMission.h"
#include "Shop/ShopRules.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRitualTest, "Dimhallow.Match.Ritual",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRitualTest::RunTest(const FString& Parameters)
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

	// 재물은 팔 수 없습니다
	AOfferingItem* Probe = World->SpawnActor<AOfferingItem>(AOfferingItem::StaticClass(), FVector(0, 0, -900), FRotator::ZeroRotator, Spawn);
	TestEqual(TEXT("The offering sells for nothing"), FShopRules::GetSellPrice(Probe), 0);
	Probe->Destroy();

	// 제단이 없으면 의식 의뢰는 나오지 않습니다
	Round->StartSubMissions();
	TestFalse(TEXT("No altar, no ritual commission"), Round->OfferedSubMissions.ContainsByPredicate([](const USubMission* M) { return M && M->IsA<URitualMission>(); }));
	Round->OfferedSubMissions.Reset();
	Round->SubMissions.Reset();

	ARitualAltarActor* Altar = World->SpawnActor<ARitualAltarActor>(ARitualAltarActor::StaticClass(), FVector(150, 0, 44), FRotator::ZeroRotator, Spawn);
	Round->StartSubMissions();
	const int32 Index = Round->OfferedSubMissions.IndexOfByPredicate([](const USubMission* M) { return M && M->IsA<URitualMission>(); });
	if (!TestTrue(TEXT("With an altar the ritual commission is offered"), Index != INDEX_NONE)) return false;
	TestEqual(TEXT("One ritual to perform"), Round->SubMissions[Index].Target, 1);
	TestEqual(TEXT("It pays 300"), Round->OfferedSubMissions[Index]->Reward, 300);

	// 수주하면 지도에 제단이 뜨고 재물 하나가 옵니다(리프트 없는 맵은 사람 앞)
	TestTrue(TEXT("The ritual commission is taken"), Round->AcceptSubMission(Index));
	TestTrue(TEXT("The altar shows on the map"), Round->bAltarOnMap);
	TArray<AOfferingItem*> Offerings;
	for (TActorIterator<AOfferingItem> It(World); It; ++It) Offerings.Add(*It);
	if (!TestEqual(TEXT("One offering arrives"), Offerings.Num(), 1)) return false;

	// 재물이 없으면 의식을 시작할 수 없습니다
	TestFalse(TEXT("No ritual before the offering"), Altar->StartChantOnServer(Character));
	TestFalse(TEXT("Empty arms lay nothing on the altar"), Altar->PlaceOffering(Character));

	// 재물은 두 팔로 안고 느려집니다
	UInventoryComponent* Inventory = Character->FindComponentByClass<UInventoryComponent>();
	TestTrue(TEXT("The offering is picked up"), Inventory->TryAddItem(Offerings[0]) != INDEX_NONE);
	TestTrue(TEXT("It goes straight into both arms"), Inventory->GetEquippedItem() == Offerings[0] && Inventory->IsHoldingHeavyItem());
	TestTrue(TEXT("Carrying it slows the holder"), Character->GetCarryMoveSpeed() > 0.0f);
	bool bActionable = false;
	Altar->GetPromptFor(Character, bActionable);
	TestTrue(TEXT("The altar offers to take it"), bActionable);

	// 제단에 올리면 손에서 사라지고 제단 위에 놓입니다
	TestTrue(TEXT("The offering is laid on the altar"), Altar->PlaceOffering(Character));
	TestTrue(TEXT("The altar has the offering"), Altar->HasOffering());
	TestFalse(TEXT("The arms are free again"), Inventory->IsHoldingHeavyItem());
	TestFalse(TEXT("The carried offering is gone"), IsValid(Offerings[0]));

	// 멀리서는 의식을 치를 수 없고, 가까이서는 됩니다
	Character->SetActorLocation(FVector(2000, 0, 100));
	TestFalse(TEXT("Too far to perform the ritual"), Altar->StartChantOnServer(Character));
	Character->SetActorLocation(FVector(0, 0, 100));
	TestTrue(TEXT("The ritual starts"), Altar->StartChantOnServer(Character));
	TestTrue(TEXT("The candles burn and the chant carries"), Altar->IsChanting());

	// 손을 떼도 한 만큼은 남습니다
	Altar->DebugAdvance(10.0f);
	Altar->StopChantOnServer(Character);
	TestFalse(TEXT("Letting go stops the chant"), Altar->IsChanting());
	TestTrue(TEXT("What was done stays"), FMath::IsNearlyEqual(Altar->GetProgress(), 0.5f, 0.01f));
	TestFalse(TEXT("Not finished halfway"), Round->SubMissions[Index].IsDone());

	// 끝까지 하면 의뢰가 끝나고 보상이 방 금고에 들어갑니다
	TestTrue(TEXT("The ritual goes on"), Altar->StartChantOnServer(Character));
	Altar->DebugAdvance(10.0f);
	TestTrue(TEXT("The ritual is done"), Altar->IsDone());
	TestFalse(TEXT("Nobody chants after it is done"), Altar->IsChanting());
	TestTrue(TEXT("The commission is done"), Round->SubMissions[Index].IsDone());
	TestEqual(TEXT("Its reward goes into the room at once"), Round->EarnedPaid, 300);
	TestFalse(TEXT("The altar leaves the map when it is done"), Round->bAltarOnMap);
	TestFalse(TEXT("A finished altar cannot be performed again"), Altar->StartChantOnServer(Character));

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
