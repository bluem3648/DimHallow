// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/LiftRideSound.h"
#include "StartLiftActor.generated.h"

class AStaticMeshActor;
class UStaticMeshComponent;

/**
 *  Opening of the round in the start module: players begin on the lowered lift in the dark, the screen fades in
 *  once loading ends and the lift carries them up to the top of the plinth.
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

protected:

	virtual void BeginPlay() override;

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

	/** Seconds since BeginPlay, for the fallback start on maps without a round state. */
	float SecondsAlive = 0.0f;

	/** Server: whether the loading screen was up while this actor existed, so every player's loading report is coming. */
	bool bSawLoading = false;

	/** Whether this machine already started the fade in. */
	bool bFadedIn = false;

	/** The lift's motor and stop on this machine */
	FLiftRideSound RiseSound;
};
