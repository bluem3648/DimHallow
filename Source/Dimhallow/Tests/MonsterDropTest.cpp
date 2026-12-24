#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Items/MonsterDropItem.h"
#include "Monster/FaceClingerMonster.h"
#include "Monster/KidnapperMonster.h"
#include "Monster/LightFearMonster.h"
#include "Monster/LightSeekerMonster.h"
#include "Monster/ShotFearMonster.h"
#include "Monster/SoundSeekerMonster.h"
#include "Shop/RoomBank.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonsterDropTest, "Dimhallow.Monster.Drop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Adds a solid box that blocks every channel */
static AActor* AddBlock(UWorld* World, const FVector& Location, const FVector& Extent)
{
	AActor* Block = World->SpawnActor<AActor>();
	UBoxComponent* Box = NewObject<UBoxComponent>(Block);
	Block->SetRootComponent(Box);
	Box->SetBoxExtent(Extent);
	Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Box->SetCollisionResponseToAllChannels(ECR_Block);
	Box->RegisterComponent();
	Block->SetActorLocation(Location);
	return Block;
}

bool FMonsterDropTest::RunTest(const FString& Parameters)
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
	// 바닥 윗면이 Z=0입니다
	AddBlock(World, FVector(0, 0, -10), FVector(8000, 8000, 10));

	// 모든 전리품은 팔 수 있는 상품이고, 메시·아이콘·이름이 있으며 값이 정해져 있습니다
	const TArray<UClass*> AllDrops = { ALightSeekerEyeItem::StaticClass(), ALightFearEyeItem::StaticClass(), ASpiderEarItem::StaticClass(),
		AShotFearAntlerItem::StaticClass(), AFaceClingerShardItem::StaticClass(), AKidnapperHatItem::StaticClass() };
	for (UClass* Kind : AllDrops)
	{
		const AMonsterDropItem* Defaults = GetDefault<AMonsterDropItem>(Kind);
		TestTrue(*FString::Printf(TEXT("%s has a price"), *Kind->GetName()), Defaults->GetPrice() > 0);
		TestNotNull(*FString::Printf(TEXT("%s has a mesh"), *Kind->GetName()), Defaults->GetItemMesh()->GetStaticMesh().Get());
		TestNotNull(*FString::Printf(TEXT("%s has an icon"), *Kind->GetName()), Defaults->GetIcon());
		TestFalse(*FString::Printf(TEXT("%s has a name"), *Kind->GetName()), Defaults->GetDisplayName().IsEmpty());
	}
	// 가면은 죽지 않아서 아직 아무것도 떨어뜨리지 않습니다. 가면 조각은 아이템으로만 있습니다
	TestNull(TEXT("The mask drops nothing yet"), GetDefault<AFaceClingerMonster>()->GetDropItemClass().Get());

	struct FCase { UClass* Monster; UClass* Drop; };
	const TArray<FCase> Cases = {
		{ ALightSeekerMonster::StaticClass(), ALightSeekerEyeItem::StaticClass() },
		{ ALightFearMonster::StaticClass(), ALightFearEyeItem::StaticClass() },
		{ ASoundSeekerMonster::StaticClass(), ASpiderEarItem::StaticClass() },
		{ AShotFearMonster::StaticClass(), AShotFearAntlerItem::StaticClass() },
		{ AKidnapperMonster::StaticClass(), AKidnapperHatItem::StaticClass() },
	};
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 Index = 0; Index < Cases.Num(); ++Index)
	{
		const FCase& Case = Cases[Index];
		const FString Name = Case.Monster->GetName();
		TestEqual(*FString::Printf(TEXT("%s drops its own trophy"), *Name), GetDefault<AMonsterBase>(Case.Monster)->GetDropItemClass().Get(), Case.Drop);
		const FVector Where(Index * 1000.0f, 0.0f, 120.0f);
		// 한쪽은 벽에 붙여 죽입니다. 전리품이 벽 안이나 너머로 가면 안 됩니다
		const AActor* Wall = AddBlock(World, Where + FVector(60, 0, 0), FVector(20, 400, 300));
		AMonsterBase* Monster = World->SpawnActor<AMonsterBase>(Case.Monster, Where, FRotator::ZeroRotator, Spawn);
		if (!TestNotNull(*FString::Printf(TEXT("%s spawned"), *Name), Monster)) continue;
		Monster->Die();
		TestTrue(*FString::Printf(TEXT("%s is dead"), *Name), Monster->IsDead());

		AMonsterDropItem* Found = nullptr;
		int32 Count = 0;
		for (TActorIterator<AMonsterDropItem> It(World); It; ++It)
		{
			if (FVector::Dist2D(It->GetActorLocation(), Where) > 600.0f) continue;
			Found = *It;
			++Count;
		}
		TestEqual(*FString::Printf(TEXT("%s left one trophy"), *Name), Count, 1);
		if (!TestNotNull(*FString::Printf(TEXT("%s trophy found"), *Name), Found)) continue;
		TestTrue(*FString::Printf(TEXT("%s trophy is the right kind"), *Name), Found->IsA(Case.Drop));
		TestNull(*FString::Printf(TEXT("%s trophy lies free"), *Name), Found->GetHolder());
		const FBox Box = Found->GetItemMesh()->Bounds.GetBox();
		TestTrue(*FString::Printf(TEXT("%s trophy rests on the floor (bottom %.1f)"), *Name, Box.Min.Z), Box.Min.Z > -1.0f && Box.Min.Z < 5.0f);
		TestTrue(*FString::Printf(TEXT("%s trophy stays on this side of the wall"), *Name), Box.Max.X < Wall->GetActorLocation().X - 20.0f + 1.0f);
		// 두 번 죽어도 하나만 떨어집니다
		Monster->Die();
		int32 After = 0;
		for (TActorIterator<AMonsterDropItem> It(World); It; ++It)
			if (FVector::Dist2D(It->GetActorLocation(), Where) <= 600.0f) ++After;
		TestEqual(*FString::Printf(TEXT("%s drops only once"), *Name), After, 1);
	}

	// 방장이 로비 모니터에서 전리품 드랍을 끄면 죽어도 아무것도 떨어지지 않습니다
	ARoomBank* Room = ARoomBank::Get(World);
	if (TestNotNull(TEXT("Room bank made"), Room))
	{
		TestTrue(TEXT("Monster drops are on by default"), Room->AreMonsterDropsOn());
		Room->SetMonsterDrops(false);
		TestFalse(TEXT("Monster drops turned off"), Room->AreMonsterDropsOn());
		const FVector Where(-3000.0f, 0.0f, 120.0f);
		if (AMonsterBase* Monster = World->SpawnActor<AMonsterBase>(ALightSeekerMonster::StaticClass(), Where, FRotator::ZeroRotator, Spawn))
		{
			Monster->Die();
			int32 Count = 0;
			for (TActorIterator<AMonsterDropItem> It(World); It; ++It)
				if (FVector::Dist2D(It->GetActorLocation(), Where) <= 600.0f) ++Count;
			TestEqual(TEXT("Nothing drops with monster drops off"), Count, 0);
			// 둘 중 하나만: 시체 끌기를 고르면 시체를 팔 수 있고, 전리품을 고르면 시체는 못 팝니다
			TestTrue(TEXT("The body sells when dragging is picked"), Monster->CanBeSoldAsCorpse());
			Room->SetMonsterDrops(true);
			TestFalse(TEXT("The body doesn't sell when trophies are picked"), Monster->CanBeSoldAsCorpse());
		}
		Room->SetMonsterDrops(true);
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
