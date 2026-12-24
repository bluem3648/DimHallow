// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "Interaction/LiftRideSound.h"
#include "Interaction/LiftCage.h"
#include "LobbyLiftActor.generated.h"

class AStaticMeshActor;
class ADimhallowCharacter;
class UStaticMesh;
class UStaticMeshComponent;
class USoundBase;

/**
 *  Starts the game from the lobby's lift room: once every player stands on the lift, the button on the lift's post
 *  offers to start the game. Pressing it carries the lift up while the screens fade to black, then the host starts the game.
 *  Drives the SM_Lobby_LiftPlatform placed in the lobby level; the game mode spawns this actor
 */
UCLASS()
class DIMHALLOW_API ALobbyLiftActor : public AActor, public IInteractable
{
	GENERATED_BODY()
	friend class FLiftCageTest;

public:

	/** Constructor */
	ALobbyLiftActor();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual FText GetInteractionText_Implementation() const override;

	/** Server: the button was pressed. Starts the ride if every player is aboard and the presser is on the lift looking at the button */
	UFUNCTION(BlueprintCallable, Category="Lobby")
	bool TryDepart(ADimhallowCharacter* Character);

	/** Whether a character stands on the lift deck */
	bool IsOnLift(const ADimhallowCharacter* Character) const;

	/** Whether this level has a lift for this actor to drive */
	bool HasLift() const { return LiftActor != nullptr; }

	/** Whether the lift has left and is carrying the party away */
	bool HasDeparted() const { return DepartTime >= 0.0; }

protected:

	virtual void BeginPlay() override;

	/** How far the lift rises once it departs */
	UPROPERTY(EditAnywhere, Category="Lobby|Lift", meta = (ClampMin = 0, Units = "cm"))
	float LiftTravel = 300.0f;

	/** Seconds the lift takes to rise all the way */
	UPROPERTY(EditAnywhere, Category="Lobby|Lift", meta = (ClampMin = 0.5, Units = "s"))
	float RiseTime = 6.0f;

	/** Seconds the screens take to fade to black after departing. The game starts once they are black */
	UPROPERTY(EditAnywhere, Category="Lobby|Lift", meta = (ClampMin = 0.1, Units = "s"))
	float DepartFadeTime = 3.0f;

	/** Seconds after departing with no game starting (it failed) before the lift comes back down and the screens clear */
	UPROPERTY(EditAnywhere, Category="Lobby|Lift", meta = (ClampMin = 1, Units = "s"))
	float FailResetTime = 6.0f;

	/** Farthest the presser's eyes may be from the button */
	UPROPERTY(EditAnywhere, Category="Lobby|Lift", meta = (ClampMin = 0, Units = "cm"))
	float ButtonReach = 250.0f;

	/** Lift motor while it rises */
	UPROPERTY(EditAnywhere, Category="Lobby|Sound")
	TObjectPtr<USoundBase> LiftMoveSound;

	/** Monitor beside the lift where the host picks the map. Every machine spawns its own; none is replicated */
	UPROPERTY(EditAnywhere, Category="Lobby|Map Monitor")
	TSubclassOf<class ALobbyMapMonitor> MapMonitorClass;

	/** Where the map monitor stands, in the lift's space: past the button post, facing the lift (+X) */
	UPROPERTY(EditAnywhere, Category="Lobby|Map Monitor", meta = (Units = "cm"))
	FVector MapMonitorOffset = FVector(-265.0f, 0.0f, 0.0f);

	/** Turn of the map monitor from facing the lift's +X */
	UPROPERTY(EditAnywhere, Category="Lobby|Map Monitor", meta = (Units = "deg"))
	float MapMonitorYaw = 0.0f;

	/** How far players hear the lift */
	UPROPERTY(EditAnywhere, Category="Lobby|Sound", meta = (ClampMin = 1, Units = "cm"))
	float LiftSoundRadius = 3000.0f;

	/** How loud the lift is */
	UPROPERTY(EditAnywhere, Category="Lobby|Sound", meta = (ClampMin = 0))
	float LiftSoundVolume = 1.0f;

private:

	/** Finds the lift in this level and makes it movable */
	void FindLift();
	/** Moves the lift and the button for the current time, plays the motor and fades the screen on this machine */
	void UpdateLift();
	/** Server: starts the game once the screens are black */
	void FinishDeparture();
	/** Server: whether pressing the button may start the game now */
	bool CanDepartOnServer() const;
	/** Server time shared by every machine */
	double GetServerTime() const;
	/** Height the lift has risen for the given server time */
	float GetLiftHeight(double Now) const;
	/** Counts players aboard and players in the lobby */
	void CountRiders(int32& OutAboard, int32& OutPlayers) const;

	/** Exit lift model, which has the button post the lobby lift model lacks. The lobby lift is switched to it to look the same */
	UPROPERTY(EditAnywhere, Category="Lobby|Lift")
	TObjectPtr<UStaticMesh> ExitLiftPlatform;

	/** Button on the lift's post, moving with the lift like the exit lift's */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> LiftButton;

	/** Invisible walls that keep the riders on the lift while it rises */
	UPROPERTY(EditAnywhere, Category="Lobby|Lift")
	FLiftCage Cage;

	/** Map monitor this machine spawned */
	UPROPERTY(Transient)
	TObjectPtr<class ALobbyMapMonitor> MapMonitor;

	/** Lift platform in this level */
	UPROPERTY(Transient)
	TObjectPtr<AStaticMeshActor> LiftActor;

	/** Placed transform of the lift */
	FTransform LiftStart;

	/** Server time the lift departed; negative while it waits */
	UPROPERTY(Replicated)
	double DepartTime = -1.0;

	/** Server time the button was last pressed, for its push-in */
	UPROPERTY(Replicated)
	double ButtonPressedAt = -1.0;

	/** Whether the server would start the game if the button were pressed, for the prompt on every machine */
	UPROPERTY(Replicated)
	bool bCanDepart = false;

	/** Whether the server already asked to start the game for this ride */
	bool bStartRequested = false;

	/** Whether this machine's screen is fading out for the current ride */
	bool bFadedOut = false;

	/** Timer that starts the game once the screens are black */
	FTimerHandle DepartTimer;

	/** The lift's motor on this machine */
	FLiftRideSound RideSound;
};
