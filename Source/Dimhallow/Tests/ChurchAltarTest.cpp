#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Interaction/ChurchAltarActor.h"
#include "Inventory/InventoryComponent.h"
#include "Items/RelicItem.h"
#include "Monster/HealthComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChurchAltarTest, "Dimhallow.Downed.ChurchAltar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FChurchAltarTest::RunTest(const FString& Parameters)
{
	// 체력 컴포넌트는 공포 캐릭터에만 있습니다.
	UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/Variant_Horror/Blueprints/BP_HorrorCharacter.BP_HorrorCharacter_C"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass)) return false;
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	// 체력의 OnDeath가 캐릭터에 전달되도록 액터를 초기화합니다. BeginPlay는 호출되지 않습니다.
	World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ADimhallowCharacter* Carrier = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	APlayerController* CarrierPC = World->SpawnActor<APlayerController>();
	CarrierPC->Possess(Carrier);
	ADimhallowCharacter* Victim = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 1000, 100), FRotator::ZeroRotator, Spawn);
	APlayerController* VictimPC = World->SpawnActor<APlayerController>();
	VictimPC->Possess(Victim);
	AChurchAltarActor* Altar = World->SpawnActor<AChurchAltarActor>(AChurchAltarActor::StaticClass(), FVector(300, 0, 0), FRotator::ZeroRotator, Spawn);
	UHealthComponent* VictimHealth = Victim->FindComponentByClass<UHealthComponent>();
	if (!TestNotNull(TEXT("Victim health"), VictimHealth)) return false;

	// 같은 제단에서 세 번 연달아 살립니다: 부활이 끝나면 제단은 다시 다음 유골함을 받습니다
	for (int32 Time = 1; Time <= 3; ++Time)
	{
		const FString Prefix = FString::Printf(TEXT("Revival %d: "), Time);
		// BeginPlay가 없어 피해 이벤트가 연결되지 않으므로 체력에 직접 피해를 줘서 쓰러뜨리고, 구급상자 없이 숨지게 합니다
		VictimHealth->OnOwnerTakeAnyDamage(Victim, VictimHealth->GetCurrentHealth(), nullptr, nullptr, nullptr);
		TestTrue(Prefix + TEXT("the victim goes down"), Victim->IsDowned());
		TestTrue(Prefix + TEXT("the victim dies"), Victim->KillPlayer());
		ARelicItem* Relic = nullptr;
		for (TActorIterator<ARelicItem> It(World); It; ++It)
			if (!It->IsActorBeingDestroyed() && !It->GetHolder() && It->GetDeceased() == Victim) Relic = *It;
		if (!TestNotNull(Prefix + TEXT("a keepsake is left"), Relic)) break;
		TestEqual(Prefix + TEXT("the altar waits for a keepsake"), Altar->GetAltarState(), EAltarState::Idle);
		TestTrue(Prefix + TEXT("the carrier picks the keepsake up"), Carrier->GetInventory()->TryAddItem(Relic) != INDEX_NONE);
		TestEqual(Prefix + TEXT("the keepsake is in hand"), Carrier->GetInventory()->GetEquippedItem(), static_cast<AItemBase*>(Relic));
		bool bActionable = false;
		Altar->GetPromptFor(Carrier, bActionable);
		TestTrue(Prefix + TEXT("the altar offers to take it"), bActionable);
		TestTrue(Prefix + TEXT("the keepsake goes on the altar"), Altar->PlaceRelicOnServer(Carrier));
		TestEqual(Prefix + TEXT("the altar is reviving"), Altar->GetAltarState(), EAltarState::Reviving);
		TestEqual(Prefix + TEXT("it is bringing the victim back"), Altar->GetReturning(), Victim);

		// 부활 시간이 지나면 제단 앞에 다시 서고, 제단은 처음처럼 기다립니다
		World->TimeSeconds += 31.0;
		Altar->Tick(0.1f);
		TestFalse(Prefix + TEXT("the victim is back"), Victim->IsDead());
		TestEqual(Prefix + TEXT("the altar is ready again"), Altar->GetAltarState(), EAltarState::Idle);
		TestFalse(Prefix + TEXT("nothing more to place with empty hands"), Altar->PlaceRelicOnServer(Carrier));
	}

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
