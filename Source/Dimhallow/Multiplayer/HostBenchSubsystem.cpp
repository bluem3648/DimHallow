#include "Multiplayer/HostBenchSubsystem.h"
#include "Dimhallow.h"
#include "MapGen/MapGenDirector.h"
#include "Monster/MonsterBase.h"
#include "Items/ItemBase.h"
#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "Engine/NetworkObjectList.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"

namespace HostBench
{
	/** Reads a number from the command line, or Default when it isn't there */
	static float GetParam(const TCHAR* Name, float Default)
	{
		float Value = Default;
		FParse::Value(FCommandLine::Get(), Name, Value);
		return Value;
	}

	/** Average of the values */
	static float Average(const TArray<float>& Values)
	{
		double Sum = 0.0;
		for (const float Value : Values) Sum += Value;
		return Values.Num() > 0 ? static_cast<float>(Sum / Values.Num()) : 0.0f;
	}

	/** Value below which Fraction of the values fall */
	static float Percentile(TArray<float> Values, float Fraction)
	{
		if (Values.Num() == 0) return 0.0f;
		Values.Sort();
		return Values[FMath::Clamp(FMath::FloorToInt(Fraction * (Values.Num() - 1)), 0, Values.Num() - 1)];
	}
}

bool UHostBenchSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
	return false;
#else
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && FParse::Param(FCommandLine::Get(), TEXT("HostBench")) && Super::ShouldCreateSubsystem(Outer);
#endif
}

void UHostBenchSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	TickStartHandle = FWorldDelegates::OnWorldTickStart.AddUObject(this, &ThisClass::HandleWorldTickStart);
	EndFrameHandle = FCoreDelegates::OnEndFrame.AddUObject(this, &ThisClass::HandleEndFrame);
	SetPhase(EPhase::WaitForRound);
}

void UHostBenchSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldTickStart.Remove(TickStartHandle);
	FCoreDelegates::OnEndFrame.Remove(EndFrameHandle);

	Super::Deinitialize();
}

TStatId UHostBenchSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UHostBenchSubsystem, STATGROUP_Tickables);
}

void UHostBenchSubsystem::SetPhase(EPhase NewPhase)
{
	Phase = NewPhase;
	PhaseStart = FPlatformTime::Seconds();
}

bool UHostBenchSubsystem::IsRoundReady() const
{
	const UWorld* World = GetWorld();
	const AMapGenDirector* Director = AMapGenDirector::Find(World);
	const AGameStateBase* State = World->GetGameState();
	const int32 Players = FMath::RoundToInt(HostBench::GetParam(TEXT("BenchPlayers="), 4.0f));

	return World->GetNetMode() == NM_ListenServer && Director && Director->IsMapReady() && State && State->PlayerArray.Num() >= Players;
}

void UHostBenchSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const double Elapsed = FPlatformTime::Seconds() - PhaseStart;

	switch (Phase)
	{
	case EPhase::WaitForRound:
		if (IsRoundReady())
		{
			UE_LOG(LogDimhallow, Display, TEXT("[HostBench] Round ready, warming up"));
			SetPhase(EPhase::Warmup);
		}
		else if (Elapsed > 600.0)
		{
			UE_LOG(LogDimhallow, Error, TEXT("[HostBench] The round never got ready"));
			SetPhase(EPhase::Done);
			GEngine->Exec(GetWorld(), TEXT("quit"));
		}
		break;

	case EPhase::Warmup:
		if (Elapsed >= HostBench::GetParam(TEXT("BenchWarmup="), 30.0f))
		{
			const UNetDriver* NetDriver = GetWorld()->GetNetDriver();
			StartOutBytes = NetDriver ? NetDriver->OutTotalBytes : 0;
			StartOutPackets = NetDriver ? NetDriver->OutTotalPackets : 0;
			GameThreadMs.Reset();
			FrameMs.Reset();
			CpuPercent.Reset();
			UE_LOG(LogDimhallow, Display, TEXT("[HostBench] Measuring"));
			SetPhase(EPhase::Measure);
		}
		break;

	case EPhase::Measure:
		if (Elapsed >= HostBench::GetParam(TEXT("BenchSeconds="), 60.0f))
		{
			Report();
		}
		break;

	default:
		break;
	}
}

void UHostBenchSubsystem::HandleWorldTickStart(UWorld* InWorld, ELevelTick TickType, float DeltaSeconds)
{
	if (InWorld == GetWorld())
	{
		WorkStartCycles = FPlatformTime::Cycles64();
	}
}

void UHostBenchSubsystem::HandleEndFrame()
{
	const double Now = FPlatformTime::Seconds();

	if (Phase == EPhase::Measure && WorkStartCycles != 0)
	{
		GameThreadMs.Add(static_cast<float>(FPlatformTime::ToMilliseconds64(FPlatformTime::Cycles64() - WorkStartCycles)));
		FrameMs.Add(static_cast<float>((Now - LastFrameEnd) * 1000.0));
		// share of one core used by the whole process, worker threads included (navmesh building runs there)
		CpuPercent.Add(FPlatformTime::GetCPUTime().CPUTimePctRelative);
	}

	WorkStartCycles = 0;
	LastFrameEnd = Now;
}

void UHostBenchSubsystem::Report()
{
	UWorld* World = GetWorld();
	const UNetDriver* NetDriver = World->GetNetDriver();
	const double Seconds = FMath::Max(FPlatformTime::Seconds() - PhaseStart, 1.0);

	int32 Monsters = 0;
	for (TActorIterator<AMonsterBase> It(World); It; ++It)
	{
		if (!It->IsDead()) ++Monsters;
	}

	int32 Items = 0;
	for (TActorIterator<AItemBase> It(World); It; ++It) ++Items;

	const int32 NetObjects = NetDriver ? NetDriver->GetNetworkObjectList().GetAllObjects().Num() : 0;
	const int32 ActiveNetObjects = NetDriver ? NetDriver->GetNetworkObjectList().GetActiveObjects().Num() : 0;
	const double KBps = NetDriver ? (NetDriver->OutTotalBytes - StartOutBytes) / 1024.0 / Seconds : 0.0;
	const double Pps = NetDriver ? (NetDriver->OutTotalPackets - StartOutPackets) / Seconds : 0.0;

	UE_LOG(LogDimhallow, Display, TEXT("[HostBench] frames=%d gt_avg=%.2fms gt_p50=%.2fms gt_p95=%.2fms gt_p99=%.2fms frame_avg=%.2fms cpu_avg=%.1f%% out=%.1fKB/s packets=%.1f/s monsters=%d items=%d netobjects=%d active=%d clients=%d"),
		GameThreadMs.Num(), HostBench::Average(GameThreadMs), HostBench::Percentile(GameThreadMs, 0.5f), HostBench::Percentile(GameThreadMs, 0.95f),
		HostBench::Percentile(GameThreadMs, 0.99f), HostBench::Average(FrameMs), HostBench::Average(CpuPercent), KBps, Pps,
		Monsters, Items, NetObjects, ActiveNetObjects, NetDriver ? NetDriver->ClientConnections.Num() : 0);

	SetPhase(EPhase::Done);
	GEngine->Exec(World, TEXT("quit"));
}
