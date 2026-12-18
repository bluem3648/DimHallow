#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DimhallowCharacter.h"
#include "DimhallowPlayerState.h"
#include "Inventory/InventoryComponent.h"
#include "Interaction/ShopBoothActor.h"
#include "Items/ItemBase.h"
#include "Shop/RoomBank.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShopBoothTest, "Dimhallow.Interaction.ShopBooth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FShopBoothTest::RunTest(const FString& Parameters)
{
	UClass* CharacterClass = LoadClass<ADimhallowCharacter>(nullptr, TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
	UClass* FlareClass = LoadClass<AItemBase>(nullptr, TEXT("/Game/Items/BP_Item_Flare.BP_Item_Flare_C"));
	if (!TestNotNull(TEXT("Character class"), CharacterClass) || !TestNotNull(TEXT("Flare class"), FlareClass)) return false;
	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	// 안내 문구(ProcessEvent)는 플레이용으로 초기화된 월드에서만 동작합니다.
	World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADimhallowCharacter* Character = World->SpawnActor<ADimhallowCharacter>(CharacterClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	APlayerController* PC = World->SpawnActor<APlayerController>();
	// 테스트 월드에는 게임 모드가 없어서 PlayerState를 직접 붙입니다.
	PC->PlayerState = World->SpawnActor<ADimhallowPlayerState>();
	PC->Possess(Character);

	// 돈은 방 전체가 함께 씁니다. 방 돈을 200으로 맞춰 둡니다.
	ARoomBank* Bank = ARoomBank::Get(World);
	if (!TestNotNull(TEXT("Room bank"), Bank)) return false;
	Bank->TrySpend(Bank->GetMoney() - 200);

	// 창구의 앞면(+X)이 캐릭터를 보도록 돌려 세우고, 판매대가 눈높이 앞에 오도록 놓습니다.
	const FVector Eye = Character->GetPawnViewLocation();
	AShopBoothActor* Booth = World->SpawnActor<AShopBoothActor>(AShopBoothActor::StaticClass(),
		Eye + FVector(194, 35, -98), FRotator(0, 180, 0), Spawn);
	if (!TestNotNull(TEXT("Booth"), Booth)) return false;

	const int32 Sold = 3;
	const int32 Beside = 2;
	Booth->Slots[Sold].ItemClass = FlareClass;
	Booth->Slots[Sold].Price = 40;
	Booth->Slots[Beside].ItemClass = FlareClass;
	Booth->Slots[Beside].Price = 40;
	// 자리를 채운 뒤라서 진열을 다시 올립니다. 레벨에서는 구성 단계가 알아서 부릅니다.
	Booth->OnConstruction(Booth->GetActorTransform());

	// 겨냥 상자는 진열품을 그대로 감쌉니다. 상자가 물건보다 크면 그 차이만큼 허공을 보고도 사집니다.
	const FVector Hug = (Booth->Displays[Beside]->Bounds.BoxExtent + FVector(Booth->ReachMargin))
		.ComponentMax(FVector(Booth->ReachMinSize * 0.5f));
	const FVector Box = Booth->Reaches[Beside]->GetUnscaledBoxExtent();
	TestTrue(TEXT("Aim box is no wider than the goods and their margin"),
		Box.X <= Hug.X + 1.0f && Box.Y <= Hug.Y + 1.0f && Box.Z <= Hug.Z + 1.0f);
	TestTrue(TEXT("Aim box still covers the goods"),
		Box.X >= Hug.X - 1.0f && Box.Y >= Hug.Y - 1.0f && Box.Z >= Hug.Z - 1.0f);

	// 진열품 한가운데를 봅니다.
	PC->SetControlRotation((Booth->Reaches[Sold]->GetComponentLocation() - Character->GetPawnViewLocation()).Rotation());
	TestEqual(TEXT("Aiming at the goods picks their spot"), Booth->FindAimedSlot(Character), Sold);
	TestTrue(TEXT("Prompt names the price"), Booth->Execute_GetInteractionText(Booth).ToString().Contains(TEXT("40")));

	// 판매대 상판의 빈 곳을 봅니다. 예전에는 가장 가까운 자리를 팔아 주어 허공에서 산 것처럼 보였습니다.
	const FVector Bare = Booth->GetActorTransform().TransformPosition(
		Booth->GetSlotLocation(Beside) + FVector(40, 0, 0));
	PC->SetControlRotation((Bare - Character->GetPawnViewLocation()).Rotation());
	TestEqual(TEXT("Aiming at the bare counter sells nothing"), Booth->FindAimedSlot(Character), int32(INDEX_NONE));
	TestFalse(TEXT("Nothing is sent for the bare counter"), Booth->CanBuyLocally());
	TestFalse(TEXT("Server sells nothing for the bare counter"), Booth->HandleInteractionRequest(Character));
	TestEqual(TEXT("Money is untouched"), Bank->GetMoney(), 200);

	// 다시 물건을 보고 삽니다. 서버가 방 돈에서 값을 빼고 물건을 건넵니다.
	PC->SetControlRotation((Booth->Reaches[Sold]->GetComponentLocation() - Character->GetPawnViewLocation()).Rotation());
	TestTrue(TEXT("Aimed goods are sent"), Booth->CanBuyLocally());
	TestTrue(TEXT("Server hands the item over"), Booth->HandleInteractionRequest(Character));
	TestEqual(TEXT("Price taken from the room money"), Bank->GetMoney(), 160);
	TestNotNull(TEXT("Bought item is in the inventory"), Character->GetInventory()->GetSlotItem(0));

	// 자리마다 물건은 하나뿐입니다. 팔린 자리는 비고, 다시 살 수 없습니다.
	TestNull(TEXT("Sold spot is bare"), Booth->Displays[Sold]->GetStaticMesh().Get());
	TestTrue(TEXT("Sold spot is marked"), Booth->IsSlotSold(Sold));
	TestFalse(TEXT("Sold spot sells nothing"), Booth->IsSellingSlot(Sold));
	TestEqual(TEXT("Nothing left to aim at"), Booth->FindAimedSlot(Character), int32(INDEX_NONE));
	TestTrue(TEXT("Sold spot has no prompt"), Booth->Execute_GetInteractionText(Booth).IsEmpty());
	TestFalse(TEXT("Sold spot cannot be sent again"), Booth->CanBuyLocally());
	TestFalse(TEXT("Server turns down a second buy"), Booth->HandleInteractionRequest(Character));
	TestEqual(TEXT("A sold-out spot takes no more money"), Bank->GetMoney(), 160);

	// 방 돈이 모자라면 서버가 팔지 않습니다.
	PC->SetControlRotation((Booth->Reaches[Beside]->GetComponentLocation() - Character->GetPawnViewLocation()).Rotation());
	Bank->TrySpend(130);
	TestFalse(TEXT("Not enough room money is not sent"), Booth->CanBuyLocally());
	TestFalse(TEXT("Server turns down what the room cannot afford"), Booth->HandleInteractionRequest(Character));
	TestEqual(TEXT("Turned down purchase keeps the money"), Bank->GetMoney(), 30);

	// 옆자리는 그대로 팝니다. 비는 것은 산 자리 하나뿐입니다.
	TestTrue(TEXT("The spot beside it still sells"), Booth->IsSellingSlot(Beside));
	TestNotNull(TEXT("The spot beside it still shows its goods"), Booth->Displays[Beside]->GetStaticMesh().Get());

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
