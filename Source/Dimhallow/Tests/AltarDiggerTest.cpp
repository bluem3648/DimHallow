#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Monster/AltarDiggerMonster.h"
#include "Monster/SmokePuffActor.h"
#include "EngineUtils.h"
#include "Monster/LightFearMonster.h"
#include "Interaction/RitualAltarActor.h"
#include "DimhallowCharacter.h"
#include "Engine/GameInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

// 제단 괴물은 땅속에서는 맞지 않고, 나온 뒤에는 무엇에 맞든 한 방에 죽으며 때린 사람 반대쪽으로 날아갑니다
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAltarDiggerTest, "Dimhallow.Monster.AltarDigger",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAltarDiggerTest::RunTest(const FString& Parameters)
{
	auto* Class = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/Variant_Horror/Blueprints/BP_HorrorCharacter.BP_HorrorCharacter_C"));
	if (!TestNotNull(TEXT("Player class"), Class)) return false;
	const auto Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->SetGameInstance(NewObject<UGameInstance>(GEngine));
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->BeginPlay();
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// 괴물 뒤쪽(-X)에서 때립니다
	auto* Player = World->SpawnActor<ADimhallowCharacter>(Class, FVector(-900, 0, 100), FRotator::ZeroRotator, Spawn);
	auto* PC = World->SpawnActor<APlayerController>(); PC->Possess(Player);
	auto* Digger = World->SpawnActor<AAltarDiggerMonster>(AAltarDiggerMonster::StaticClass(), FVector(0, 0, 18), FRotator::ZeroRotator, Spawn);
	auto Hit = [&]() { UGameplayStatics::ApplyDamage(Digger, 1.0f, PC, Player, UDamageType::StaticClass()); };

	TestNotNull(TEXT("Has a body"), Digger->GetMesh()->GetSkeletalMeshAsset());
	TestNotNull(TEXT("Has the climb"), Digger->EmergeAnimation.Get());
	TestEqual(TEXT("Starts out buried"), Digger->GetPhase(), EAltarDiggerPhase::Buried);
	Digger->UpdateState();
	TestEqual(TEXT("Stays buried while nobody is near"), Digger->GetPhase(), EAltarDiggerPhase::Buried);
	Hit();
	TestFalse(TEXT("Can't be hit under the ground"), Digger->IsDead());

	Player->SetActorLocation(FVector(-300, 0, 100));
	Digger->UpdateState();
	TestEqual(TEXT("Digs out when a player comes near"), Digger->GetPhase(), EAltarDiggerPhase::Emerging);
	Hit();
	TestFalse(TEXT("Can't be hit before the body is out"), Digger->IsDead());

	Digger->SetPhase(EAltarDiggerPhase::Out);
	Digger->SetTouchable(true);
	Hit();
	TestTrue(TEXT("Dies from one weak blow"), Digger->IsDead());
	TestTrue(TEXT("Thrown away from the striker"), Digger->LaunchVelocity.X > 100.0f && Digger->LaunchVelocity.Z > 100.0f);

	// 제단 곁에서는 사람이 가까이 와도 기다리다가, 의식을 시작하면 나오고 끝나면 땅으로 돌아갑니다
	auto* Altar = World->SpawnActor<ARitualAltarActor>(ARitualAltarActor::StaticClass(), FVector(-300, 200, 44), FRotator::ZeroRotator, Spawn);
	auto SpawnDigger = [&](float X) { auto* D = World->SpawnActor<AAltarDiggerMonster>(AAltarDiggerMonster::StaticClass(), FVector(X, 300, 18), FRotator::ZeroRotator, Spawn); D->MaxEmergeDelay = 0.0f; return D; };
	auto* Waiting = SpawnDigger(0);
	auto* Struck = SpawnDigger(60);
	auto* Late = SpawnDigger(120);
	TestNotNull(TEXT("Has the burrowing"), Waiting->BurrowAnimation.Get());
	Waiting->UpdateState();
	TestEqual(TEXT("Waits for the ritual even with a player near"), Waiting->GetPhase(), EAltarDiggerPhase::Buried);
	Altar->DebugPlaceOffering();
	TestTrue(TEXT("The ritual starts"), Altar->StartChantOnServer(Player));
	Waiting->UpdateState();
	TestEqual(TEXT("The ritual brings it out"), Waiting->GetPhase(), EAltarDiggerPhase::Emerging);
	Waiting->Burrow();
	TestEqual(TEXT("Can't dig back in before it is out"), Waiting->GetPhase(), EAltarDiggerPhase::Emerging);
	for (auto* D : { Waiting, Struck }) { D->SetPhase(EAltarDiggerPhase::Out); D->SetTouchable(true); D->UpdateState(); }
	TestEqual(TEXT("Stays out during the ritual"), Waiting->GetPhase(), EAltarDiggerPhase::Out);
	Altar->DebugAdvance(1000.0f);
	for (auto* D : { Waiting, Struck, Late }) D->UpdateState();
	TestEqual(TEXT("Digs back in when the ritual is done"), Waiting->GetPhase(), EAltarDiggerPhase::Burrowing);
	TestFalse(TEXT("Stops attacking"), Waiting->IsAttacking());
	TestEqual(TEXT("One still buried never comes out"), Late->GetPhase(), EAltarDiggerPhase::Buried);
	UGameplayStatics::ApplyDamage(Struck, 1.0f, PC, Player, UDamageType::StaticClass());
	TestTrue(TEXT("Can still be struck while digging in"), Struck->IsDead());
	// 새 타이머는 첫 틱에 등록만 되고 다음 프레임부터 시간이 갑니다
	for (int32 i = 0; i < 2; ++i) { ++GFrameCounter; World->GetTimerManager().Tick(10.0f); }
	TestFalse(TEXT("Gone once it is under the ground"), IsValid(Waiting));
	TestFalse(TEXT("A struck body disappears"), IsValid(Struck));
	int32 Smokes = 0;
	for (TActorIterator<ASmokePuffActor> It(World); It; ++It) ++Smokes;
	// 앞에서 맞아 죽은 Digger와 Struck 둘이고, 땅을 파고 들어간 Waiting은 연기를 내지 않습니다
	TestEqual(TEXT("Only the struck bodies go up in smoke"), Smokes, 2);
	for (TActorIterator<ASmokePuffActor> It(World); It; ++It) It->Tick(10.0f);
	Smokes = 0;
	for (TActorIterator<ASmokePuffActor> It(World); It; ++It) ++Smokes;
	TestEqual(TEXT("The smoke clears by itself"), Smokes, 0);

	// 의식을 치르는 동안 제단이 정해진 수까지 계속 불러내고, 잡으면 채우고, 멈추면 더 부르지 않습니다
	auto* Busy = World->SpawnActor<ARitualAltarActor>(ARitualAltarActor::StaticClass(), FVector(6000, 0, 44), FRotator::ZeroRotator, Spawn);
	Busy->RitualSeconds = 100000.0f;
	Player->SetActorLocation(FVector(5850, 0, 100));
	Busy->Tick(60.0f);
	TestEqual(TEXT("Sends nothing before the ritual"), Busy->CountDiggers(), 0);
	Busy->DebugPlaceOffering();
	TestTrue(TEXT("The second ritual starts"), Busy->StartChantOnServer(Player));
	Busy->Tick(Busy->FirstDiggerDelay + 0.1f);
	TestEqual(TEXT("Sends the first digger"), Busy->CountDiggers(), 1);
	for (int32 i = 0; i < 20; ++i) Busy->Tick(Busy->DiggerInterval + 0.1f);
	TestEqual(TEXT("Keeps sending up to the limit"), Busy->CountDiggers(), Busy->MaxDiggers);
	auto KillOne = [&]()
	{
		AAltarDiggerMonster* Victim = Busy->Diggers[0].Get();
		TestEqual(TEXT("Comes straight out"), Victim->GetPhase(), EAltarDiggerPhase::Emerging);
		const float Distance = FVector::Dist2D(Victim->GetActorLocation(), Busy->GetActorLocation());
		TestTrue(TEXT("Comes out around the altar"), Distance >= Busy->DiggerMinDistance - 1.0f && Distance <= Busy->DiggerMaxDistance + 1.0f);
		Victim->SetTouchable(true);
		UGameplayStatics::ApplyDamage(Victim, 1.0f, PC, Player, UDamageType::StaticClass());
	};
	KillOne();
	TestEqual(TEXT("A dead one makes room"), Busy->CountDiggers(), Busy->MaxDiggers - 1);
	Busy->Tick(0.1f);
	TestEqual(TEXT("The next one takes a while"), Busy->CountDiggers(), Busy->MaxDiggers - 1);
	Busy->Tick(Busy->DiggerInterval);
	TestEqual(TEXT("The next one takes its place"), Busy->CountDiggers(), Busy->MaxDiggers);
	Busy->StopChantOnServer(Player);
	KillOne();
	for (int32 i = 0; i < 5; ++i) Busy->Tick(Busy->DiggerInterval + 0.1f);
	TestEqual(TEXT("Sends no more once the players let go"), Busy->CountDiggers(), Busy->MaxDiggers - 1);

	TestTrue(TEXT("A fist hurts it"), Digger->IsHurtByPunch());
	TestFalse(TEXT("A fist does nothing to the big ones"), GetDefault<ALightFearMonster>()->IsHurtByPunch());

	GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
	return true;
}
#endif
