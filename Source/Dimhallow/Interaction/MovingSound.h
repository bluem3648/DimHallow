#pragma once

#include "CoreMinimal.h"

class UAudioComponent;
class USceneComponent;
class USoundBase;

/**
 *  Plays a looping sound on this machine while something slides or rolls along the ground, louder the faster it goes.
 *  Works from how far the body moved, so clients that only follow the server's movement hear it too
 */
struct FMovingSound
{
	/** Every frame while the thing may move: starts, sets the loudness of or fades out the loop. Radius is how far players hear it */
	void Update(USceneComponent* Body, USoundBase* Loop, float DeltaSeconds, float FullVolumeSpeed, float Radius, float Volume = 1.0f);

	/** Fades the loop out and forgets where the body was */
	void Stop();

private:
	/** The loop, while it plays */
	TWeakObjectPtr<UAudioComponent> Audio;
	/** Body followed, so a different one starts afresh */
	TWeakObjectPtr<USceneComponent> Followed;
	/** Where the body was last frame */
	FVector LastSpot = FVector::ZeroVector;
	/** Smoothed ground speed, cm/s */
	float Speed = 0.0f;
	/** Seconds until the loop may be started again, so a loop that could not play is not tried every frame */
	float RetryDelay = 0.0f;
};
