#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PlaytestRecorderSubsystem.generated.h"

class IFileHandle;

/**
 *  Development only: records how a multiplayer playtest performs, into Saved/Playtest/<start time>.
 *  - stats.csv: one light line per second (frame times, ping, monsters, events). Starts by itself once two players are in,
 *    or right away with -PlaytestRecord. -NoPlaytestRecord turns it off
 *  - trace_NN.utrace: full Unreal Insights recording, cut into a new file every few minutes so each file stays small enough
 *    to open. Only with -PlaytestTrace[=minutes] or the Playtest.Trace console command
 *  F10 marks the moment the player felt a hitch
 */
UCLASS(Config=Game)
class DIMHALLOW_API UPlaytestRecorderSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	/** Not made in shipping builds, in the editor or on a dedicated server */
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	/** Reads the command line and starts watching the frames */
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Closes the files */
	virtual void Deinitialize() override;

	/** Starts the cut Insights recording, with a new file every Minutes */
	void StartTrace(float Minutes);

	/** Stops the Insights recording */
	void StopTrace();

	/** Writes that the player felt a hitch now */
	void MarkLag();

protected:

	/** Length of one Insights file when the command line gives none */
	UPROPERTY(Config, EditAnywhere, Category="Playtest", meta = (ClampMin = 0.1, Units = "min"))
	float DefaultTraceMinutes = 5.0f;

	/** The Insights recording stops when the drive has less than this left */
	UPROPERTY(Config, EditAnywhere, Category="Playtest", meta = (ClampMin = 0, Units = "GB"))
	float MinFreeDiskGB = 10.0f;

	/** A frame longer than this counts as a hitch in the light recording */
	UPROPERTY(Config, EditAnywhere, Category="Playtest", meta = (ClampMin = 1, Units = "ms"))
	float HitchMs = 50.0f;

	/** Sums of the frames since the last written line */
	struct FFrameSums
	{
		/** Number of frames */
		int32 Frames = 0;
		/** Number of frames longer than HitchMs */
		int32 Hitches = 0;
		/** Longest frame, in milliseconds */
		double MaxFrameMs = 0.0;
		/** Summed game thread, render thread, RHI thread and GPU times, in milliseconds */
		double GameMs = 0.0, RenderMs = 0.0, RhiMs = 0.0, GpuMs = 0.0;
	};

	/** What the world looked like at the last written line. The differences become events */
	struct FWorldCounts
	{
		int32 Players = 0;
		int32 MonstersAlive = 0;
		int32 MonstersNear = 0;
		int32 MonstersHunting = 0;
		int32 Executions = 0;
		int32 GeneratorsPowered = 0;
		int32 FlaresLit = 0;
		FString Map;
	};

	/** Handle of the every-frame callback */
	FTSTicker::FDelegateHandle TickHandle;

	/** Folder of this recording. Empty until something is recorded */
	FString Folder;

	/** Open stats.csv */
	TUniquePtr<IFileHandle> StatsFile;

	/** Frames since the last line */
	FFrameSums Sums;

	/** World at the last line */
	FWorldCounts LastCounts;

	/** Events since the last line */
	TArray<FString> Events;

	/** Real time the recording started, the last frame ended and the last line was written, in seconds */
	double StartTime = 0.0, LastFrameTime = 0.0, LastLineTime = 0.0;

	/** Real time the current Insights file started, in seconds */
	double TraceFileStart = 0.0;

	/** Length of one Insights file, in minutes. 0 while not recording */
	float TraceMinutes = 0.0f;

	/** Number of the current Insights file */
	int32 TraceIndex = 0;

	/** Number of hitches the player marked */
	int32 LagMarks = 0;

	/** The next Insights file still has to be opened */
	bool bTracePending = false;

	/** Bytes the net driver had sent and received at the last line */
	int64 LastOutBytes = 0, LastInBytes = 0;

	/** Runs every frame, also while a map loads */
	bool TickRecorder(float DeltaTime);

	/** Makes the folder of this recording if there is none yet */
	void EnsureFolder();

	/** Opens stats.csv and writes the column names */
	void OpenStats();

	/** Writes one line of stats.csv */
	void WriteLine(double Now);

	/** Counts what matters for the frame rate */
	FWorldCounts CountWorld(const UWorld* World) const;

	/** Adds an event to the next line and to the Insights file */
	void AddEvent(const FString& Event);

	/** Opens the next Insights file, and ends the old one when it is long enough */
	void UpdateTrace(double Now);
};
