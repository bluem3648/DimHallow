// Copyright Epic Games, Inc. All Rights Reserved.


#include "MapGen/MapGenDirector.h"
#include "Encounter/EncounterDirector.h"
#include "Encounter/MonsterManager.h"
#include "MapGen/MapGenAnchorSlot.h"
#include "MapGen/MapGenItemArea.h"
#include "MapGen/MapGenStartPoint.h"
#include "Items/ItemBase.h"
#include "Items/BatteryItem.h"
#include "Interaction/GeneratorActor.h"
#include "Engine/World.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/Level.h"
#include "Components/PrimitiveComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "LevelInstance/LevelInstanceActor.h"
#include "Net/UnrealNetwork.h"
#include "Dimhallow.h"
#include "Shop/RoomBank.h"
#include "DimhallowGameMode.h"
#include "Monster/MonsterBase.h"
#include "Monster/LightSeekerMonster.h"
#include "Monster/LightFearMonster.h"
#include "Monster/SoundSeekerMonster.h"
#include "Monster/ShotFearMonster.h"
#include "Monster/FaceClingerMonster.h"
#include "Monster/KidnapperMonster.h"
#include "Components/CapsuleComponent.h"
#include "LandscapeProxy.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Components/BoxComponent.h"
#include "Components/TextRenderComponent.h"
#include "Match/RoundState.h"
#include "DimhallowCharacter.h"
#include "TimerManager.h"
#include "Misc/Paths.h"

namespace MapGen
{
	/** Fisher-Yates shuffle driven by the seeded stream */
	template <typename T>
	void Shuffle(TArray<T>& Items, const FRandomStream& Rng)
	{
		for (int32 i = Items.Num() - 1; i > 0; --i)
		{
			Items.Swap(i, Rng.RandRange(0, i));
		}
	}

	/** Weighted pick among candidate module indices. Returns INDEX_NONE if there are none */
	int32 PickWeighted(const TArray<int32>& Candidates, const TArray<FMapGenModuleEntry>& Modules, const FRandomStream& Rng)
	{
		float Total = 0.0f;
		for (int32 Index : Candidates)
		{
			Total += FMath::Max(Modules[Index].Weight, 0.0f);
		}

		if (Candidates.Num() == 0 || Total <= 0.0f)
		{
			return Candidates.Num() > 0 ? Candidates[0] : INDEX_NONE;
		}

		float Roll = Rng.FRand() * Total;
		for (int32 Index : Candidates)
		{
			Roll -= FMath::Max(Modules[Index].Weight, 0.0f);
			if (Roll <= 0.0f)
			{
				return Index;
			}
		}
		return Candidates.Last();
	}
}

AMapGenDirector::AMapGenDirector()
{
	BatteryItemClass = ABatteryItem::StaticClass();
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// clients need the seed to build the same layout
	bReplicates = true;
	bAlwaysRelevant = true;
	// 바뀌는 값은 판 시작 때 한 번 정해지는 시드뿐이라, 매 프레임 비교할 필요가 없습니다
	SetNetUpdateFrequency(1.0f);

	// 괴물 4종을 기본 후보로 둡니다
	MonsterClasses = { ALightSeekerMonster::StaticClass(), ALightFearMonster::StaticClass(), ASoundSeekerMonster::StaticClass(), AShotFearMonster::StaticClass(), AFaceClingerMonster::StaticClass(), AKidnapperMonster::StaticClass() };

	EncounterDirectorClass = AEncounterDirector::StaticClass();
}

TArray<FMapGenSlotAssignment> AMapGenDirector::ComputeAssignments(int32 InSeed) const
{
	TArray<FMapGenSlotAssignment> Result;

	if (!ModuleSet)
	{
		UE_LOG(LogDimhallow, Warning, TEXT("MapGenDirector: no ModuleSet assigned"));
		return Result;
	}

	const TArray<FMapGenModuleEntry>& Modules = ModuleSet->Modules;
	const FRandomStream Rng(InSeed);

	// gather slots in a stable order so the seed alone decides the layout
	TArray<AMapGenAnchorSlot*> Slots;
	for (TActorIterator<AMapGenAnchorSlot> It(GetWorld()); It; ++It)
	{
		Slots.Add(*It);
	}
	Slots.Sort([](const AMapGenAnchorSlot& A, const AMapGenAnchorSlot& B) { return A.SlotIndex < B.SlotIndex; });

	TSet<AMapGenAnchorSlot*> Used;
	TMap<int32, int32> UseCount;

	auto Assign = [&](AMapGenAnchorSlot* Slot, int32 ModuleIndex)
	{
		FMapGenSlotAssignment& Entry = Result.AddDefaulted_GetRef();
		Entry.SlotIndex = Slot->SlotIndex;
		Entry.ModuleIndex = ModuleIndex;
		Entry.ModuleId = Modules[ModuleIndex].Id;
		Entry.Role = Modules[ModuleIndex].Role;
		Entry.Size = Slot->SizeGrade;
		Entry.Transform = Slot->GetActorTransform();
		Used.Add(Slot);
		UseCount.FindOrAdd(ModuleIndex)++;
	};

	auto ModulesFor = [&](EMapGenModuleRole ModuleRole, EMapGenSlotSize Size, bool bRespectMaxCount)
	{
		TArray<int32> Candidates;
		for (int32 i = 0; i < Modules.Num(); ++i)
		{
			const FMapGenModuleEntry& Module = Modules[i];
			if (Module.Role == ModuleRole && Module.Size == Size && !Module.Level.IsNull()
				&& (!bRespectMaxCount || UseCount.FindRef(i) < Module.MaxCount))
			{
				Candidates.Add(i);
			}
		}
		return Candidates;
	};

	// distance on the ground from a slot to the nearest module of this role placed so far, or a huge number for none
	auto DistanceToRole = [&](const AMapGenAnchorSlot& Slot, EMapGenModuleRole FindRole)
	{
		float Best = TNumericLimits<float>::Max();
		for (const FMapGenSlotAssignment& Entry : Result)
		{
			if (Entry.Role == FindRole)
			{
				Best = FMath::Min(Best, FVector::Dist2D(Slot.GetActorLocation(), Entry.Transform.GetLocation()));
			}
		}
		return Best;
	};

	// 1. required modules go first, into slots that allow them. The start is the first shelter now (1b), placed after these
	const TPair<EMapGenModuleRole, int32> RequiredRoles[] = { { EMapGenModuleRole::Exit, ExitCount }, { EMapGenModuleRole::Generator, GeneratorCount } };
	for (const TPair<EMapGenModuleRole, int32>& Required : RequiredRoles)
	{
		TArray<AMapGenAnchorSlot*> Candidates;
		for (AMapGenAnchorSlot* Slot : Slots)
		{
			if (Slot->bCanHostRequired && !Used.Contains(Slot) && ModulesFor(Required.Key, Slot->SizeGrade, false).Num() > 0)
			{
				Candidates.Add(Slot);
			}
		}
		MapGen::Shuffle(Candidates, Rng);

		const int32 Placed = FMath::Min(Required.Value, Candidates.Num());
		for (int32 i = 0; i < Placed; ++i)
		{
			Assign(Candidates[i], MapGen::PickWeighted(ModulesFor(Required.Key, Candidates[i]->SizeGrade, false), Modules, Rng));
		}

		if (Placed < Required.Value)
		{
			UE_LOG(LogDimhallow, Warning, TEXT("MapGenDirector: placed %d of %d required modules (role %d). Not enough slots or modules"), Placed, Required.Value, static_cast<int32>(Required.Key));
		}
	}

	// 1b. shelters go in after the generators, one at a time. Standing apart is the rule: only the free slots far
	// enough from the shelters already standing are considered, and of those a shelter takes the one nearest a
	// generator. So the shop and the safe zone sit as close to the work as keeping the shelters apart allows.
	// The round starts in the first shelter (its start lift), so that one also keeps StartMinExitDistance from the exit
	{
		TArray<AMapGenAnchorSlot*> Candidates;
		for (AMapGenAnchorSlot* Slot : Slots)
		{
			if (Slot->bCanHostRequired && !Used.Contains(Slot) && ModulesFor(EMapGenModuleRole::Shelter, Slot->SizeGrade, false).Num() > 0)
			{
				Candidates.Add(Slot);
			}
		}
		// 자리마다 점수가 같을 때 어느 것을 고를지는 시드가 정합니다.
		MapGen::Shuffle(Candidates, Rng);

		int32 Placed = 0;
		for (int32 i = 0; i < ShelterCount; ++i)
		{
			TArray<AMapGenAnchorSlot*> Free = Candidates.FilterByPredicate([&](const AMapGenAnchorSlot* Slot) { return !Used.Contains(Slot); });
			if (Free.Num() == 0) break;

			// 쉘터끼리 떨어뜨리는 것이 먼저입니다. 그만큼 떨어진 자리가 없으면 남은 자리 중 가장 먼 곳으로 물러섭니다.
			TArray<AMapGenAnchorSlot*> Apart = Free.FilterByPredicate([&](const AMapGenAnchorSlot* Slot)
				{ return DistanceToRole(*Slot, EMapGenModuleRole::Shelter) >= ShelterMinSelfDistance; });
			if (Apart.Num() > 0)
			{
				Free = MoveTemp(Apart);
			}
			else
			{
				Free.StableSort([&](const AMapGenAnchorSlot& A, const AMapGenAnchorSlot& B)
					{ return DistanceToRole(A, EMapGenModuleRole::Shelter) > DistanceToRole(B, EMapGenModuleRole::Shelter); });
				Free.SetNum(1);
				UE_LOG(LogDimhallow, Warning, TEXT("MapGenDirector: no free slot %.0fm clear of the other shelters for shelter %d. Taking the farthest"),
					ShelterMinSelfDistance / 100.0f, Placed + 1);
			}

			// 첫 쉘터에서 판이 시작되므로 탈출구 바로 옆은 피합니다. 그만큼 떨어진 자리가 없으면 탈출구에서 가장 먼 곳으로 물러섭니다.
			if (Placed == 0)
			{
				TArray<AMapGenAnchorSlot*> Far = Free.FilterByPredicate([&](const AMapGenAnchorSlot* Slot)
					{ return DistanceToRole(*Slot, EMapGenModuleRole::Exit) >= StartMinExitDistance; });
				if (Far.Num() > 0)
				{
					Free = MoveTemp(Far);
				}
				else
				{
					Free.StableSort([&](const AMapGenAnchorSlot& A, const AMapGenAnchorSlot& B)
						{ return DistanceToRole(A, EMapGenModuleRole::Exit) > DistanceToRole(B, EMapGenModuleRole::Exit); });
					Free.SetNum(1);
					UE_LOG(LogDimhallow, Warning, TEXT("MapGenDirector: no free slot %.0fm from the exit for the start shelter. Taking the farthest"),
						StartMinExitDistance / 100.0f);
				}
			}

			// 그 자리들 가운데 발전기에 가장 가까운 곳입니다. 자리가 드문 배치에서는 이 거리가 멀어지므로 경고만 남깁니다.
			AMapGenAnchorSlot* Best = Free[0];
			float BestWork = TNumericLimits<float>::Max();
			for (AMapGenAnchorSlot* Slot : Free)
			{
				const float Work = DistanceToRole(*Slot, EMapGenModuleRole::Generator);
				if (Work < BestWork)
				{
					BestWork = Work;
					Best = Slot;
				}
			}
			if (BestWork > ShelterMaxGeneratorDistance)
			{
				// 자리 배치가 허락하는 최선을 이미 고른 뒤라 고칠 것이 없습니다. 슬롯을 더 깔지 판단하라고 남기는 기록입니다.
				UE_LOG(LogDimhallow, Log, TEXT("MapGenDirector: shelter %d stands %.0fm from the nearest generator, past the %.0fm it should keep"),
					Placed + 1, BestWork / 100.0f, ShelterMaxGeneratorDistance / 100.0f);
			}

			Assign(Best, MapGen::PickWeighted(ModulesFor(EMapGenModuleRole::Shelter, Best->SizeGrade, false), Modules, Rng));
			++Placed;
		}

		if (Placed < ShelterCount)
		{
			UE_LOG(LogDimhallow, Warning, TEXT("MapGenDirector: placed %d of %d shelters. Not enough required slots of the shelter's grade"),
				Placed, ShelterCount);
		}
	}

	// 1c. 시체 판매기: 방에서 켰을 때만 쉘터 다음에 들어갑니다. 꺼져 있으면 무작위 흐름을 건드리지 않아 예전과 같은 시드는 같은 맵이 됩니다.
	// 자리 묶음마다 "쉘터까지 거리와 판매기끼리 거리 중 가장 짧은 것"을 점수로 매기고, 가장 좋은 점수의 CorpseLiftScoreShare 이상인 묶음 중 하나를 시드로 고릅니다
	if (bCorpseLiftModules && CorpseLiftCount > 0)
	{
		TArray<AMapGenAnchorSlot*> Candidates;
		for (AMapGenAnchorSlot* Slot : Slots)
		{
			if (!Used.Contains(Slot) && ModulesFor(EMapGenModuleRole::CorpseLift, Slot->SizeGrade, false).Num() > 0) Candidates.Add(Slot);
		}
		const int32 Want = FMath::Min(CorpseLiftCount, Candidates.Num());
		if (Want < CorpseLiftCount)
		{
			UE_LOG(LogDimhallow, Warning, TEXT("MapGenDirector: only %d free slots fit a corpse lift module, %d wanted"), Candidates.Num(), CorpseLiftCount);
		}

		// 자리 수가 적어서(메인 맵 S 6칸, 2곳이면 15묶음) 모든 묶음을 다 따져 봅니다
		TArray<TArray<int32>> Sets;
		TArray<float> Scores;
		TArray<int32> Picked;
		TFunction<void(int32)> Walk = [&](int32 From)
		{
			if (Picked.Num() == Want)
			{
				float Score = TNumericLimits<float>::Max();
				for (int32 i = 0; i < Picked.Num(); ++i)
				{
					Score = FMath::Min(Score, DistanceToRole(*Candidates[Picked[i]], EMapGenModuleRole::Shelter));
					for (int32 j = i + 1; j < Picked.Num(); ++j)
					{
						Score = FMath::Min(Score, FVector::Dist2D(Candidates[Picked[i]]->GetActorLocation(), Candidates[Picked[j]]->GetActorLocation()));
					}
				}
				Sets.Add(Picked);
				Scores.Add(Score);
				return;
			}
			for (int32 i = From; i < Candidates.Num(); ++i)
			{
				Picked.Add(i);
				Walk(i + 1);
				Picked.Pop();
			}
		};
		if (Want > 0) Walk(0);

		if (Sets.Num() > 0)
		{
			const float Best = FMath::Max(Scores);
			TArray<int32> Good;
			for (int32 i = 0; i < Sets.Num(); ++i)
			{
				if (Scores[i] >= Best * CorpseLiftScoreShare) Good.Add(i);
			}
			const int32 Chosen = Good[Rng.RandRange(0, Good.Num() - 1)];
			for (int32 Index : Sets[Chosen])
			{
				AMapGenAnchorSlot* Slot = Candidates[Index];
				Assign(Slot, MapGen::PickWeighted(ModulesFor(EMapGenModuleRole::CorpseLift, Slot->SizeGrade, false), Modules, Rng));
			}
			UE_LOG(LogDimhallow, Log, TEXT("MapGenDirector: %d corpse lift modules placed, %.0fm apart from the shelters and each other at least (best %.0fm, %d of %d sets drawn from)"),
				Sets[Chosen].Num(), Scores[Chosen] / 100.0f, Best / 100.0f, Good.Num(), Sets.Num());
		}
	}

	// 2. leave a share of the remaining slots empty, but keep at least MinModuleCount modules
	TArray<AMapGenAnchorSlot*> Free;
	for (AMapGenAnchorSlot* Slot : Slots)
	{
		if (!Used.Contains(Slot))
		{
			Free.Add(Slot);
		}
	}

	const int32 MaxEmpty = FMath::Max(0, Free.Num() - FMath::Max(0, MinModuleCount - Result.Num()));
	const int32 EmptyCount = FMath::Min(FMath::FloorToInt(Free.Num() * EmptySlotRatio), MaxEmpty);

	TArray<AMapGenAnchorSlot*> Shuffled = Free;
	MapGen::Shuffle(Shuffled, Rng);
	TSet<AMapGenAnchorSlot*> Empty;
	for (int32 i = 0; i < EmptyCount; ++i)
	{
		Empty.Add(Shuffled[i]);
	}

	// 3. fill the rest in slot order with matching Normal modules, respecting MaxCount
	for (AMapGenAnchorSlot* Slot : Free)
	{
		if (Empty.Contains(Slot))
		{
			continue;
		}

		const int32 ModuleIndex = MapGen::PickWeighted(ModulesFor(EMapGenModuleRole::Normal, Slot->SizeGrade, true), Modules, Rng);
		if (ModuleIndex != INDEX_NONE)
		{
			Assign(Slot, ModuleIndex);
		}
	}

	ApplySlotOverrides(Result, Slots);

	Result.Sort([](const FMapGenSlotAssignment& A, const FMapGenSlotAssignment& B) { return A.SlotIndex < B.SlotIndex; });
	return Result;
}

void AMapGenDirector::ApplySlotOverrides(TArray<FMapGenSlotAssignment>& Result, const TArray<AMapGenAnchorSlot*>& Slots) const
{
	if (SlotOverrides.Num() == 0 || !ModuleSet) return;
	const TArray<FMapGenModuleEntry>& Modules = ModuleSet->Modules;

	// 디버그 모드에서 고른 모듈을 시드로 정한 배치 위에 덮어씁니다. 필수 모듈 수는 맞추지 않으므로 출구가 둘이 되거나 없어질 수 있습니다
	for (const FMapGenSlotOverride& Override : SlotOverrides)
	{
		AMapGenAnchorSlot* const* Found = Slots.FindByPredicate([&](const AMapGenAnchorSlot* Slot) { return Slot->SlotIndex == Override.SlotIndex; });
		if (!Found)
		{
			UE_LOG(LogDimhallow, Warning, TEXT("[MapDebug] No slot %d in this level"), Override.SlotIndex);
			continue;
		}
		const AMapGenAnchorSlot* Slot = *Found;

		int32 ModuleIndex = INDEX_NONE;
		if (!Override.ModuleId.IsNone())
		{
			ModuleIndex = Modules.IndexOfByPredicate([&](const FMapGenModuleEntry& Module) { return Module.Id == Override.ModuleId; });
			if (ModuleIndex == INDEX_NONE || Modules[ModuleIndex].Level.IsNull())
			{
				UE_LOG(LogDimhallow, Warning, TEXT("[MapDebug] No module %s to put in slot %d"), *Override.ModuleId.ToString(), Override.SlotIndex);
				continue;
			}
			if (Modules[ModuleIndex].Size != Slot->SizeGrade)
			{
				UE_LOG(LogDimhallow, Warning, TEXT("[MapDebug] Module %s doesn't fit slot %d: the sizes differ"), *Override.ModuleId.ToString(), Override.SlotIndex);
				continue;
			}
		}

		Result.RemoveAll([&](const FMapGenSlotAssignment& Entry) { return Entry.SlotIndex == Override.SlotIndex; });
		if (ModuleIndex == INDEX_NONE) continue;

		FMapGenSlotAssignment& Entry = Result.AddDefaulted_GetRef();
		Entry.SlotIndex = Slot->SlotIndex;
		Entry.ModuleIndex = ModuleIndex;
		Entry.ModuleId = Modules[ModuleIndex].Id;
		Entry.Role = Modules[ModuleIndex].Role;
		Entry.Size = Slot->SizeGrade;
		Entry.Transform = Slot->GetActorTransform();
	}
}

void AMapGenDirector::SetDebugLayout(int32 InSeed, const TArray<FMapGenSlotOverride>& Overrides, bool bInNoMonsters)
{
	if (!HasAuthority()) return;
	Seed = InSeed;
	SlotOverrides = Overrides;
	bShowSlotLabels = true;
	bDebugNoMonsters = bInNoMonsters;
}

void AMapGenDirector::ShowSlotLabels()
{
	static const TCHAR* GradeNames[] = { TEXT("S"), TEXT("M"), TEXT("L") };

	for (TActorIterator<AMapGenAnchorSlot> It(GetWorld()); It; ++It)
	{
		AMapGenAnchorSlot* Slot = *It;
		const FMapGenSlotAssignment* Entry = Assignments.FindByPredicate([&](const FMapGenSlotAssignment& A) { return A.SlotIndex == Slot->SlotIndex; });
		const bool bForced = SlotOverrides.ContainsByPredicate([&](const FMapGenSlotOverride& O) { return O.SlotIndex == Slot->SlotIndex; });
		const FString Text = FString::Printf(TEXT("%s-%02d%s%s\n%s"), GradeNames[static_cast<uint8>(Slot->SizeGrade)], Slot->SlotIndex,
			Slot->bCanHostRequired ? TEXT(" *") : TEXT(""), bForced ? TEXT(" (forced)") : TEXT(""), Entry ? *Entry->ModuleId.ToString() : TEXT("(empty)"));

		// 위에서 내려다보도록 누워 있는 편집기용 이름표를 세워서, 숲 위로 멀리서도 보이게 높이 띄웁니다
		if (UTextRenderComponent* Label = Slot->FindComponentByClass<UTextRenderComponent>())
		{
			Label->SetText(FText::FromString(Text));
			Label->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, 2500.0f), FRotator::ZeroRotator);
			Label->SetWorldSize(300.0f);
			Label->SetHiddenInGame(false);
		}
		if (UBoxComponent* Footprint = Slot->FindComponentByClass<UBoxComponent>())
		{
			Footprint->SetHiddenInGame(false);
		}
	}
}

void AMapGenDirector::Generate(int32 InSeed)
{
	Clear();

	ActiveSeed = InSeed;
	// 복제 빈도를 낮춰 두었으므로 시드가 바뀌면 바로 보냅니다
	if (HasAuthority()) ForceNetUpdate();
	Assignments = ComputeAssignments(InSeed);
	SpawnAssignments();

	UE_LOG(LogDimhallow, Log, TEXT("MapGenDirector: seed %d placed %d modules"), ActiveSeed, Assignments.Num());

	// layouts with nothing to stream (or editor previews) are ready right away
	CheckReady();
}

AMapGenDirector* AMapGenDirector::Find(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<AMapGenDirector> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

bool AMapGenDirector::IsMapReady() const
{
	if (ActiveSeed == 0)
	{
		return false;
	}

	// a module that failed to stream is skipped rather than waited on forever
	for (const ULevelStreamingDynamic* Level : SpawnedLevels)
	{
		if (Level && !Level->IsLevelVisible())
		{
			return false;
		}
	}
	return true;
}

void AMapGenDirector::HandleModuleShown()
{
	StopModuleMeshDecals();
	CheckReady();
}

void AMapGenDirector::StopModuleMeshDecals()
{
	if (bModuleMeshesReceiveDecals || GetNetMode() == NM_DedicatedServer) return;
	// 바닥 데칼은 위아래로 두께가 있는 상자 안의 모든 표면에 찍히므로, 모듈 안의 건물 벽 아랫부분·건초·상자·바닥에도 흙이 묻었습니다.
	// 모듈 메시는 데칼을 받지 않게 해서 숲 바닥(랜드스케이프)에만 찍히게 합니다
	for (const ULevelStreamingDynamic* Streamed : SpawnedLevels)
	{
		const ULevel* Level = Streamed && Streamed->IsLevelVisible() ? Streamed->GetLoadedLevel() : nullptr;
		if (!Level) continue;
		for (AActor* Actor : Level->Actors)
		{
			if (!Actor || Actor->IsA<ALandscapeProxy>()) continue;
			TInlineComponentArray<UPrimitiveComponent*> Primitives(Actor);
			for (UPrimitiveComponent* Primitive : Primitives)
			{
				if (Primitive->bReceivesDecals) Primitive->SetReceivesDecals(false);
			}
		}
	}
}

void AMapGenDirector::CheckReady()
{
	if (bReadyBroadcast || !IsMapReady())
	{
		return;
	}

	bReadyBroadcast = true;
	UE_LOG(LogDimhallow, Log, TEXT("MapGenDirector: seed %d ready, %d modules (%s)"), ActiveSeed, Assignments.Num(),
		HasAuthority() ? TEXT("server") : TEXT("client"));

	if (bShowSlotLabels && GetNetMode() != NM_DedicatedServer)
	{
		ShowSlotLabels();
	}

	if (HasAuthority() && GetWorld()->IsGameWorld())
	{
		SpawnItems();

		if (UMonsterManager::Get()->bSpawnInitialMonsters && !bDebugNoMonsters)
		{
			SpawnMonsters();
		}

		if (!bDebugNoMonsters) SpawnEncounterDirector();
		MovePlayersToStart();

		// pawns of players who arrive later still begin at the start module
		if (!ActorSpawnedHandle.IsValid())
		{
			ActorSpawnedHandle = GetWorld()->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &AMapGenDirector::HandleActorSpawned));
		}
	}
	OnMapReady.Broadcast(ActiveSeed);
}

void AMapGenDirector::Clear()
{
	for (ULevelStreamingDynamic* Level : SpawnedLevels)
	{
		if (Level)
		{
			Level->SetIsRequestingUnloadAndRemoval(true);
		}
	}
	SpawnedLevels.Reset();

	for (AActor* Actor : PreviewActors)
	{
		if (IsValid(Actor))
		{
			Actor->Destroy();
		}
	}
	PreviewActors.Reset();

	// items still lying where they were left are removed; picked up ones belong to their holder now
	for (AActor* Item : SpawnedItems)
	{
		const AItemBase* AsItem = Cast<AItemBase>(Item);
		if (IsValid(Item) && AsItem && !AsItem->GetHolder())
		{
			Item->Destroy();
		}
	}
	SpawnedItems.Reset();

	Assignments.Reset();
	bReadyBroadcast = false;

	StartedPlayers.Reset();
	NextStartPoint = 0;
	if (ActorSpawnedHandle.IsValid() && GetWorld())
	{
		GetWorld()->RemoveOnActorSpawnedHandler(ActorSpawnedHandle);
	}
	ActorSpawnedHandle.Reset();
}

void AMapGenDirector::SpawnAssignments()
{
	UWorld* World = GetWorld();
	if (!World || !ModuleSet)
	{
		return;
	}

	for (const FMapGenSlotAssignment& Entry : Assignments)
	{
		const TSoftObjectPtr<UWorld>& Level = ModuleSet->Modules[Entry.ModuleIndex].Level;

		if (World->IsGameWorld())
		{
			// stream the module in. The name keeps repeated modules apart and must match on server and clients,
			// so replicated actors placed inside modules resolve to the same objects everywhere
			bool bSuccess = false;
			const FString Name = FString::Printf(TEXT("MapGen_Slot%02d_%s"), Entry.SlotIndex, *Entry.ModuleId.ToString());
			if (ULevelStreamingDynamic* Streamed = ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(this, Level, Entry.Transform, bSuccess, Name))
			{
				Streamed->OnLevelShown.AddUniqueDynamic(this, &AMapGenDirector::HandleModuleShown);
				SpawnedLevels.Add(Streamed);
			}
			else
			{
				UE_LOG(LogDimhallow, Warning, TEXT("MapGenDirector: failed to stream %s into slot %d"), *Entry.ModuleId.ToString(), Entry.SlotIndex);
			}
		}
		else
		{
			// editor preview: transient Level Instance actors are never saved with the map
			FActorSpawnParameters Params;
			Params.ObjectFlags |= RF_Transient;
			if (ALevelInstance* Instance = World->SpawnActor<ALevelInstance>(Entry.Transform.GetLocation(), Entry.Transform.Rotator(), Params))
			{
				Instance->SetWorldAsset(Level);
#if WITH_EDITOR
				Instance->SetActorLabel(FString::Printf(TEXT("Preview_Slot%02d_%s"), Entry.SlotIndex, *Entry.ModuleId.ToString()));
				Instance->SetFolderPath(TEXT("MapGenPreview"));
				Instance->LoadLevelInstance();
#endif
				PreviewActors.Add(Instance);
			}
		}
	}
}

const FMapGenModuleEntry* AMapGenDirector::FindModuleOfKey(const FString& SeedKey) const
{
	if (!ModuleSet) return nullptr;
	// 깔린 모듈의 패키지 이름은 MapGen_Slot##_<모듈 ID>이고, 키는 그 뒤에 /액터 이름이 붙습니다
	FString Rest;
	if (!SeedKey.Split(TEXT("MapGen_Slot"), nullptr, &Rest)) return nullptr;
	FString Id;
	if (!Rest.Split(TEXT("/"), &Rest, nullptr) || !Rest.Split(TEXT("_"), nullptr, &Id)) return nullptr;
	return ModuleSet->Modules.FindByPredicate([&Id](const FMapGenModuleEntry& Entry) { return Entry.Id == FName(*Id); });
}

void AMapGenDirector::SpawnItems()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	TArray<AMapGenItemArea*> Areas;
	TArray<AMapGenItemArea*> StartAreas;
	for (TActorIterator<AMapGenItemArea> It(World); It; ++It)
	{
		// the bought item table is filled by the game mode, not by the draw
		if (It->bBoughtItems)
		{
			continue;
		}
		(It->bStartingItems ? StartAreas : Areas).Add(*It);
	}
	SpawnStartingItems(StartAreas);

	// 발전기마다 배터리 하나 + 여분을 먼저 아무 아이템 자리에 놓습니다. 그 자리는 아래 일반 뽑기에서 빠집니다.
	// 기본은 꺼져 있습니다. 발전기 의뢰를 받으면 배터리가 시작 리프트로 올라옵니다
	if (bScatterBatteries && BatteryItemClass && Areas.Num() > 0)
	{
		Areas.Sort([](const AMapGenItemArea& A, const AMapGenItemArea& B) { return A.GetSeedKey() < B.GetSeedKey(); });
		const FRandomStream BatteryRng(HashCombine(GetTypeHash(ActiveSeed), GetTypeHash(FString(TEXT("Battery")))));
		for (int32 i = Areas.Num() - 1; i > 0; --i) Areas.Swap(i, BatteryRng.RandRange(0, i));
		// 실제로 깔린 발전기 중 배터리가 필요한 것을 셉니다. 모듈마다 발전기 수가 달라도, 발전기 수를 늘려도 그만큼 따라갑니다
		int32 NeedBattery = 0;
		for (TActorIterator<AGeneratorActor> It(World); It; ++It)
			if (!It->HasBattery()) ++NeedBattery;
		// 발전기를 못 찾으면(모듈 구성 오류 등) 설정한 발전기 수를 씁니다
		if (NeedBattery == 0) NeedBattery = GeneratorCount;
		const int32 Wanted = NeedBattery + SpareBatteries;
		int32 Placed = 0;
		// 배터리가 꼭 있어야 하는 모듈(송전탑)부터 하나씩 놓고, 남은 것을 아무 자리에 놓습니다
		TSet<const FMapGenModuleEntry*> Supplied;
		for (int32 i = 0, Pass = 0; Pass < 2 && Placed < Wanted;)
		{
			if (i >= Areas.Num())
			{
				++Pass;
				i = 0;
				continue;
			}
			const FMapGenModuleEntry* Module = FindModuleOfKey(Areas[i]->GetSeedKey());
			if (Pass == 0 && (!Module || !Module->bAlwaysHasBattery || Supplied.Contains(Module)))
			{
				++i;
				continue;
			}
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AItemBase* Battery = World->SpawnActor<AItemBase>(BatteryItemClass, Areas[i]->GetActorTransform(), Params);
			if (Battery && Areas[i]->PlaceItem(Battery, BatteryRng))
			{
				SpawnedItems.Add(Battery);
				++Placed;
				Supplied.Add(Module);
				UE_LOG(LogDimhallow, Log, TEXT("MapGenDirector: battery in %s"), *Areas[i]->GetSeedKey());
				Areas.RemoveAt(i);
				continue;
			}
			if (Battery) Battery->Destroy();
			++i;
		}
		UE_LOG(LogDimhallow, Log, TEXT("MapGenDirector: left %d/%d batteries"), Placed, Wanted);
	}

	// 모듈마다 잘 나오는 아이템이 다릅니다. 그 모듈에 따로 적힌 가중치가 없으면 공용 표를 그대로 씁니다
	auto WeightIn = [](const FMapGenItemEntry& Entry, const FMapGenModuleEntry* Module)
	{
		if (!Entry.ItemClass) return 0.0f;
		const float* Own = Module ? Module->ItemWeights.Find(Entry.ItemClass) : nullptr;
		return FMath::Max(Own ? *Own : Entry.Weight, 0.0f);
	};
	float TotalWeight = 0.0f;
	for (const FMapGenItemEntry& Entry : ItemTable)
	{
		TotalWeight += WeightIn(Entry, nullptr);
	}
	if (Areas.Num() == 0)
	{
		return;
	}
	if (TotalWeight <= 0.0f)
	{
		UE_LOG(LogDimhallow, Warning, TEXT("MapGenDirector: %d item areas but ItemTable is empty"), Areas.Num());
		return;
	}

	// each area rolls on its own stream, so adding an area to one module does not change the others
	int32 Spawned = 0;
	for (AMapGenItemArea* Area : Areas)
	{
		const FRandomStream Rng(HashCombine(GetTypeHash(ActiveSeed), GetTypeHash(Area->GetSeedKey())));
		const FMapGenModuleEntry* Module = FindModuleOfKey(Area->GetSeedKey());
		float AreaWeight = 0.0f;
		for (const FMapGenItemEntry& Entry : ItemTable) AreaWeight += WeightIn(Entry, Module);
		float Roll = Rng.FRand() * (AreaWeight + FMath::Max(EmptyWeight, 0.0f));
		if (Roll >= AreaWeight)
		{
			continue;
		}

		TSubclassOf<AItemBase> ItemClass;
		for (const FMapGenItemEntry& Entry : ItemTable)
		{
			if (!Entry.ItemClass)
			{
				continue;
			}
			ItemClass = Entry.ItemClass;
			Roll -= WeightIn(Entry, Module);
			if (Roll < 0.0f)
			{
				break;
			}
		}

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AItemBase* Item = World->SpawnActor<AItemBase>(ItemClass, Area->GetActorTransform(), Params);
		if (!Item)
		{
			continue;
		}
		if (!Area->PlaceItem(Item, Rng))
		{
			UE_LOG(LogDimhallow, Warning, TEXT("MapGenDirector: no free floor in item area %s"), *Area->GetSeedKey());
			Item->Destroy();
			continue;
		}
		SpawnedItems.Add(Item);
		++Spawned;
	}

	UE_LOG(LogDimhallow, Log, TEXT("MapGenDirector: left %d items in %d areas"), Spawned, Areas.Num());
}

void AMapGenDirector::SpawnStartingItems(const TArray<AMapGenItemArea*>& Areas)
{
	UWorld* World = GetWorld();
	if (!World || StartingItems.Num() == 0)
	{
		return;
	}
	if (Areas.Num() == 0)
	{
		UE_LOG(LogDimhallow, Warning, TEXT("MapGenDirector: %d starting items but no starting item area in the map"), StartingItems.Num());
		return;
	}

	// a stable area order so the same seed lays the set out the same way
	TArray<AMapGenItemArea*> Sorted = Areas;
	Sorted.Sort([](const AMapGenItemArea& A, const AMapGenItemArea& B) { return A.GetSeedKey() < B.GetSeedKey(); });

	int32 Spawned = 0;
	for (int32 i = 0; i < StartingItems.Num(); ++i)
	{
		if (!StartingItems[i])
		{
			continue;
		}

		// one item per area in turn; if there are more items than areas, areas take several
		AMapGenItemArea* Area = Sorted[i % Sorted.Num()];
		const FRandomStream Rng(HashCombine(HashCombine(GetTypeHash(ActiveSeed), GetTypeHash(Area->GetSeedKey())), GetTypeHash(i)));

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AItemBase* Item = World->SpawnActor<AItemBase>(StartingItems[i], Area->GetActorTransform(), Params);
		if (!Item)
		{
			continue;
		}
		if (!Area->PlaceItem(Item, Rng))
		{
			UE_LOG(LogDimhallow, Warning, TEXT("MapGenDirector: no free floor for starting item %s in %s"), *GetNameSafe(StartingItems[i]), *Area->GetSeedKey());
			Item->Destroy();
			continue;
		}
		SpawnedItems.Add(Item);
		++Spawned;
	}

	UE_LOG(LogDimhallow, Log, TEXT("MapGenDirector: laid out %d of %d starting items in %d areas"), Spawned, StartingItems.Num(), Sorted.Num());
}

void AMapGenDirector::SpawnEncounterDirector()
{
	UWorld* World = GetWorld();
	UClass* Class = EncounterDirectorClass ? EncounterDirectorClass.Get() : AEncounterDirector::StaticClass();

	if (!UMonsterManager::Get()->bEncounterDirector || !World || !Class)
	{
		return;
	}

	// 테스트 레벨에 직접 놓아 둔 것이 있으면 그것을 씁니다
	if (TActorIterator<AEncounterDirector>(World))
	{
		return;
	}

	// 괴물을 놓을 수 있는 영역을 넘긴 뒤에 BeginPlay가 돌도록 미뤄서 스폰합니다
	const FTransform Where(GetActorLocation());
	AEncounterDirector* Director = World->SpawnActorDeferred<AEncounterDirector>(Class, Where, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);

	if (!Director)
	{
		UE_LOG(LogDimhallow, Warning, TEXT("MapGenDirector: 조우 디렉터를 세우지 못했습니다"));
		return;
	}

	Director->SetPlayArea(FVector2D(MonsterAreaHalfSize, MonsterAreaHalfSize));
	Director->FinishSpawning(Where);

	UE_LOG(LogDimhallow, Log, TEXT("MapGenDirector: 조우 디렉터를 세웠습니다 (초기 배치 %s)"),
		UMonsterManager::Get()->bSpawnInitialMonsters ? TEXT("켬") : TEXT("끔"));
}

void AMapGenDirector::SpawnMonsters()
{
	UWorld* World = GetWorld();
	// 판 시작 괴물 수는 몬스터 매니저 에셋에서 정합니다
	const int32 MonsterCount = UMonsterManager::Get()->InitialMonsterCount;
	TArray<TSubclassOf<AMonsterBase>> Kinds = MonsterClasses.FilterByPredicate([](const TSubclassOf<AMonsterBase>& Kind) { return Kind != nullptr; });
	if (!World || Kinds.Num() == 0 || MonsterCount <= 0)
	{
		return;
	}

	// 같은 시드면 같은 배치가 나오도록 시드에서 뽑습니다. 괴물 자체는 서버가 만들어 모두에게 복제합니다
	const FRandomStream Rng(HashCombine(GetTypeHash(ActiveSeed), GetTypeHash(FName(TEXT("Monsters")))));

	FVector StartAt = FVector::ZeroVector;
	bool bHasStart = false;
	for (TActorIterator<AMapGenStartPoint> It(World); It; ++It)
	{
		StartAt = It->GetActorLocation();
		bHasStart = true;
		break;
	}

	// 시작 자리(쉘터)를 뺀 모듈을 섞어서, 모듈 근처 괴물은 서로 다른 모듈에 한 마리씩 둡니다
	TArray<const FMapGenSlotAssignment*> Modules;
	for (const FMapGenSlotAssignment& Entry : Assignments)
	{
		if (Entry.Role != EMapGenModuleRole::Start && Entry.Role != EMapGenModuleRole::Shelter)
		{
			Modules.Add(&Entry);
		}
	}
	MapGen::Shuffle(Modules, Rng);

	// 종류마다 MonsterMinPerKind마리는 꼭 넣고, 나머지는 무작위 종류로 채운 뒤 순서를 섞습니다.
	// 섞기 때문에 어느 종류가 모듈 근처에 갈지도 무작위입니다
	TArray<TSubclassOf<AMonsterBase>> Picks;
	for (int32 Index = 0; Index < MonsterCount; ++Index)
	{
		Picks.Add(Index < Kinds.Num() * MonsterMinPerKind ? Kinds[Index % Kinds.Num()] : Kinds[Rng.RandRange(0, Kinds.Num() - 1)]);
	}
	MapGen::Shuffle(Picks, Rng);

	auto EdgeDistance = [&](const FVector& Spot)
	{
		const FVector Local = Spot - GetActorLocation();
		return FMath::Max(MonsterAreaHalfSize - FMath::Max(FMath::Abs(Local.X), FMath::Abs(Local.Y)), 0.0);
	};

	TArray<FVector> Placed;
	TMap<FName, int32> KindCounts;
	for (int32 Index = 0; Index < MonsterCount; ++Index)
	{
		const bool bNearModule = Index < ModuleMonsterCount && Modules.Num() > 0;
		const TSubclassOf<AMonsterBase> Kind = Picks[Index];
		const float HalfHeight = Kind->GetDefaultObject<AMonsterBase>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const float Radius = Kind->GetDefaultObject<AMonsterBase>()->GetCapsuleComponent()->GetScaledCapsuleRadius();

		// 놓을 수 있는 자리를 여러 개 모은 뒤, 이미 놓인 괴물과 시작 지점에서 가장 먼 자리를 고릅니다(가장 먼 점 뽑기).
		// 첫 자리에 바로 놓으면 운에 따라 한쪽에 몰리기 때문입니다
		TArray<FVector> Spots;
		for (int32 Try = 0; Try < MonsterSpawnTries && Spots.Num() < MonsterSpawnCandidates; ++Try)
		{
			FVector Candidate;
			if (bNearModule)
			{
				// 모듈 가장자리 밖으로 ModuleMonsterGap만큼 떨어진 둘레 어딘가
				const FMapGenSlotAssignment& Module = *Modules[Index % Modules.Num()];
				const float Angle = Rng.FRandRange(0.0f, 2.0f * PI);
				const float Distance = AMapGenAnchorSlot::GetHalfExtentCm(Module.Size) + Rng.FRandRange(ModuleMonsterGap.X, ModuleMonsterGap.Y);
				Candidate = Module.Transform.GetLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Distance;
			}
			else
			{
				Candidate = GetActorLocation() * FVector(1, 1, 0) + FVector(Rng.FRandRange(-MonsterAreaHalfSize, MonsterAreaHalfSize), Rng.FRandRange(-MonsterAreaHalfSize, MonsterAreaHalfSize), 0.0f);

				// 어느 모듈에서도 먼 빈 숲(특히 맵 가장자리)은 사람이 갈 일이 없어서 뺍니다
				if (MonsterMaxModuleDistance > 0.0f && Assignments.Num() > 0 && !Assignments.ContainsByPredicate([&](const FMapGenSlotAssignment& Entry)
					{ return FVector::Dist2D(Entry.Transform.GetLocation(), Candidate) <= MonsterMaxModuleDistance; })) continue;
			}

			if (bHasStart && FVector::Dist2D(Candidate, StartAt) < MonsterMinStartDistance) continue;
			if (Placed.ContainsByPredicate([&](const FVector& Other) { return FVector::Dist2D(Other, Candidate) < MonsterMinSpacing; })) continue;

			// 위에서 아래로 땅을 찾고, 평평하고 몸이 들어갈 자리일 때만 놓습니다
			FHitResult Ground;
			FCollisionQueryParams Query(SCENE_QUERY_STAT(MonsterSpawnGround), false, this);
			const FVector Top(Candidate.X, Candidate.Y, 100000.0f);
			if (!World->LineTraceSingleByChannel(Ground, Top, FVector(Candidate.X, Candidate.Y, -100000.0f), ECC_Visibility, Query) || Ground.ImpactNormal.Z < 0.8f) continue;
			// 지형(랜드스케이프) 위에만 놓습니다. 건물 지붕이나 소품 위에 올라가 갇히지 않게 합니다
			if (!Cast<ALandscapeProxy>(Ground.GetActor())) continue;
			const FVector Location = Ground.ImpactPoint + FVector(0.0f, 0.0f, HalfHeight + 5.0f);
			if (World->OverlapBlockingTestByChannel(Location, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, HalfHeight), Query)) continue;

			// 둘레 8방향으로 몸 굵기만큼 밀어 보고, 막힌 방향이 많으면(나무·벽 사이 좁은 틈) 버립니다
			int32 Open = 0;
			for (int32 Dir = 0; Dir < 8; ++Dir)
			{
				const FVector Out = FVector(1.0f, 0.0f, 0.0f).RotateAngleAxis(Dir * 45.0f, FVector::UpVector) * MonsterClearance;
				FHitResult Block;
				if (!World->SweepSingleByChannel(Block, Location, Location + Out, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, HalfHeight * 0.8f), Query)) ++Open;
			}
			if (Open < 6) continue;
			Spots.Add(Location);
		}

		// 가장 가까운 괴물(또는 시작 지점)까지의 거리가 가장 먼 자리부터 놓아 봅니다.
		// 맵 끝도 건너편에 괴물이 있는 것처럼 칩니다. 빼면 끝 쪽이 늘 비어 보여서 괴물이 가장자리로 몰립니다
		auto Clearance = [&](const FVector& Spot)
		{
			double Nearest = bHasStart ? FVector::Dist2D(Spot, StartAt) : TNumericLimits<double>::Max();
			for (const FVector& Other : Placed) Nearest = FMath::Min(Nearest, FVector::Dist2D(Spot, Other));
			return FMath::Min(Nearest, 2.0 * EdgeDistance(Spot));
		};
		Spots.Sort([&](const FVector& A, const FVector& B) { return Clearance(A) > Clearance(B); });
		for (const FVector& Location : Spots)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
			if (AMonsterBase* Monster = World->SpawnActor<AMonsterBase>(Kind, Location, FRotator(0.0f, Rng.FRandRange(0.0f, 360.0f), 0.0f), Params))
			{
				Placed.Add(Location);
				KindCounts.FindOrAdd(Kind->GetFName())++;
				break;
			}
		}
	}

	// 시간 제한: 오래 끌면 플레이어 주변에 괴물이 하나씩 늘어납니다
	OvertimeSpawned = 0;
	if (OvertimeStart > 0.0f && OvertimeMaxMonsters > 0)
		GetWorldTimerManager().SetTimer(OvertimeTimer, this, &AMapGenDirector::UpdateOvertime, 2.0f, true);

	FString Summary;
	for (const TPair<FName, int32>& Pair : KindCounts) Summary += FString::Printf(TEXT(" %s x%d"), *Pair.Key.ToString(), Pair.Value);
	UE_LOG(LogDimhallow, Log, TEXT("MapGenDirector: placed %d of %d monsters (%d near modules, %d within 60 m of the edge):%s"), Placed.Num(), MonsterCount,
		FMath::Min(ModuleMonsterCount, Modules.Num() > 0 ? MonsterCount : 0),
		Placed.FilterByPredicate([&](const FVector& Spot) { return EdgeDistance(Spot) < 6000.0; }).Num(), *Summary);
}

void AMapGenDirector::MovePlayersToStart()
{
	int32 Moved = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const AController* Controller = It->Get();
		if (Controller && MovePlayerToStart(Controller->GetPawn()))
		{
			++Moved;
		}
	}
	UE_LOG(LogDimhallow, Log, TEXT("MapGenDirector: moved %d players to the start module"), Moved);
}

bool AMapGenDirector::MovePlayerToStart(APawn* Pawn)
{
	if (!IsValid(Pawn) || !Pawn->IsPlayerControlled() || StartedPlayers.Contains(Pawn))
	{
		return false;
	}

	TArray<AMapGenStartPoint*> Points;
	for (TActorIterator<AMapGenStartPoint> It(GetWorld()); It; ++It)
	{
		Points.Add(*It);
	}
	if (Points.Num() == 0)
	{
		// maps without a start module keep the PlayerStart spawn, and the bought items go in front of it
		GrantBoughtItems(Pawn);
		return false;
	}
	Points.Sort([](const AMapGenStartPoint& A, const AMapGenStartPoint& B)
	{
		return A.Order != B.Order ? A.Order < B.Order : A.GetName() < B.GetName();
	});

	// the point is the floor; the pawn's origin sits half its height above it
	const AMapGenStartPoint* Point = Points[NextStartPoint++ % Points.Num()];
	const FRotator Facing(0.0f, Point->GetActorRotation().Yaw, 0.0f);
	const FVector Location = Point->GetActorLocation() + FVector(0.0f, 0.0f, Pawn->GetSimpleCollisionHalfHeight() + 2.0f);
	Pawn->TeleportTo(Location, Facing, false, true);
	if (AController* Controller = Pawn->GetController())
	{
		Controller->SetControlRotation(Facing);
		Controller->ClientSetRotation(Facing, true);
	}

	StartedPlayers.Add(Pawn);
	GrantBoughtItems(Pawn);
	return true;
}

void AMapGenDirector::GrantBoughtItems(APawn* Pawn) const
{
	// the game mode skips this on generated maps, so the shop items appear at the start module instead of where the pawn first spawned
	ADimhallowGameMode* GameMode = GetWorld()->GetAuthGameMode<ADimhallowGameMode>();
	if (GameMode && Pawn)
	{
		GameMode->GrantRoundItems(Pawn->GetController());
	}
}

void AMapGenDirector::HandleActorSpawned(AActor* Actor)
{
	APawn* Pawn = Cast<APawn>(Actor);
	if (!Pawn)
	{
		return;
	}

	// the controller possesses the pawn right after spawning it, so check on the next tick
	TWeakObjectPtr<APawn> WeakPawn = Pawn;
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, WeakPawn]()
	{
		MovePlayerToStart(WeakPawn.Get());
	}));
}

void AMapGenDirector::GeneratePreview()
{
	Generate(Seed != 0 ? Seed : FMath::RandRange(1, MAX_int32));
}

void AMapGenDirector::ClearPreview()
{
	Clear();
	ActiveSeed = 0;
}

void AMapGenDirector::BeginPlay()
{
	Super::BeginPlay();

	// the server picks the seed; clients generate when it replicates
	if (bGenerateOnBeginPlay && HasAuthority())
	{
		int32 UseSeed = Seed;
#if !UE_BUILD_SHIPPING
		// 개발용: -MapSeed=N 이면 같은 맵과 같은 무작위 흐름으로 시작해, 측정을 같은 조건에서 반복할 수 있습니다
		if (FParse::Value(FCommandLine::Get(), TEXT("MapSeed="), UseSeed) && UseSeed != 0)
		{
			FMath::RandInit(UseSeed);
		}
#endif
		// 시체 판매기 모듈은 로비 모니터에서 방장이 시체 끌기를 고르고 켠 방에서만 놓습니다. 시드와 함께 복제되어 클라이언트도 같은 맵을 만듭니다
		bCorpseLiftModules = ReadCorpseLiftSetting();
		Generate(UseSeed != 0 ? UseSeed : FMath::RandRange(1, MAX_int32));
	}
}

bool AMapGenDirector::ReadCorpseLiftSetting() const
{
#if !UE_BUILD_SHIPPING
	// 개발용: -CorpseLiftModules=1 / 0 으로 로비를 거치지 않고 켜고 끕니다
	int32 FromCommandLine = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("CorpseLiftModules="), FromCommandLine)) return FromCommandLine != 0;
#endif
	if (ARoomBank* Bank = ARoomBank::Get(this)) return Bank->AreCorpseLiftModulesOn() && !Bank->AreMonsterDropsOn();
	return bCorpseLiftModules;
}

void AMapGenDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Clear();

	Super::EndPlay(EndPlayReason);
}

void AMapGenDirector::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AMapGenDirector, ActiveSeed);
	DOREPLIFETIME(AMapGenDirector, SlotOverrides);
	DOREPLIFETIME(AMapGenDirector, bShowSlotLabels);
	DOREPLIFETIME(AMapGenDirector, bCorpseLiftModules);
}

void AMapGenDirector::OnRep_ActiveSeed()
{
	if (ActiveSeed != 0)
	{
		Generate(ActiveSeed);
	}
}

FText AMapGenDirector::GetModuleMapLabel(const FMapGenSlotAssignment& Assignment) const
{
	if (!ModuleSet || !ModuleSet->Modules.IsValidIndex(Assignment.ModuleIndex)) return FText::GetEmpty();
	const FMapGenModuleEntry& Entry = ModuleSet->Modules[Assignment.ModuleIndex];
	if (!Entry.MapLabel.IsEmpty()) return Entry.MapLabel;
	// 이름을 따로 적지 않은 모듈은 레벨 폴더 이름(/Game/MapGen/Modules/Cabin/...)으로 정합니다. 숲·공터는 이름이 없습니다(공터는 그림만 그립니다).
	const FString Path = Entry.Level.ToSoftObjectPath().GetLongPackageName();
	FString Folder = FPaths::GetPathLeaf(FPaths::GetPath(Path));
	static const TMap<FString, FText> Names = {
		{ TEXT("Cabin"), NSLOCTEXT("FieldMap", "Cabin", "오두막") },
		{ TEXT("Barn"), NSLOCTEXT("FieldMap", "Barn", "헛간") },
		{ TEXT("Church"), NSLOCTEXT("FieldMap", "Church", "교회") },
		{ TEXT("Junkyard"), NSLOCTEXT("FieldMap", "Junkyard", "쓰레기장") },
		{ TEXT("Logging"), NSLOCTEXT("FieldMap", "Logging", "벌목장") },
		{ TEXT("Well"), NSLOCTEXT("FieldMap", "Well", "우물") },
		{ TEXT("Generator"), NSLOCTEXT("FieldMap", "Generator", "발전기") },
		{ TEXT("Shelter"), NSLOCTEXT("FieldMap", "Shelter", "쉘터") },
		{ TEXT("CorpseLift"), NSLOCTEXT("FieldMap", "CorpseLift", "시체 판매기") },
	};
	if (const FText* Name = Names.Find(Folder)) return *Name;
	return FText::GetEmpty();
}

FName AMapGenDirector::GetModuleKind(const FMapGenSlotAssignment& Assignment) const
{
	if (!ModuleSet || !ModuleSet->Modules.IsValidIndex(Assignment.ModuleIndex)) return NAME_None;
	// 레벨이 들어 있는 폴더 이름(/Game/MapGen/Modules/Cabin/...)이 모듈 종류입니다.
	const FString Path = ModuleSet->Modules[Assignment.ModuleIndex].Level.ToSoftObjectPath().GetLongPackageName();
	return FName(*FPaths::GetPathLeaf(FPaths::GetPath(Path)));
}

void AMapGenDirector::UpdateOvertime()
{
	const ARoundState* Round = ARoundState::Find(GetWorld());
	if (!HasAuthority() || !Round || Round->Outcome != ERoundOutcome::Playing || Round->RoundStartServerTime < 0.0) return;
	if (OvertimeSpawned >= OvertimeMaxMonsters)
	{
		GetWorldTimerManager().ClearTimer(OvertimeTimer);
		return;
	}
	// 시간 제한이 지난 순간 한 마리, 그 뒤로 OvertimeSpawnInterval마다 한 마리
	if (Round->GetElapsedSeconds() < OvertimeStart + OvertimeSpawned * OvertimeSpawnInterval) return;
	// 자리를 못 찾으면 다음 검사(2초 뒤)에 다시 해 봅니다
	SpawnOvertimeMonster();
}

bool AMapGenDirector::SpawnOvertimeMonster()
{
	UWorld* World = GetWorld();
	const TArray<TSubclassOf<AMonsterBase>> Kinds = MonsterClasses.FilterByPredicate([](const TSubclassOf<AMonsterBase>& Kind) { return Kind != nullptr; });
	if (!HasAuthority() || !World || Kinds.Num() == 0) return false;
	TArray<ADimhallowCharacter*> Players;
	for (TActorIterator<ADimhallowCharacter> It(World); It; ++It)
		if (!It->IsOutOfPlay()) Players.Add(*It);
	if (Players.Num() == 0) return false;

	const ADimhallowCharacter* Target = Players[FMath::RandRange(0, Players.Num() - 1)];
	const TSubclassOf<AMonsterBase> Kind = Kinds[FMath::RandRange(0, Kinds.Num() - 1)];
	const UCapsuleComponent* Capsule = Kind->GetDefaultObject<AMonsterBase>()->GetCapsuleComponent();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight(), Radius = Capsule->GetScaledCapsuleRadius();
	for (int32 Try = 0; Try < 40; ++Try)
	{
		const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
		const FVector Candidate = Target->GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * FMath::FRandRange(OvertimeSpawnDistance.X, OvertimeSpawnDistance.Y);
		// 다른 사람 코앞에 나타나지 않게 합니다
		if (Players.ContainsByPredicate([&](const ADimhallowCharacter* Other) { return FVector::Dist2D(Other->GetActorLocation(), Candidate) < OvertimeSpawnDistance.X; })) continue;
		FVector Location;
		if (!FindMonsterGround(Candidate, Radius, HalfHeight, Location)) continue;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
		const FRotator Facing(0.0f, (Target->GetActorLocation() - Location).Rotation().Yaw, 0.0f);
		if (!World->SpawnActor<AMonsterBase>(Kind, Location, Facing, Params)) continue;
		++OvertimeSpawned;
		UE_LOG(LogDimhallow, Log, TEXT("[Overtime][Server] Monster %d/%d: %s, %.0f m from %s"), OvertimeSpawned, OvertimeMaxMonsters,
			*Kind->GetName(), FVector::Dist2D(Location, Target->GetActorLocation()) / 100.0f, *Target->GetName());
		return true;
	}
	return false;
}

bool AMapGenDirector::FindMonsterGround(const FVector& Candidate, float Radius, float HalfHeight, FVector& OutLocation) const
{
	// 처음 괴물을 놓을 때와 같은 기준: 평평한 지형(랜드스케이프) 위, 몸이 들어가고 둘레가 트인 곳
	const UWorld* World = GetWorld();
	FHitResult Ground;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(OvertimeMonsterGround), false, this);
	const FVector Top(Candidate.X, Candidate.Y, 100000.0f);
	if (!World->LineTraceSingleByChannel(Ground, Top, FVector(Candidate.X, Candidate.Y, -100000.0f), ECC_Visibility, Query) || Ground.ImpactNormal.Z < 0.8f) return false;
	if (!Cast<ALandscapeProxy>(Ground.GetActor())) return false;
	const FVector Location = Ground.ImpactPoint + FVector(0.0f, 0.0f, HalfHeight + 5.0f);
	if (World->OverlapBlockingTestByChannel(Location, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, HalfHeight), Query)) return false;
	int32 Open = 0;
	for (int32 Dir = 0; Dir < 8; ++Dir)
	{
		const FVector Out = FVector(1.0f, 0.0f, 0.0f).RotateAngleAxis(Dir * 45.0f, FVector::UpVector) * MonsterClearance;
		FHitResult Block;
		if (!World->SweepSingleByChannel(Block, Location, Location + Out, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, HalfHeight * 0.8f), Query)) ++Open;
	}
	if (Open < 6) return false;
	OutLocation = Location;
	return true;
}
