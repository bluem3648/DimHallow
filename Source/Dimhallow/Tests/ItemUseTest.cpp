#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "Inventory/InventoryComponent.h"
#include "Items/MedkitItem.h"
#include "Items/RadioItem.h"
#include "Items/FlashlightItem.h"
#include "Items/ShotgunItem.h"
#include "Items/MusicBoxItem.h"
#include "Items/FlareItem.h"
#include "Items/ValuableItem.h"
#include "Items/AmmoItem.h"
#include "Components/PointLightComponent.h"
#include "Monster/SoundSourceComponent.h"
#include "Monster/LightSourceComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FItemUseTest, "Dimhallow.Inventory.ItemUse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FItemUseTest::RunTest(const FString& Parameters)
{
	// 서버 쪽 사용 판정과 아이템 상태 변화를 검사합니다. 실제 입력·복제는 PIE에서 확인합니다.
	UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass)) return false;
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADimhallowCharacter* Character = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	APlayerController* PC = World->SpawnActor<APlayerController>();
	PC->Possess(Character);
	UInventoryComponent* Inventory = Character->Inventory;

	// 샷건: 장전탄을 쓰고, 예비탄(플레이어 소지)에서 재장전합니다.
	AShotgunItem* Shotgun = World->SpawnActor<AShotgunItem>(FVector(0, 500, 0), FRotator::ZeroRotator, Spawn);
	TestEqual(TEXT("Shotgun goes to slot 1"), Inventory->TryAddItem(Shotgun), 0);
	TestTrue(TEXT("Selected slot item is equipped"), Shotgun->IsEquipped() && Inventory->GetEquippedItem() == Shotgun);
	TestEqual(TEXT("Player starts with spare shells"), Inventory->GetReserveShells(), 10);
	static_cast<AItemBase*>(Shotgun)->ServerStartUse_Implementation();
	TestEqual(TEXT("Firing uses a loaded shell"), Shotgun->GetLoadedShells(), 1);
	static_cast<AItemBase*>(Shotgun)->ServerStartUse_Implementation();
	TestEqual(TEXT("Fire interval blocks an instant second shot"), Shotgun->GetLoadedShells(), 1);
	static_cast<AItemBase*>(Shotgun)->ServerReload_Implementation();
	TestTrue(TEXT("Reload plays the break-open motion first"), Shotgun->GetLoadedShells() == 1 && Shotgun->GetReloadProgress() >= 0.0f);
	Shotgun->LastFireTime = -1000.0;
	static_cast<AItemBase*>(Shotgun)->ServerStartUse_Implementation();
	TestEqual(TEXT("The open gun can't fire"), Shotgun->GetLoadedShells(), 1);
	TestEqual(TEXT("Reload always puts in a full set, throwing out the shell left inside"), Shotgun->GetReloadingShells() * 10 + Shotgun->GetEjectedShells(), 21);
	Shotgun->FinishReload();
	TestEqual(TEXT("Reload fills the gun"), Shotgun->GetLoadedShells(), 2);
	TestEqual(TEXT("Reload takes from spare shells"), Inventory->GetReserveShells(), 9);
	PC->SetIgnoreLookInput(true);
	Shotgun->LastFireTime = -1000.0;
	static_cast<AItemBase*>(Shotgun)->ServerStartUse_Implementation();
	TestEqual(TEXT("Menu blocks firing"), Shotgun->GetLoadedShells(), 2);
	PC->ResetIgnoreLookInput();

	// 산탄: 원뿔 안으로 퍼지고, 한 액터에 맞은 산탄은 하나로 합쳐 데미지를 한 번만 줍니다.
	const TArray<FVector> Pellets = Shotgun->MakePelletDirections(FVector::ForwardVector);
	TestEqual(TEXT("One direction per pellet"), Pellets.Num(), Shotgun->PelletCount);
	bool bInsideCone = true;
	bool bSpread = false;
	for (const FVector& Pellet : Pellets)
	{
		const float Angle = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(Pellet, FVector::ForwardVector)));
		bInsideCone &= Angle <= Shotgun->SpreadAngle + 0.01f;
		bSpread |= Angle > 0.01f;
	}
	TestTrue(TEXT("Pellets stay inside the spread cone"), bInsideCone);
	TestTrue(TEXT("Pellets actually spread"), bSpread);

	AStaticMeshActor* Wall = World->SpawnActor<AStaticMeshActor>(FVector(300, 0, 0), FRotator::ZeroRotator, Spawn);
	Wall->SetMobility(EComponentMobility::Movable);
	Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Wall->SetActorScale3D(FVector(1, 20, 20));
	TArray<FVector_NetQuantize> TrailEnds;
	const TMap<AActor*, FShotgunPelletHits> WallHits = Shotgun->TracePellets(FVector(0, 0, 0), FVector::ForwardVector, &TrailEnds);
	TestEqual(TEXT("Every pellet supplies a replicated trail endpoint"), TrailEnds.Num(), Shotgun->PelletCount);
	for (const FVector& End : TrailEnds)
		TestTrue(TEXT("Trail ends at the wall, never beyond it"), FMath::IsNearlyEqual(End.X, 250.0, 0.1));
	TestNotNull(TEXT("Default firing sound asset exists"), Shotgun->FireSound.Get());
	TestEqual(TEXT("Pellets hitting one actor merge into one entry"), WallHits.Num(), 1);
	const FShotgunPelletHits* WallEntry = WallHits.Find(Wall);
	TestTrue(TEXT("Every pellet hits the wall"), WallEntry && WallEntry->Count == Shotgun->PelletCount);
	Wall->Destroy();

	// 손전등: 다른 슬롯에 넣어 두면 꺼진 것처럼 보이고, 장착하거나 바닥에 두면 켜진 상태가 유지됩니다.
	AFlashlightItem* Flashlight = World->SpawnActor<AFlashlightItem>(FVector(0, 700, 0), FRotator::ZeroRotator, Spawn);
	USpotLightComponent* Beam = Flashlight->FindComponentByClass<USpotLightComponent>();
	TestEqual(TEXT("Flashlight goes to slot 2"), Inventory->TryAddItem(Flashlight), 1);
	TestFalse(TEXT("Unselected item is not equipped"), Flashlight->IsEquipped());
	static_cast<AItemBase*>(Flashlight)->ServerStartUse_Implementation();
	TestFalse(TEXT("Stowed item cannot be used"), Flashlight->IsOn());
	Inventory->ServerSelectSlot_Implementation(1);
	TestTrue(TEXT("Switching slots swaps equipment"), Flashlight->IsEquipped() && !Shotgun->IsEquipped());
	static_cast<AItemBase*>(Flashlight)->ServerStartUse_Implementation();
	TestTrue(TEXT("Click turns the flashlight on"), Flashlight->IsOn() && Beam->IsVisible());
	Inventory->ServerSelectSlot_Implementation(0);
	TestTrue(TEXT("Stowed flashlight goes dark but stays switched on"), Flashlight->IsOn() && !Beam->IsVisible());
	Flashlight->OnDropped(FVector(0, 700, 0));
	TestTrue(TEXT("Dropped flashlight keeps shining"), Beam->IsVisible() && !Flashlight->GetHolder());

	// 오르골: 누르는 동안 태엽을 감고(최대 시간까지), 놓으면 감은 시간의 몇 배 동안 재생합니다. 손에서 내려가거나 버려도 끝까지 재생합니다.
	Inventory->Slots[1] = nullptr;
	AMusicBoxItem* MusicBox = World->SpawnActor<AMusicBoxItem>(FVector(0, 900, 0), FRotator::ZeroRotator, Spawn);
	USoundSourceComponent* Sound = MusicBox->FindComponentByClass<USoundSourceComponent>();
	TestEqual(TEXT("Music box goes to slot 2"), Inventory->TryAddItem(MusicBox), 1);
	Inventory->ServerSelectSlot_Implementation(1);
	static_cast<AItemBase*>(MusicBox)->ServerStartUse_Implementation();
	TestTrue(TEXT("Holding winds the music box without playing"), MusicBox->IsWinding() && !Sound->IsPlaying());
	MusicBox->WindStartTime -= 3.0;
	TestTrue(TEXT("Winding stores the held time"), FMath::IsNearlyEqual(MusicBox->GetSpring(), 3.0f, 0.1f));
	MusicBox->WindStartTime -= 30.0;
	TestTrue(TEXT("Winding stops at the limit"), FMath::IsNearlyEqual(MusicBox->GetSpring(), MusicBox->MaxWindTime, 0.01f));
	MusicBox->WindStartTime += 30.0;
	// 3초면 크랭크가 딱 세 바퀴라 제자리처럼 보이므로 4분의 1초 더 감은 상태로 확인합니다.
	MusicBox->WindStartTime -= 0.25;
	TestFalse(TEXT("Crank turns while winding"), MusicBox->GetMovingPartTurn(0).Equals(FQuat::Identity));
	MusicBox->WindStartTime += 0.25;
	static_cast<AItemBase*>(MusicBox)->ServerStopUse_Implementation();
	TestTrue(TEXT("Releasing plays it"), Sound->IsPlaying() && !MusicBox->IsWinding());
	Inventory->ServerSelectSlot_Implementation(0);
	TestTrue(TEXT("Switching away keeps it playing"), Sound->IsPlaying());
	MusicBox->OnDropped(FVector(0, 900, 0));
	TestTrue(TEXT("Dropped music box keeps playing"), Sound->IsPlaying() && !MusicBox->GetHolder());
	MusicBox->PlayStartTime -= 5.0;
	MusicBox->Tick(0.0f);
	TestTrue(TEXT("Plays for twice the wound time"), Sound->IsPlaying());
	MusicBox->PlayStartTime -= 1.5;
	MusicBox->Tick(0.0f);
	TestFalse(TEXT("Stops once unwound"), Sound->IsPlaying());
	TestTrue(TEXT("Crank is back at rest"), MusicBox->GetMovingPartTurn(0).Equals(FQuat::Identity));
	MusicBox->Destroy();

	// 조명탄: 클릭하면 불을 붙여 던지고, 슬롯에서 빠지며 줍기 대상에서도 빠집니다.
	Inventory->Slots[1] = nullptr;
	AFlareItem* Flare = World->SpawnActor<AFlareItem>(FVector(0, 1100, 0), FRotator::ZeroRotator, Spawn);
	UPointLightComponent* Glow = Flare->FindComponentByClass<UPointLightComponent>();
	TestEqual(TEXT("Flare goes to slot 2"), Inventory->TryAddItem(Flare), 1);
	TestFalse(TEXT("Carried flare is dark"), Glow->IsVisible());
	Inventory->ServerSelectSlot_Implementation(1);
	static_cast<AItemBase*>(Flare)->ServerStartUse_Implementation();
	TestTrue(TEXT("Click lights the flare"), Flare->IsLit() && Glow->IsVisible());
	TestTrue(TEXT("Thrown flare leaves the inventory"), !Flare->GetHolder() && !Inventory->GetSlotItem(1) && !Inventory->GetEquippedItem());
	TestEqual(TEXT("Thrown flare cannot be targeted for pickup"),
		Flare->GetItemMesh()->GetCollisionResponseToChannel(ECC_Visibility), ECR_Ignore);
	const ULightSourceComponent* FlareLight = Flare->FindComponentByClass<ULightSourceComponent>();
	TestTrue(TEXT("Burning flare is a decoy light monsters keep attacking"), FlareLight && FlareLight->bDecoy && FlareLight->IsLightOn());
	Inventory->ServerSelectSlot_Implementation(0);

	// 상품: 클릭해도 아무 일도 없고, 버리면 그대로 바닥에 놓입니다. 이름과 가격은 블루프린트마다 다릅니다.
	UClass* TotemClass = LoadClass<AValuableItem>(nullptr, TEXT("/Game/Items/BP_Item_Valuable_Totem.BP_Item_Valuable_Totem_C"));
	UClass* CoinClass = LoadClass<AValuableItem>(nullptr, TEXT("/Game/Items/BP_Item_Valuable_Coin.BP_Item_Valuable_Coin_C"));
	if (TestNotNull(TEXT("Totem class"), TotemClass) && TestNotNull(TEXT("Coin class"), CoinClass))
	{
		const AValuableItem* TotemDefaults = TotemClass->GetDefaultObject<AValuableItem>();
		const AValuableItem* CoinDefaults = CoinClass->GetDefaultObject<AValuableItem>();
		TestTrue(TEXT("Totem is worth more than the coin"), TotemDefaults->GetPrice() > CoinDefaults->GetPrice());
		TestFalse(TEXT("Valuables have their own names"), TotemDefaults->GetSlotLabel().EqualTo(CoinDefaults->GetSlotLabel()));

		AValuableItem* Totem = World->SpawnActor<AValuableItem>(TotemClass, FVector(0, 1300, 0), FRotator::ZeroRotator, Spawn);
		TestEqual(TEXT("Totem goes to slot 2"), Inventory->TryAddItem(Totem), 1);
		Inventory->ServerSelectSlot_Implementation(1);
		static_cast<AItemBase*>(Totem)->ServerStartUse_Implementation();
		TestTrue(TEXT("Clicking a valuable keeps it in hand"), Totem->IsEquipped() && Inventory->GetEquippedItem() == Totem);
		TestTrue(TEXT("Slot shows only the name"), Totem->GetSlotLabel().EqualTo(TotemDefaults->GetSlotLabel()));
		Inventory->Slots[1] = nullptr;
		Totem->OnDropped(FVector(0, 1300, 0));
		TestTrue(TEXT("Dropped valuable lies in the world"), !Totem->GetHolder() && Totem->GetItemMesh()->IsVisible());
		Inventory->ServerSelectSlot_Implementation(0);
	}

	// 송전탑 전기: 지직거릴 때 버리면 멀쩡하고, 먹통이 되면 쓸 수 없습니다. 쇠가 아닌 물건은 영향을 받지 않습니다
	ARadioItem* ShockRadio = World->SpawnActor<ARadioItem>(FVector(0, 1400, 0), FRotator::ZeroRotator, Spawn);
	TestEqual(TEXT("Radio for the shock test goes to slot 2"), Inventory->TryAddItem(ShockRadio), 1);
	Inventory->ServerSelectSlot_Implementation(1);
	ShockRadio->ShockOnServer(1.5f, 20.0f);
	TestTrue(TEXT("Shocked item crackles first"), ShockRadio->IsAboutToShort() && !ShockRadio->IsShorted());
	Inventory->Slots[1] = nullptr;
	ShockRadio->OnDropped(FVector(0, 1400, 0));
	TestTrue(TEXT("Dropping a crackling item saves it"), !ShockRadio->IsAboutToShort() && !ShockRadio->IsShorted());
	TestEqual(TEXT("Saved radio is picked up again"), Inventory->TryAddItem(ShockRadio), 1);
	Inventory->ServerSelectSlot_Implementation(0);
	Inventory->ServerSelectSlot_Implementation(1);
	AItemBase* ShockItem = ShockRadio;
	ShockItem->Shock = EItemShock::Shorted;
	ShockItem->ServerStartUse_Implementation();
	TestFalse(TEXT("Shorted radio doesn't transmit"), ShockRadio->IsTransmitting());
	TestFalse(TEXT("Shorted radio doesn't receive"), ARadioItem::DoesPawnCarryRadio(Character));
	TestFalse(TEXT("Shorted item can't be shocked again"), ShockItem->CanBeShocked());
	ShockItem->Shock = EItemShock::None;
	ShockItem->ServerStartUse_Implementation();
	TestTrue(TEXT("Radio works again afterwards"), ShockRadio->IsTransmitting());
	TestFalse(TEXT("Medkit is not metal"), GetDefault<AMedkitItem>()->CanBeShocked());
	Inventory->Slots[1] = nullptr;
	ShockRadio->OnDropped(FVector(0, 1400, 0));
	Inventory->ServerSelectSlot_Implementation(0);

	// 탈출·이탈로 잠긴 인벤토리는 사용을 막습니다.
	Inventory->SetLocked(true);
	static_cast<AItemBase*>(Shotgun)->ServerReload_Implementation();
	Shotgun->LastFireTime = -1000.0;
	static_cast<AItemBase*>(Shotgun)->ServerStartUse_Implementation();
	TestEqual(TEXT("Locked inventory blocks use"), Shotgun->GetLoadedShells(), 2);
	Inventory->SetLocked(false);

	// 총알: 총이 있으면 칸을 쓰지 않고 예비탄이 되고, 없으면 칸에 들어갔다가 총을 주울 때 예비탄으로 옮겨집니다.
	const int32 ReserveBefore = Inventory->GetReserveShells();
	AAmmoItem* Ammo = World->SpawnActor<AAmmoItem>(FVector(0, 1500, 0), FRotator::ZeroRotator, Spawn);
	TestEqual(TEXT("Shells go into the shotgun's slot"), Inventory->TryAddItem(Ammo), 0);
	TestEqual(TEXT("Shells become spare shells"), Inventory->GetReserveShells(), ReserveBefore + 1);
	TestTrue(TEXT("Shells take no slot"), !Inventory->GetSlotItem(1) && Ammo->IsActorBeingDestroyed());

	Inventory->Slots[0] = nullptr;
	Shotgun->OnDropped(FVector(0, 500, 0));
	Inventory->CommitSlotsChange();
	AAmmoItem* FirstAmmo = World->SpawnActor<AAmmoItem>(FVector(0, 1500, 0), FRotator::ZeroRotator, Spawn);
	AAmmoItem* SecondAmmo = World->SpawnActor<AAmmoItem>(FVector(0, 1600, 0), FRotator::ZeroRotator, Spawn);
	TestEqual(TEXT("Without a shotgun shells take slot 1"), Inventory->TryAddItem(FirstAmmo), 0);
	// 총이 없을 때 또 주운 총알은 새 칸을 쓰지 않고 이미 있는 총알 칸에 수가 누적됩니다
	TestEqual(TEXT("More shells stack in the same slot"), Inventory->TryAddItem(SecondAmmo), 0);
	TestEqual(TEXT("Stacked slot holds both boxes"), FirstAmmo->GetShellCount(), 2);
	TestTrue(TEXT("Stacked box is removed and slot 2 stays free"), SecondAmmo->IsActorBeingDestroyed() && !Inventory->GetSlotItem(1));
	TestEqual(TEXT("Shells in slots are not spare shells"), Inventory->GetReserveShells(), ReserveBefore + 1);
	TestEqual(TEXT("Shotgun takes the slot the shells leave"), Inventory->TryAddItem(Shotgun), 0);
	TestEqual(TEXT("Picking up a shotgun loads the carried shells"), Inventory->GetReserveShells(), ReserveBefore + 3);
	TestTrue(TEXT("Loaded shells leave their slots"), !Inventory->GetSlotItem(1) && FirstAmmo->IsActorBeingDestroyed() && SecondAmmo->IsActorBeingDestroyed());
	TestTrue(TEXT("Selected shotgun is equipped"), Inventory->GetEquippedItem() == Shotgun);

	// 샷건을 들고 G를 길게 눌러 고른 수만큼만 예비탄을 탄약 상자로 버립니다
	AStaticMeshActor* DropFloor = World->SpawnActor<AStaticMeshActor>(Character->GetActorLocation() - FVector(0, 0, Character->GetSimpleCollisionHalfHeight() + 5.0f), FRotator::ZeroRotator, Spawn);
	DropFloor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	DropFloor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	DropFloor->SetActorScale3D(FVector(6.0f, 6.0f, 0.1f));
	const int32 ReserveForDrop = Inventory->GetReserveShells();
	TestEqual(TEXT("Shotgun in hand offers its spare shells to drop"), Inventory->GetDroppableShells(), ReserveForDrop);
	Inventory->ServerDropShells_Implementation(2);
	TestEqual(TEXT("Dropping 2 shells takes 2 spare shells"), Inventory->GetReserveShells(), ReserveForDrop - 2);
	AAmmoItem* DroppedBox = nullptr;
	for (TActorIterator<AAmmoItem> It(World); It; ++It)
		if (!It->IsActorBeingDestroyed() && !It->GetHolder()) DroppedBox = *It;
	TestTrue(TEXT("Dropped shells lie on the floor as one box of 2"), DroppedBox && DroppedBox->GetShellCount() == 2);
	TestTrue(TEXT("Shotgun stays in hand"), Inventory->GetEquippedItem() == Shotgun);

    auto* EscapeMusic = World->SpawnActor<AMusicBoxItem>();
    TestEqual(TEXT("Escape music pickup"), Inventory->TryAddItem(EscapeMusic), 1);
    Inventory->ServerSelectSlot_Implementation(1);
    static_cast<AItemBase*>(EscapeMusic)->ServerStartUse_Implementation();
    TestTrue(TEXT("Winding before escape"), EscapeMusic->IsWinding());
    Character->EscapeOnServer();
    TestFalse(TEXT("Escape lets go of the crank"), EscapeMusic->IsWinding());
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
