#include "Multiplayer/PlaytestRecorderSubsystem.h"
#include "Dimhallow.h"
#include "Interaction/GeneratorActor.h"
#include "Items/FlareItem.h"
#include "Monster/MonsterBase.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProfilingDebugging/MiscTrace.h"
#include "ProfilingDebugging/TraceAuxiliary.h"
#include "RenderTimer.h"

namespace PlaytestRecorder
{
	/** Monsters within this distance of the local player count as near, in cm */
	static constexpr double NearDistance = 5000.0;

	/** What the Insights files record. The same channels as the 12-18 playtest, plus the GPU */
	static const TCHAR* Channels = TEXT("cpu,gpu,frame,bookmark,log");

	/** Recorder of the running game, or null */
	static UPlaytestRecorderSubsystem* Get(const UWorld* World)
	{
		return World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UPlaytestRecorderSubsystem>() : nullptr;
	}
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs GPlaytestTraceCommand(
	TEXT("Playtest.Trace"),
	TEXT("Playtest.Trace [minutes]: records Insights files of this length into Saved/Playtest. 0 stops"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UPlaytestRecorderSubsystem* Recorder = PlaytestRecorder::Get(World))
		{
			const float Minutes = Args.Num() > 0 ? FCString::Atof(*Args[0]) : -1.0f;
			if (Minutes == 0.0f) Recorder->StopTrace();
			else Recorder->StartTrace(Minutes);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GPlaytestMarkCommand(
	TEXT("Playtest.Mark"),
	TEXT("Marks that the game hitched just now, same as F10"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UPlaytestRecorderSubsystem* Recorder = PlaytestRecorder::Get(World)) Recorder->MarkLag();
	}));
#endif

bool UPlaytestRecorderSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
	return false;
#else
	return !GIsEditor && !IsRunningDedicatedServer() && !IsRunningCommandlet() && Super::ShouldCreateSubsystem(Outer);
#endif
}

void UPlaytestRecorderSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	StartTime = LastFrameTime = LastLineTime = FPlatformTime::Seconds();
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ThisClass::TickRecorder));

	if (FParse::Param(FCommandLine::Get(), TEXT("PlaytestRecord")))
	{
		OpenStats();
	}

	float Minutes = -1.0f;
	if (FParse::Value(FCommandLine::Get(), TEXT("PlaytestTrace="), Minutes) || FParse::Param(FCommandLine::Get(), TEXT("PlaytestTrace")))
	{
		StartTrace(Minutes);
	}
}

void UPlaytestRecorderSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	StopTrace();
	StatsFile.Reset();

	Super::Deinitialize();
}

void UPlaytestRecorderSubsystem::EnsureFolder()
{
	if (Folder.IsEmpty())
	{
		// the process id keeps two games started in the same second on one PC apart
		Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Playtest") /
			FString::Printf(TEXT("%s_%u"), *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")), FPlatformProcess::GetCurrentProcessId()));
		IFileManager::Get().MakeDirectory(*Folder, true);
		UE_LOG(LogDimhallow, Display, TEXT("[Playtest] Recording into %s"), *Folder);
	}
}

void UPlaytestRecorderSubsystem::OpenStats()
{
	if (StatsFile) return;

	EnsureFolder();
	StatsFile.Reset(FPlatformFileManager::Get().GetPlatformFile().OpenWrite(*(Folder / TEXT("stats.csv")), false, true));
	if (!StatsFile)
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Playtest] Could not open stats.csv"));
		return;
	}

	// the byte order mark lets Excel read the names as UTF-8
	const FTCHARToUTF8 Header(TEXT("\xFEFF") TEXT("clock,seconds,trace_file,trace_seconds,player,role,map,players,fps,frame_max_ms,hitches,game_ms,render_ms,rhi_ms,gpu_ms,ping_ms,out_kbps,in_kbps,monsters,monsters_near,monsters_hunting,executions,generators,flares,memory_mb,x,y,z,events\n"));
	StatsFile->Write(reinterpret_cast<const uint8*>(Header.Get()), Header.Length());
	Sums = FFrameSums();
	LastLineTime = FPlatformTime::Seconds();
}

void UPlaytestRecorderSubsystem::StartTrace(float Minutes)
{
	StopTrace();
	EnsureFolder();
	OpenStats();
	TraceMinutes = Minutes > 0.0f ? Minutes : DefaultTraceMinutes;
	bTracePending = true;
}

void UPlaytestRecorderSubsystem::StopTrace()
{
	if (TraceMinutes > 0.0f && !bTracePending)
	{
		FTraceAuxiliary::Stop();
	}
	TraceMinutes = 0.0f;
	bTracePending = false;
}

void UPlaytestRecorderSubsystem::UpdateTrace(double Now)
{
	if (TraceMinutes <= 0.0f) return;

	if (!bTracePending && Now - TraceFileStart >= TraceMinutes * 60.0)
	{
		FTraceAuxiliary::Stop();
		bTracePending = true;
		// the next file is opened on a later frame, once the old one has been let go
		return;
	}

	if (bTracePending)
	{
		uint64 TotalBytes = 0, FreeBytes = 0;
		if (FPlatformMisc::GetDiskTotalAndFreeSpace(Folder, TotalBytes, FreeBytes) && FreeBytes < MinFreeDiskGB * 1024.0 * 1024.0 * 1024.0)
		{
			UE_LOG(LogDimhallow, Warning, TEXT("[Playtest] Insights recording stopped: the drive is almost full"));
			AddEvent(TEXT("trace_stopped_disk_full"));
			StopTrace();
			return;
		}

		const FString File = Folder / FString::Printf(TEXT("trace_%02d.utrace"), TraceIndex + 1);
		FTraceAuxiliary::FOptions Options;
		Options.bTruncateFile = true;
		// without this every file would begin with a copy of the previous file's last moments
		Options.bExcludeTail = true;
		if (FTraceAuxiliary::Start(FTraceAuxiliary::EConnectionType::File, *File, PlaytestRecorder::Channels, &Options))
		{
			++TraceIndex;
			TraceFileStart = Now;
			bTracePending = false;
			UE_LOG(LogDimhallow, Display, TEXT("[Playtest] Insights file %d started"), TraceIndex);
		}
	}
}

void UPlaytestRecorderSubsystem::MarkLag()
{
	OpenStats();
	++LagMarks;
	AddEvent(FString::Printf(TEXT("LAG_MARK_%d"), LagMarks));
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.0f, FColor::Yellow, FString::Printf(TEXT("LAG MARK %d"), LagMarks));
	}
}

void UPlaytestRecorderSubsystem::AddEvent(const FString& Event)
{
	Events.Add(Event);
	TRACE_BOOKMARK(TEXT("%s"), *Event);
}

bool UPlaytestRecorderSubsystem::TickRecorder(float DeltaTime)
{
	const double Now = FPlatformTime::Seconds();
	const double FrameMs = (Now - LastFrameTime) * 1000.0;
	LastFrameTime = Now;

	UpdateTrace(Now);

	const UGameInstance* Game = GetGameInstance();
	const UWorld* World = Game ? Game->GetWorld() : nullptr;

	if (World)
	{
		const APlayerController* Player = Game->GetFirstLocalPlayerController();
		if (Player && Player->WasInputKeyJustPressed(EKeys::F10)) MarkLag();
	}

	if (!StatsFile)
	{
		const AGameStateBase* State = World ? World->GetGameState() : nullptr;
		if (State && World->GetNetMode() != NM_Standalone && State->PlayerArray.Num() >= 2 && !FParse::Param(FCommandLine::Get(), TEXT("NoPlaytestRecord")))
		{
			OpenStats();
		}
		return true;
	}

	++Sums.Frames;
	if (FrameMs > HitchMs) ++Sums.Hitches;
	Sums.MaxFrameMs = FMath::Max(Sums.MaxFrameMs, FrameMs);
	Sums.GameMs += FPlatformTime::ToMilliseconds(GGameThreadTime);
	Sums.RenderMs += FPlatformTime::ToMilliseconds(GRenderThreadTime);
	Sums.RhiMs += FPlatformTime::ToMilliseconds(GRHIThreadTime);
	Sums.GpuMs += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());

	if (Now - LastLineTime >= 1.0)
	{
		WriteLine(Now);
	}
	return true;
}

UPlaytestRecorderSubsystem::FWorldCounts UPlaytestRecorderSubsystem::CountWorld(const UWorld* World) const
{
	FWorldCounts Counts;
	if (!World) return Counts;

	Counts.Map = World->GetMapName();
	if (const AGameStateBase* State = World->GetGameState()) Counts.Players = State->PlayerArray.Num();

	const APlayerController* Player = World->GetFirstPlayerController();
	const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	for (TActorIterator<AMonsterBase> It(World); It; ++It)
	{
		if (It->IsDead()) continue;
		++Counts.MonstersAlive;
		if (It->IsHunting()) ++Counts.MonstersHunting;
		if (It->IsExecuting()) ++Counts.Executions;
		if (Pawn && FVector::DistSquared(It->GetActorLocation(), Pawn->GetActorLocation()) < FMath::Square(PlaytestRecorder::NearDistance)) ++Counts.MonstersNear;
	}
	for (TActorIterator<AGeneratorActor> It(World); It; ++It)
	{
		if (It->IsPowered()) ++Counts.GeneratorsPowered;
	}
	for (TActorIterator<AFlareItem> It(World); It; ++It)
	{
		if (It->IsLit()) ++Counts.FlaresLit;
	}
	return Counts;
}

void UPlaytestRecorderSubsystem::WriteLine(double Now)
{
	const UGameInstance* Game = GetGameInstance();
	const UWorld* World = Game ? Game->GetWorld() : nullptr;
	const double Seconds = Now - LastLineTime;
	const FWorldCounts Counts = CountWorld(World);

	if (Counts.Map != LastCounts.Map)
	{
		AddEvent(TEXT("map_changed"));
	}
	else
	{
		if (Counts.Players != LastCounts.Players) AddEvent(FString::Printf(TEXT("players_%d"), Counts.Players));
		if (Counts.GeneratorsPowered > LastCounts.GeneratorsPowered) AddEvent(FString::Printf(TEXT("generator_on_%d"), Counts.GeneratorsPowered));
		if (Counts.FlaresLit > LastCounts.FlaresLit) AddEvent(TEXT("flare_lit"));
		if (Counts.Executions > LastCounts.Executions) AddEvent(TEXT("execution"));
		if (Counts.MonstersAlive > LastCounts.MonstersAlive) AddEvent(FString::Printf(TEXT("monsters_up_%d"), Counts.MonstersAlive - LastCounts.MonstersAlive));
		if (Counts.MonstersAlive < LastCounts.MonstersAlive) AddEvent(FString::Printf(TEXT("monsters_down_%d"), LastCounts.MonstersAlive - Counts.MonstersAlive));
	}
	LastCounts = Counts;

	// a new map has a new net driver, whose counters start again from zero
	const UNetDriver* NetDriver = World ? World->GetNetDriver() : nullptr;
	const int64 OutBytes = NetDriver ? int64(NetDriver->OutTotalBytes) : 0;
	const int64 InBytes = NetDriver ? int64(NetDriver->InTotalBytes) : 0;
	const double OutKBps = FMath::Max<int64>(OutBytes - LastOutBytes, 0) / 1024.0 / Seconds;
	const double InKBps = FMath::Max<int64>(InBytes - LastInBytes, 0) / 1024.0 / Seconds;
	LastOutBytes = OutBytes;
	LastInBytes = InBytes;

	const APlayerController* Player = Game ? Game->GetFirstLocalPlayerController() : nullptr;
	const APlayerState* PlayerState = Player ? Player->PlayerState.Get() : nullptr;
	const FVector Place = Player && Player->GetPawn() ? Player->GetPawn()->GetActorLocation() : FVector::ZeroVector;
	const FString Name = PlayerState ? PlayerState->GetPlayerName().Replace(TEXT(","), TEXT(" ")).Replace(TEXT("\""), TEXT(" ")) : FString();
	const ENetMode NetMode = World ? World->GetNetMode() : NM_Standalone;
	const TCHAR* Role = NetMode == NM_ListenServer ? TEXT("host") : NetMode == NM_Client ? TEXT("client") : TEXT("solo");
	const bool bTracing = TraceMinutes > 0.0f && !bTracePending;
	const double Frames = FMath::Max(Sums.Frames, 1);

	const FString Line = FString::Printf(TEXT("%s,%.1f,%d,%.1f,%s,%s,%s,%d,%.1f,%.1f,%d,%.2f,%.2f,%.2f,%.2f,%.0f,%.1f,%.1f,%d,%d,%d,%d,%d,%d,%.0f,%.0f,%.0f,%.0f,%s\n"),
		*FDateTime::Now().ToString(TEXT("%H:%M:%S")), Now - StartTime, bTracing ? TraceIndex : 0, bTracing ? Now - TraceFileStart : 0.0,
		*Name, Role, *Counts.Map, Counts.Players, Sums.Frames / Seconds, Sums.MaxFrameMs, Sums.Hitches,
		Sums.GameMs / Frames, Sums.RenderMs / Frames, Sums.RhiMs / Frames, Sums.GpuMs / Frames,
		PlayerState ? PlayerState->GetPingInMilliseconds() : 0.0f, OutKBps, InKBps,
		Counts.MonstersAlive, Counts.MonstersNear, Counts.MonstersHunting, Counts.Executions, Counts.GeneratorsPowered, Counts.FlaresLit,
		FPlatformMemory::GetStats().UsedPhysical / 1024.0 / 1024.0, Place.X, Place.Y, Place.Z, *FString::Join(Events, TEXT(" ")));
	const FTCHARToUTF8 Utf8(*Line);
	StatsFile->Write(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
	// a crash must not lose the seconds before it
	StatsFile->Flush();

	Events.Reset();
	Sums = FFrameSums();
	LastLineTime = Now;
}
