#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HostBenchSubsystem.generated.h"

/**
 *  Development only: measures how hard the listen server works during a round.
 *  Started with -HostBench on the host's command line. Once the map is ready and -BenchPlayers players (default 4)
 *  are in, it waits -BenchWarmup seconds (default 30), measures for -BenchSeconds seconds (default 60),
 *  logs a "[HostBench]" summary and quits the game
 */
UCLASS()
class DIMHALLOW_API UHostBenchSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	/** Only for game worlds of a host started with -HostBench */
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	/** Starts listening to the frame */
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Stops listening to the frame */
	virtual void Deinitialize() override;

	/** Waits for the round, measures it and reports */
	virtual void Tick(float DeltaTime) override;

	/** Stat id for the tick */
	virtual TStatId GetStatId() const override;

protected:

	/** Steps of the measurement */
	enum class EPhase : uint8 { WaitForRound, Warmup, Measure, Done };

	/** Current step */
	EPhase Phase = EPhase::WaitForRound;

	/** Time the current step started, in real seconds */
	double PhaseStart = 0.0;

	/** Game thread time of each measured frame, in milliseconds */
	TArray<float> GameThreadMs;

	/** Whole frame time of each measured frame, in milliseconds */
	TArray<float> FrameMs;

	/** Process CPU use of each measured frame, in percent of one core */
	TArray<float> CpuPercent;

	/** Bytes the server had sent when the measurement started */
	int64 StartOutBytes = 0;

	/** Packets the server had sent when the measurement started */
	int64 StartOutPackets = 0;

	/** Time the world started ticking this frame, in cycles. The frame rate limit waits before this, so it isn't counted */
	uint64 WorkStartCycles = 0;

	/** Time the previous frame ended, in seconds */
	double LastFrameEnd = 0.0;

	/** Handles of the frame listeners */
	FDelegateHandle TickStartHandle;
	FDelegateHandle EndFrameHandle;

	/** Remembers when the world starts ticking */
	void HandleWorldTickStart(UWorld* InWorld, ELevelTick TickType, float DeltaSeconds);

	/** Records the frame's work time while measuring */
	void HandleEndFrame();

	/** Starts the next step */
	void SetPhase(EPhase NewPhase);

	/** Returns true when the map is built and enough players have arrived */
	bool IsRoundReady() const;

	/** Logs the result and quits */
	void Report();
};
