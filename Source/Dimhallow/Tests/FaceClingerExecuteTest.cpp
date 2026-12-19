#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Monster/FaceClingerMonster.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFaceClingerExecuteTest, "Dimhallow.Monster.FaceClingerExecute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFaceClingerExecuteTest::RunTest(const FString& Parameters)
{
	// 가면이 붙은 채 시간이 다 되면 바로 기절이 아니라 처형을 거쳐 기절하고, 처형 중에는 뗄 수 없어야 합니다
	UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/Variant_Horror/Blueprints/BP_HorrorCharacter.BP_HorrorCharacter_C"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass)) return false;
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
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
	// a while into the game, so start times set back into the past stay positive (negative means "not executing")
	World->TimeSeconds = 1000.0;

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto MakePlayer = [&](const FVector& Where, const FRotator& Facing)
	{
		ADimhallowCharacter* Player = World->SpawnActor<ADimhallowCharacter>(CharacterClass, Where, Facing, Spawn);
		if (Player) World->SpawnActor<APlayerController>()->Possess(Player);
		return Player;
	};
	ADimhallowCharacter* Victim = MakePlayer(FVector(0, 0, 100), FRotator::ZeroRotator);
	ADimhallowCharacter* Helper = MakePlayer(FVector(150, 0, 100), FRotator(0, 180, 0));
	AFaceClingerMonster* Mask = World->SpawnActor<AFaceClingerMonster>(AFaceClingerMonster::StaticClass(), FVector(500, 500, 100), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("Victim"), Victim) || !TestNotNull(TEXT("Helper"), Helper) || !TestNotNull(TEXT("Mask"), Mask)) return false;

	Mask->LatchForTest(Victim);
	TestTrue(TEXT("Mask is on the victim"), Mask->GetClingVictim() == Victim && Victim->GetClingingMask() == Mask);
	TestFalse(TEXT("Not killing them as soon as it lands"), Mask->IsKillingVictim());
	// 남은 시간 연출과 처형 화면은 가면이 피해자 눈앞에 붙어 있을 때(피해자 본인 화면)만 나옵니다. 테스트 월드는 카메라가 아직
	// 피해자를 보지 않을 수 있어서, 피해자 본인 화면인 것으로 놓고 확인합니다
	Mask->bMaskOnCamera = true;

	const double Now = Mask->ServerNow();
	const float DownTime = Mask->CurrentClingDownTime;

	// 남은 시간 연출: 절반까지는 그대로, 그 뒤로 점점 심해져 마지막에는 발작
	float Dread, Frenzy;
	Mask->ClingStartServerTime = Now - DownTime * 0.3;
	Mask->GetOwnViewDread(Dread, Frenzy);
	TestTrue(TEXT("Early on the mask is calm"), Dread == 0.0f && Frenzy == 0.0f && FMath::IsNearlyEqual(Mask->GetDreadTempo(), 1.0f));
	Mask->ClingStartServerTime = Now - DownTime * 0.9;
	Mask->GetOwnViewDread(Dread, Frenzy);
	TestTrue(TEXT("Near the end it is in a frenzy"), Dread >= 1.0f && Frenzy > 0.0f && Frenzy < 1.0f);
	TestTrue(TEXT("The frenzy speeds it up past the dread"), Mask->GetDreadTempo() > Mask->DreadTempo && Mask->GetDreadTempo() < Mask->FrenzyTempo);

	// 동료가 떼는 도중에 시간이 다 되면 떼기는 취소되고 처형이 시작됩니다
	Mask->StartPullOnServer(Helper);
	TestTrue(TEXT("Helper starts pulling"), Mask->GetPuller() == Helper);
	Mask->ClingStartTime = World->GetTimeSeconds() - DownTime - 0.1f;
	Mask->TickClingOnServer();
	TestTrue(TEXT("Time up starts the execution"), Mask->IsKillingVictim());
	TestNull(TEXT("The helper loses their grip"), Mask->GetPuller());
	TestTrue(TEXT("Still on the victim's face while it kills them"), Mask->GetClingVictim() == Victim && Victim->GetClingingMask() == Mask);
	TestFalse(TEXT("Not down yet during the execution"), Victim->IsDowned());

	// 처형 중에는 새로 뗄 수 없습니다
	Mask->StartPullOnServer(Helper);
	TestNull(TEXT("Can't start pulling during the execution"), Mask->GetPuller());

	// 피해자 화면은 새빨개졌다가 검게 꺼집니다
	FVector2D Gain;
	Mask->ExecuteStartServerTime = Now - Mask->ExecuteTime * 0.5;
	TestTrue(TEXT("Execution view on the victim's screen"), Mask->GetOwnViewExecuteGain(0.3f, Gain));
	TestTrue(TEXT("Halfway the view is all red"), Gain.X > 0.9f && Gain.Y < 0.05f);
	Mask->ExecuteStartServerTime = Now - Mask->ExecuteTime * 0.97;
	Mask->GetOwnViewExecuteGain(0.3f, Gain);
	TestTrue(TEXT("At the end the view has gone black"), Gain.X < 0.1f);

	// 처형이 아직 안 끝났으면 계속 붙어 있습니다
	Mask->TickClingOnServer();
	TestTrue(TEXT("Still killing before the execution is over"), Mask->IsKillingVictim() && !Victim->IsDowned());

	// 처형이 끝나면 피해자는 기절하고 가면은 떨어져 도망가 쉽니다
	Mask->ExecuteStartServerTime = Now - Mask->ExecuteTime - 0.1;
	Mask->TickClingOnServer();
	TestTrue(TEXT("The execution downs the victim"), Victim->IsDowned());
	TestTrue(TEXT("The mask comes off"), !Mask->GetClingVictim() && !Victim->GetClingingMask());
	TestFalse(TEXT("No longer executing"), Mask->IsKillingVictim());
	TestTrue(TEXT("Execution time is cleared"), Mask->ExecuteStartServerTime < 0.0);
	TestTrue(TEXT("It runs off and rests"), Mask->RestUntil > World->GetTimeSeconds());

	// 다음 얼굴에 붙으면 처음부터 다시 셉니다
	Mask->LatchForTest(Helper);
	TestTrue(TEXT("A new face starts without an execution"), Mask->GetClingVictim() == Helper && !Mask->IsKillingVictim());
	return true;
}
#endif
