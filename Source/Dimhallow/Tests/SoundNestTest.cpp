#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Inventory/InventoryComponent.h"
#include "Items/PhonographItem.h"
#include "Match/RetrievePhonographMission.h"
#include "Match/RoundState.h"
#include "Match/SubMission.h"
#include "Monster/SoundSeekerMonster.h"
#include "Monster/SoundSeekerNestActor.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Shop/RoomBank.h"
#include "Shop/ShopRules.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSoundNestTest, "Dimhallow.Match.SoundNest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSoundNestTest::RunTest(const FString& Parameters)
{
	UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass) || !TestNotNull(TEXT("Cube"), Cube)) return false;
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->SetGameState(World->SpawnActor<AGameStateBase>());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 바닥 하나와 벽 하나
	auto Block = [&](const FVector& Centre, const FVector& Size)
	{
		AStaticMeshActor* Actor = World->SpawnActorDeferred<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FRotator::ZeroRotator, Centre, Size / 100.0), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		Actor->GetStaticMeshComponent()->SetStaticMesh(Cube);
		Actor->FinishSpawning(FTransform(FRotator::ZeroRotator, Centre, Size / 100.0));
	};
	Block(FVector(0, 0, -50), FVector(4000, 4000, 100));
	Block(FVector(550, 0, 300), FVector(100, 3000, 600));
	Block(FVector(0, 0, 550), FVector(400, 400, 100));

	ADimhallowCharacter* Character = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(-100, 0, 100), FRotator::ZeroRotator, Spawn);
	APlayerController* PC = World->SpawnActor<APlayerController>();
	PC->Possess(Character);
	ARoundState* Round = World->SpawnActor<ARoundState>();
	Round->Quota = 5000;
	auto IsPhonographMission = [](const USubMission* M) { return M && M->IsA<URetrievePhonographMission>(); };

	// 둥지가 없으면 의뢰도 없습니다
	URetrievePhonographMission* Probe = NewObject<URetrievePhonographMission>(Round);
	Probe->Setup(Round, 0);
	TestFalse(TEXT("No nest, no phonograph commission"), Probe->PrepareOffer());

	ASoundSeekerNestActor* Nest = World->SpawnActor<ASoundSeekerNestActor>(ASoundSeekerNestActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
	TestFalse(TEXT("Without a generated map the nest stays empty"), Nest->IsFilled());
	// 벽 자리 셋 가운데 하나는 바위가 없는 허공입니다
	Nest->WallSpots = { FTransform(FRotator(0, 180, 0), FVector(480, -400, 280)), FTransform(FRotator(0, 180, 0), FVector(480, 400, 280)), FTransform(FRotator(0, 180, 0), FVector(-900, 0, 280)) };
	Nest->FloorSpots = { FVector(0, 400, 0), FVector(0, -400, 0), FVector(300, 0, 0) };
	Nest->WallSeekers = 3;
	Nest->FloorSeekers = 1;
	// 장식: 벽에 옆으로 하나, 천장에 하나, 바위가 없는 허공에 하나
	const FQuat Sideways = FRotationMatrix::MakeFromXZ(FVector(-1, 0, 0), FVector(0, 1, 0)).ToQuat(), FromRoof = FRotationMatrix::MakeFromXZ(FVector(0, 0, -1), FVector(0, 1, 0)).ToQuat();
	Nest->DecorationSpots = { FTransform(Sideways, FVector(480, 0, 280)), FTransform(FromRoof, FVector(0, 0, 480)), FTransform(Sideways, FVector(-900, 0, 280)) };
	Nest->HangDecorations();
	TestTrue(TEXT("With a nest the commission can be offered"), Probe->PrepareOffer());
	Nest->FillNest(true);
	// 이 시험 세계는 시작되지 않아서, 소리를 내고 듣는 것들을 직접 시작시킵니다
	for (TActorIterator<ASoundSeekerMonster> It(World); It; ++It) It->DispatchBeginPlay();
	if (Nest->GetPhonograph())
	{
		// 게임에서는 BeginPlay(바닥 물리 시작)가 먼저이고, 둥지가 그다음에 틀어 놓습니다
		Nest->GetPhonograph()->DispatchBeginPlay();
		Nest->GetPhonograph()->PlayUntilTaken();
	}
	APhonographItem* Phonograph = Nest->GetPhonograph();
	if (!TestNotNull(TEXT("The phonograph stands in the nest"), Phonograph)) return false;
	TestTrue(TEXT("It plays by itself"), Phonograph->IsPlaying() && Phonograph->IsPlayingUntilTaken());
	TestFalse(TEXT("It cannot be dragged off by hand while it plays"), Phonograph->CanBeGrabbed());
	TestTrue(TEXT("It can go down the lift"), FShopRules::GetSellPrice(Phonograph) > 0);

	TestEqual(TEXT("Two hang there for show; the spot without rock is passed over"), Nest->Decorations.Num(), 2);
	if (Nest->Decorations.Num() < 2) return false;
	for (const USkeletalMeshComponent* Body : Nest->Decorations)
	{
		TestTrue(TEXT("One for show has a body and blocks nothing"), Body->GetSkeletalMeshAsset() && Body->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		// 메시의 앞은 -Y, 등은 +Z입니다
		TestTrue(TEXT("Its head points the way the spot says"), Body->GetComponentQuat().GetAxisY().Equals(FVector(0, -1, 0), 0.02));
	}
	TestTrue(TEXT("One is on the wall"), Nest->Decorations[0]->GetComponentLocation().Equals(FVector(496, 0, 280), 5.0) && Nest->Decorations[0]->GetComponentQuat().GetAxisZ().X < -0.99);
	TestTrue(TEXT("One hangs from the roof"), Nest->Decorations[1]->GetComponentLocation().Equals(FVector(0, 0, 496), 5.0) && Nest->Decorations[1]->GetComponentQuat().GetAxisZ().Z < -0.99);
	TArray<ASoundSeekerMonster*> OnWall, OnFloor;
	for (TActorIterator<ASoundSeekerMonster> It(World); It; ++It) (It->IsOffGround() ? OnWall : OnFloor).Add(*It);
	TestEqual(TEXT("Two living ones hang on the wall; the spot without rock is passed over"), OnWall.Num(), 2);
	TestEqual(TEXT("One is on the floor"), OnFloor.Num(), 1);
	if (OnWall.Num() == 0 || OnFloor.Num() == 0) return false;
	for (ASoundSeekerMonster* Seeker : OnWall)
	{
		TestTrue(TEXT("It clings to the wall's face"), FMath::IsNearlyEqual(FVector(Seeker->PerchPoint).X, 500.0, 2.0) && FVector(Seeker->PerchNormal).X < -0.99);
		TestTrue(TEXT("The body is up there, off the capsule"), Seeker->GetMesh()->GetComponentLocation().Z > 200.0f);
		TestFalse(TEXT("It takes none of the director's room"), Seeker->CountsTowardCap());
		TestFalse(TEXT("The director leaves it alone"), Seeker->CanRoam());
	}

	// 음악이 흐르는 동안에는 아무 소리도 못 듣습니다
	USoundSourceSubsystem* Sounds = World->GetSubsystem<USoundSourceSubsystem>();
	auto CountHunting = [&]() { int32 Count = 0; for (TActorIterator<ASoundSeekerMonster> It(World); It; ++It) Count += It->bHasGoal; return Count; };
	Sounds->ReportSound(FVector(0, 0, 50), 3000.0f, Character);
	TestEqual(TEXT("Nobody hears a runner while the music plays"), CountHunting(), 0);
	for (ASoundSeekerMonster* Seeker : OnWall) Seeker->UpdateState();
	TestTrue(TEXT("Calm ones stay on the wall"), OnWall[0]->IsOffGround() && OnWall[0]->GetState() == EMonsterState::Calm);

	// 의뢰를 받으면 지도에 표시됩니다
	for (int32 Try = 0; Try < 60 && !Round->OfferedSubMissions.ContainsByPredicate(IsPhonographMission); ++Try)
	{
		Round->OfferedSubMissions.Reset();
		Round->SubMissions.Reset();
		Round->StartSubMissions();
	}
	const int32 Index = Round->OfferedSubMissions.IndexOfByPredicate(IsPhonographMission);
	if (!TestTrue(TEXT("The commission is offered"), Index != INDEX_NONE)) return false;
	TestTrue(TEXT("It is taken"), Round->AcceptSubMission(Index));
	TestTrue(TEXT("The nest shows on the map"), Round->bSoundNestOnMap);

	// 들어 올리면 음악이 끊기고, 조금 뒤 온 둥지가 그 자리로 몰려듭니다
	UInventoryComponent* Inventory = Character->FindComponentByClass<UInventoryComponent>();
	TestTrue(TEXT("The phonograph is picked up"), Inventory->TryAddItem(Phonograph) != INDEX_NONE);
	TestTrue(TEXT("It is carried in both arms"), Inventory->IsHoldingHeavyItem() && Inventory->GetEquippedItem() == Phonograph);
	TestFalse(TEXT("The music stops"), Phonograph->IsPlaying() || Phonograph->IsPlayingUntilTaken());
	TestTrue(TEXT("The nest is about to wake"), World->GetTimerManager().IsTimerActive(Nest->WakeTimer));
	Sounds->ReportSound(FVector(0, 0, 50), 3000.0f, Character);
	OnFloor[0]->UpdateState();
	TestTrue(TEXT("Nobody hunts yet, not even with a runner beside them"), CountHunting() == 0 && OnFloor[0]->GetState() == EMonsterState::Calm);
	Nest->WakeNest();
	TestEqual(TEXT("The whole nest is roused"), CountHunting(), 3);
	OnWall[0]->UpdateState();
	TestTrue(TEXT("One on the wall lets go"), OnWall[0]->Perch == ESoundSeekerPerch::Dropping);
	TestEqual(TEXT("The ones for show stay where they are"), Nest->Decorations.Num(), 2);

	// 감으면 다시 잠재웁니다. 감는 동안은 지켜 주지 않습니다
	Phonograph->StartUse();
	TestTrue(TEXT("It can be wound in the arms"), Phonograph->IsWinding() && !Phonograph->IsPlaying());
	Phonograph->WindStartTime -= 2.0;
	Phonograph->StopUse();
	TestTrue(TEXT("Letting go plays it"), Phonograph->IsPlaying() && !Phonograph->IsPlayingUntilTaken());
	OnFloor[0]->UpdateState();
	TestTrue(TEXT("The music calms them again"), OnFloor[0]->GetState() == EMonsterState::Calm && !OnFloor[0]->bHasGoal);
	Phonograph->PlayStartTime -= 1000.0;
	Phonograph->Tick(0.1f);
	TestFalse(TEXT("It runs down this time"), Phonograph->IsPlaying());

	// 판이 끝나도 가질 수 없고, 리프트로 내려보내면 의뢰가 끝납니다
	TestFalse(TEXT("It is not kept between rounds"), FShopRules::CaptureLoadout(Character).ContainsByPredicate([](const FSavedItem& Item) { return Item.ItemClass.Contains(TEXT("Phonograph")); }));
	TestFalse(TEXT("Not done yet"), Round->SubMissions[Index].IsDone());
	const int32 Before = Round->EarnedPaid;
	USubMission::Notify(World, SubMissionEvents::PhonographSent, Phonograph);
	TestTrue(TEXT("Sending it down finishes the commission"), Round->SubMissions[Index].IsDone());
	TestEqual(TEXT("It pays 400"), Round->EarnedPaid - Before, 400);
	TestFalse(TEXT("The nest leaves the map"), Round->bSoundNestOnMap);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
