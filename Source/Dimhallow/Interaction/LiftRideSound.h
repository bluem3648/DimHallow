#pragma once

#include "CoreMinimal.h"

class UAudioComponent;
class USceneComponent;
class USoundBase;

/**
 *  Plays a lift's motor for one ride on this machine: the run starts as the ride starts, and the stop-and-lock clip
 *  takes over so its clank lands when the lift arrives. Driven from the ride's clock, so every machine plays it in step.
 *  A ride already under way when this machine first sees it (someone joining late) stays silent
 */
struct FLiftRideSound
{
	/** What to play and how */
	struct FSettings
	{
		/** Motor running, from the start. Cut short by the arrival clip, or by leaving the map */
		USoundBase* Move = nullptr;
		/** Stopping and locking at the top. Leave empty for a ride with no arrival, such as the escape going down */
		USoundBase* Arrive = nullptr;
		/** How far into Arrive the lift stops, so Arrive starts that long before the ride ends */
		float ArriveLead = 1.2f;
		/** How far players hear it */
		float Radius = 3000.0f;
		/** How loud it is */
		float Volume = 1.0f;
	};

	/**
	 *  Starts, hands over or leaves the sound for the ride's time. Elapsed is seconds since the ride started,
	 *  negative before it; Duration is how long the ride takes. AttachTo carries the sound along with the lift
	 */
	void Update(const UObject* WorldContext, USceneComponent* AttachTo, float Elapsed, float Duration, const FSettings& Settings);

	/** Stops the sound and forgets the ride, so the next one plays from the start */
	void Reset();

private:
	/** The motor, while it runs */
	TWeakObjectPtr<UAudioComponent> MoveAudio;
	/** If true, this ride's motor has been started (or the ride was missed) */
	bool bStarted = false;
	/** If true, this ride's arrival has been played (or missed) */
	bool bArrived = false;
};
