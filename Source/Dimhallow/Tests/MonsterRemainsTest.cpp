#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Monster/LightFearMonster.h"
#include "Items/MonsterRemainsItem.h"
#include "Shop/ShopRules.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonsterRemainsTest, "Dimhallow.Monster.Remains",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// 괴물이 죽으면 몸이 CorpseLifetime(3초) 동안 누워 있다가 사라지고, 그 자리에 CorpseValue 값의 잔해(공)를 남깁니다.
// 잔해는 시작 리프트에서 그 값에 팔립니다. CorpseValue가 0이면 잔해 없이 사라지기만 합니다(2026-12-19)
bool FMonsterRemainsTest::RunTest(const FString& Parameters)
{
	const auto Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->SetGameInstance(NewObject<UGameInstance>(GEngine));
	FURL URL;
	URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
	World->SetGameMode(URL);
	World->InitializeActorsForPlay(URL);
	World->BeginPlay();
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto CountRemains = [World](TArray<AMonsterRemainsItem*>* Out = nullptr)
	{
		int32 N = 0;
		for (TActorIterator<AMonsterRemainsItem> It(World); It; ++It)
			if (!It->IsActorBeingDestroyed()) { ++N; if (Out) Out->Add(*It); }
		return N;
	};
	auto Wait = [World](float Seconds)
	{
		// 타이머는 엔진 프레임마다 한 번만 돕니다
		for (float Done = 0.0f; Done < Seconds; Done += 0.1f) { ++GFrameCounter; World->GetTimerManager().Tick(0.1f); }
	};

	ALightFearMonster* Monster = World->SpawnActor<ALightFearMonster>(ALightFearMonster::StaticClass(), FVector(300, 200, 100), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("Monster"), Monster)) return false;
	const int32 Value = Monster->GetCorpseValue();
	TestTrue(TEXT("This monster's remains are worth something"), Value > 0);
	TestEqual(TEXT("The body lies for 3 seconds"), Monster->CorpseLifetime, 3.0f);
	Monster->Die();
	TestTrue(TEXT("It is dead"), Monster->IsDead());
	Wait(2.8f);
	TestTrue(TEXT("The body is still there just before 3 seconds"), IsValid(Monster) && !Monster->IsActorBeingDestroyed());
	TestEqual(TEXT("No remains yet"), CountRemains(), 0);
	Wait(0.4f);
	TestTrue(TEXT("After 3 seconds the body is gone"), !IsValid(Monster) || Monster->IsActorBeingDestroyed());
	TArray<AMonsterRemainsItem*> Remains;
	TestEqual(TEXT("It left one remains"), CountRemains(&Remains), 1);
	if (Remains.Num() == 1)
	{
		AMonsterRemainsItem* Ball = Remains[0];
		TestTrue(TEXT("The remains lie where the body was"), FVector::Dist2D(Ball->GetActorLocation(), FVector(300, 200, 0)) < 150.0f);
		TestEqual(TEXT("The remains are priced at the monster's corpse value"), Ball->GetPrice(), Value);
		TestEqual(TEXT("The start lift sells them for that"), FShopRules::GetSellPrice(Ball), Value);
		TestTrue(TEXT("The remains are a ball"), Ball->GetItemMesh() && Ball->GetItemMesh()->GetStaticMesh() != nullptr);
		TestFalse(TEXT("Nobody holds them"), Ball->GetHolder() != nullptr);
	}

	// 값이 0인 괴물은 잔해 없이 사라지기만 합니다
	ALightFearMonster* Worthless = World->SpawnActor<ALightFearMonster>(ALightFearMonster::StaticClass(), FVector(-300, 0, 100), FRotator::ZeroRotator, Spawn);
	Worthless->CorpseValue = 0;
	Worthless->Die();
	Wait(3.2f);
	TestTrue(TEXT("A worthless body is gone too"), !IsValid(Worthless) || Worthless->IsActorBeingDestroyed());
	TestEqual(TEXT("It leaves nothing"), CountRemains(), 1);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
