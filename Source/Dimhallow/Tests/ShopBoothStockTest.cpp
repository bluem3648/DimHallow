#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Interaction/ShopBoothActor.h"
#include "Items/ItemBase.h"
#include "Shop/ShopSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShopBoothStockTest, "Dimhallow.Shop.BoothStock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FShopBoothStockTest::RunTest(const FString& Parameters)
{
	// 가격만 다른 같은 물건을 여러 행에 두어, 행은 따로 세고 종류는 묶어 센다는 것을 본다.
	const TCHAR* FlarePath = TEXT("/Game/Items/BP_Item_Flare.BP_Item_Flare_C");
	const TCHAR* MedkitPath = TEXT("/Game/Items/BP_Item_Medkit.BP_Item_Medkit_C");
	const TCHAR* AmmoPath = TEXT("/Game/Items/BP_Item_Ammo.BP_Item_Ammo_C");
	UClass* FlareClass = LoadClass<AItemBase>(nullptr, FlarePath);
	UClass* MedkitClass = LoadClass<AItemBase>(nullptr, MedkitPath);
	UClass* AmmoClass = LoadClass<AItemBase>(nullptr, AmmoPath);
	if (!TestNotNull(TEXT("Flare class"), FlareClass) || !TestNotNull(TEXT("Medkit class"), MedkitClass)
		|| !TestNotNull(TEXT("Ammo class"), AmmoClass)) return false;

	const UWorld::InitializationValues Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
		.RequiresHitProxies(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

	// 프로젝트 세팅은 하나뿐이라 빌려 쓰고 끝나면 되돌려 놓는다.
	UShopSettings* Settings = GetMutableDefault<UShopSettings>();
	const TArray<FShopStockEntry> SavedStock = Settings->ShelterStock;
	const int32 SavedMax = Settings->MaxSameItemPerBooth;

	auto AddRow = [&](const TCHAR* Path, int32 Price, float Weight, int32 MaxCount)
	{
		FShopStockEntry& Entry = Settings->ShelterStock.AddDefaulted_GetRef();
		Entry.ItemClass = TSoftClassPtr<AItemBase>(FSoftObjectPath(Path));
		Entry.Price = Price;
		Entry.Weight = Weight;
		Entry.MaxCount = MaxCount;
	};

	auto Spawn = [&](const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<AShopBoothActor>(AShopBoothActor::StaticClass(), Where, FRotator::ZeroRotator, Params);
	};

	// 자리마다 무엇이 깔렸는지 세어 돌려준다.
	auto Layout = [&](const AShopBoothActor* Booth, TMap<UClass*, int32>& OutKinds, TMap<int32, int32>& OutPrices)
	{
		int32 Filled = 0;
		for (int32 Index = 0; Index < AShopBoothActor::SlotCount; ++Index)
		{
			UClass* Kind = Booth->Slots[Index].ItemClass.Get();
			if (!Kind) continue;
			++Filled;
			++OutKinds.FindOrAdd(Kind);
			++OutPrices.FindOrAdd(Booth->Slots[Index].Price);
		}
		return Filled;
	};

	// 1. 표가 비어 있으면 레벨에 손으로 깔아 둔 것을 건드리지 않는다.
	{
		Settings->ShelterStock.Reset();
		AShopBoothActor* Booth = Spawn(FVector(0, 0, 0));
		Booth->Slots[1].ItemClass = FlareClass;
		Booth->Slots[1].Price = 123;
		Booth->FillSlotsFromStock();
		TestEqual(TEXT("An empty table leaves the hand laid item alone"),
			static_cast<const UObject*>(Booth->Slots[1].ItemClass.Get()), static_cast<const UObject*>(FlareClass));
		TestEqual(TEXT("An empty table leaves the hand laid price alone"), Booth->Slots[1].Price, 123);
	}

	// 2. 종류 셋을 가격 둘씩, 한 창구에 같은 종류는 둘까지. 여섯 자리가 다 차고 어느 종류도 셋이 되지 않는다.
	{
		Settings->ShelterStock.Reset();
		Settings->MaxSameItemPerBooth = 2;
		AddRow(FlarePath, 40, 1.0f, 1);
		AddRow(FlarePath, 90, 1.0f, 1);
		AddRow(MedkitPath, 70, 1.0f, 1);
		AddRow(MedkitPath, 150, 1.0f, 1);
		AddRow(AmmoPath, 30, 1.0f, 1);
		AddRow(AmmoPath, 55, 1.0f, 1);

		// 자리가 시드에 섞이므로 여러 곳에 세워 본다.
		for (int32 Step = 0; Step < 24; ++Step)
		{
			AShopBoothActor* Booth = Spawn(FVector(Step * 700.0f, Step * 310.0f, 0.0f));
			Booth->FillSlotsFromStock();
			TMap<UClass*, int32> Kinds;
			TMap<int32, int32> Prices;
			const int32 Filled = Layout(Booth, Kinds, Prices);
			TestEqual(FString::Printf(TEXT("Booth %d fills every spot"), Step), Filled, AShopBoothActor::SlotCount);
			for (const TPair<UClass*, int32>& Kind : Kinds)
				TestTrue(FString::Printf(TEXT("Booth %d carries %d of %s, at most 2 allowed"), Step, Kind.Value, *GetNameSafe(Kind.Key)),
					Kind.Value <= Settings->MaxSameItemPerBooth);
			for (const TPair<int32, int32>& Price : Prices)
				TestEqual(FString::Printf(TEXT("Booth %d offers the price %d once, as the row allows"), Step, Price.Key), Price.Value, 1);
		}
	}

	// 3. 같은 자리에 다시 세우면 같은 물건이 깔린다. 손님마다 다른 가게를 보면 곤란하다.
	{
		AShopBoothActor* First = Spawn(FVector(2500, -1300, 0));
		AShopBoothActor* Second = Spawn(FVector(2500, -1300, 400));
		First->FillSlotsFromStock();
		Second->FillSlotsFromStock();
		for (int32 Index = 0; Index < AShopBoothActor::SlotCount; ++Index)
		{
			TestEqual(FString::Printf(TEXT("Spot %d sells the same thing both times"), Index),
				static_cast<const UObject*>(Second->Slots[Index].ItemClass.Get()),
				static_cast<const UObject*>(First->Slots[Index].ItemClass.Get()));
			TestEqual(FString::Printf(TEXT("Spot %d costs the same both times"), Index),
				Second->Slots[Index].Price, First->Slots[Index].Price);
		}
	}

	// 4. 쓸 수 있는 행이 자리보다 적으면 남는 자리는 비워 두고, 그 자리는 아무것도 팔지 않는다.
	{
		Settings->ShelterStock.Reset();
		Settings->MaxSameItemPerBooth = 2;
		AddRow(FlarePath, 40, 1.0f, 1);
		AddRow(MedkitPath, 70, 1.0f, 1);
		AShopBoothActor* Booth = Spawn(FVector(-4200, 900, 0));
		Booth->FillSlotsFromStock();
		TMap<UClass*, int32> Kinds;
		TMap<int32, int32> Prices;
		TestEqual(TEXT("Two rows fill two spots"), Layout(Booth, Kinds, Prices), 2);
		for (int32 Index = 0; Index < AShopBoothActor::SlotCount; ++Index)
			if (!Booth->Slots[Index].ItemClass.Get())
				TestFalse(FString::Printf(TEXT("Bare spot %d sells nothing"), Index), Booth->IsSlotSold(Index) || Booth->GetSlotItemClass(Index) != nullptr);
	}

	// 5. 한 행이 자리를 둘 가져가도 되면 같은 가격이 두 번 깔린다.
	{
		Settings->ShelterStock.Reset();
		Settings->MaxSameItemPerBooth = 2;
		AddRow(FlarePath, 40, 1.0f, 2);
		AShopBoothActor* Booth = Spawn(FVector(600, 4400, 0));
		Booth->FillSlotsFromStock();
		TMap<UClass*, int32> Kinds;
		TMap<int32, int32> Prices;
		TestEqual(TEXT("A row allowed two spots takes two"), Layout(Booth, Kinds, Prices), 2);
		TestEqual(TEXT("Both spots are the same item"), Kinds.FindRef(FlareClass), 2);
		TestEqual(TEXT("Both spots are the same price"), Prices.FindRef(40), 2);
	}

	// 6. 종류 제한이 행 제한보다 작으면 종류 제한이 이긴다.
	{
		Settings->ShelterStock.Reset();
		Settings->MaxSameItemPerBooth = 1;
		AddRow(FlarePath, 40, 1.0f, 3);
		AddRow(FlarePath, 90, 1.0f, 3);
		AShopBoothActor* Booth = Spawn(FVector(-900, -3700, 0));
		Booth->FillSlotsFromStock();
		TMap<UClass*, int32> Kinds;
		TMap<int32, int32> Prices;
		TestEqual(TEXT("One of a kind means one spot"), Layout(Booth, Kinds, Prices), 1);
	}

	Settings->ShelterStock = SavedStock;
	Settings->MaxSameItemPerBooth = SavedMax;

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
