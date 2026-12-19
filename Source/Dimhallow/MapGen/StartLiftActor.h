// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/LiftRideSound.h"
#include "StartLiftActor.generated.h"

class AStaticMeshActor;
class UStaticMeshComponent;

/**
 *  Opening of the round in the shelter: players begin on the lowered lift in the dark, the screen fades in
 *  once loading ends and the lift carries them up its shaft into the shelter room.
 *  Drives the SM_Exit_LiftPlatform placed in the same level; the lift and the start points are placed lowered.
 *  The lift's button is only for looks here and cannot be pressed
 */
UCLASS()
class DIMHALLOW_API AStartLiftActor : public AActor
{
	GENERATED_BODY()

public:

	/** Constructor */
	AStartLiftActor();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Height the lift has risen, from 0 (placed, lowered) to LiftTravel (top of the plinth). */
	float GetLiftHeight(double ServerNow) const;

	/** Whether the lift can be called: the opening ride is over and no call is under way */
	bool IsReadyForCall(double ServerNow) const;

	/** Server: sends the lift down its shaft and brings it back up, for a teammate the revive terminal calls back. False if it is busy */
	bool CallOnServer();

	/** Server time the latest call started, or negative if the lift was never called */
	double GetCallStartTime() const { return CallStartTime; }

	/** Seconds from the start of a call until the lift stands at the bottom */
	float GetCallBottomTime() const { return CallDownTime; }

	/** Seconds a whole call takes, from leaving the top to being back up */
	float GetCallTime() const { return CallDownTime + CallWaitTime + CallRiseTime; }

	/** Floor of the deck while the lift stands at the bottom, where someone called back appears */
	FVector GetDeckBottom() const { return LiftStart.GetLocation(); }

	/** Way the lift's open side faces */
	float GetDeckYaw() const { return static_cast<float>(LiftStart.Rotator().Yaw); }

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** How often the shaft over the lift is checked for people who must pass through the map's ground */
	UPROPERTY(EditAnywhere, Category="Start|Lift", meta = (ClampMin = 0.02, Units = "s"))
	float ShaftCheckInterval = 0.1f;

	/** Half width of the shaft column, from the lift's centre. The deck is 396 cm across */
	UPROPERTY(EditAnywhere, Category="Start|Lift", meta = (ClampMin = 0, Units = "cm"))
	float ShaftHalfWidth = 210.0f;

	/** Seconds after every player finished loading before the lift starts to rise. */
	UPROPERTY(EditAnywhere, Category="Start|Lift", meta = (ClampMin = 0, Units = "s"))
	float RiseDelay = 1.5f;

	/** Seconds the lift takes to rise to the top. */
	UPROPERTY(EditAnywhere, Category="Start|Lift", meta = (ClampMin = 0.5, Units = "s"))
	float RiseTime = 7.0f;

	/** How far the lift rises from where it is placed. */
	UPROPERTY(EditAnywhere, Category="Start|Lift", meta = (ClampMin = 0, Units = "cm"))
	float LiftTravel = 135.0f;

	/** Seconds the screen takes to fade in from black once loading ends. */
	UPROPERTY(EditAnywhere, Category="Start|Lift", meta = (ClampMin = 0, Units = "s"))
	float FadeInTime = 3.0f;

	/** Without a loading screen (Play in the editor) or a round state: seconds after the start before the lift rises. */
	UPROPERTY(EditAnywhere, Category="Start|Lift", meta = (ClampMin = 0, Units = "s"))
	float FallbackStartDelay = 2.0f;

	/** Seconds a call takes to bring the lift from the top to the bottom of its shaft */
	UPROPERTY(EditAnywhere, Category="Start|Call", meta = (ClampMin = 0.5, Units = "s"))
	float CallDownTime = 3.0f;

	/** Seconds the called lift waits at the bottom before coming back up */
	UPROPERTY(EditAnywhere, Category="Start|Call", meta = (ClampMin = 0, Units = "s"))
	float CallWaitTime = 1.0f;

	/** Seconds the called lift takes to come back up */
	UPROPERTY(EditAnywhere, Category="Start|Call", meta = (ClampMin = 0.5, Units = "s"))
	float CallRiseTime = 6.0f;

	/** Lift motor while it rises, from the start of the ride */
	UPROPERTY(EditAnywhere, Category="Start|Sound")
	TObjectPtr<class USoundBase> LiftMoveSound;

	/** Lift stopping and locking at the top */
	UPROPERTY(EditAnywhere, Category="Start|Sound")
	TObjectPtr<class USoundBase> LiftArriveSound;

	/** Seconds into LiftArriveSound where the lift stops, so it starts that long before the lift reaches the top */
	UPROPERTY(EditAnywhere, Category="Start|Sound", meta = (ClampMin = 0, Units = "s"))
	float LiftArriveLead = 1.2f;

	/** How far players hear the lift */
	UPROPERTY(EditAnywhere, Category="Start|Sound", meta = (ClampMin = 1, Units = "cm"))
	float LiftSoundRadius = 3000.0f;

	/** How loud the lift is */
	UPROPERTY(EditAnywhere, Category="Start|Sound", meta = (ClampMin = 0))
	float LiftSoundVolume = 1.0f;

private:

	/** Finds the lift in this level and makes it movable. */
	void FindLift();
	/** Moves the lift and its button for the current time. */
	void UpdateLift();
	/** Local player: keeps the screen black while loading and fades it in once loading ends. */
	void UpdateFade();

	/** Button on the lift's post, for looks only: it blocks nothing and cannot be pressed. */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> LiftButton;

	/** Lift platform in this level. */
	UPROPERTY(Transient)
	TObjectPtr<AStaticMeshActor> LiftActor;

	/** Placed (lowered) transform of the lift. */
	FTransform LiftStart;

	/** Server time the lift starts rising; negative until every player finished loading. */
	UPROPERTY(Replicated)
	double RiseStartTime = -1.0;

	/** Server time the latest call started; negative until the lift is called */
	UPROPERTY(ReplicatedUsing = OnRep_CallStartTime)
	double CallStartTime = -1.0;

	/** Wakes the lift up on this machine for a new call */
	UFUNCTION()
	void OnRep_CallStartTime();

	/** Rise from 0 to 1 over a ride: it lurches off and slows to a stop */
	static float RiseCurve(float Rise);

	/** Seconds since BeginPlay, for the fallback start on maps without a round state. */
	float SecondsAlive = 0.0f;

	/** Server: whether the loading screen was up while this actor existed, so every player's loading report is coming. */
	bool bSawLoading = false;

	/** Whether this machine already started the fade in. */
	bool bFadedIn = false;

	/** The lift's motor and stop on this machine */
	FLiftRideSound RiseSound;

	/** The lift's motor going down and stopping at the bottom for a call */
	FLiftRideSound CallDownSound;

	/** The lift's motor coming back up from a call */
	FLiftRideSound CallUpSound;

	/**
	 *  The map's ground (terrain and the flat ground under it). In the shelter the lift starts below the ground, so whoever is in
	 *  the shaft over it stops colliding with the ground and rides up through it. Empty in the module preview levels
	 */
	TArray<TWeakObjectPtr<AActor>> Terrain;

	/** Bodies that currently pass through the ground */
	TSet<TWeakObjectPtr<UPrimitiveComponent>> ShaftRiders;

	/** Repeats UpdateShaftRiders */
	FTimerHandle ShaftTimer;

	/** Lets people in the shaft through the ground, and puts back those who left it */
	void UpdateShaftRiders();

	/** Makes a pawn's capsule pass through the ground, or collide with it again */
	void SetIgnoreTerrain(UPrimitiveComponent* Body, bool bIgnore) const;
};
