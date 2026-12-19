// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "ReviveTerminalActor.generated.h"

class ADimhallowCharacter;
class AStartLiftActor;
class UPointLightComponent;
class USoundBase;
class UStaticMeshComponent;

/**
 *  Crew call terminal next to the shelter's start lift. Paying from the room money (ARoomBank) calls back a teammate who
 *  died for good: the start lift goes down its shaft, the teammate appears on it at the bottom with empty hands, and it
 *  brings them back up. No keepsake is needed, there is no limit per round and the price never changes.
 *  If nobody can be brought back by the time the lift is at the bottom (they left, or the church altar got there first),
 *  the money goes back to the room. Drives the AStartLiftActor placed in the same level
 */
UCLASS()
class DIMHALLOW_API AReviveTerminalActor : public AActor, public IInteractable
{
	GENERATED_BODY()

	/** The terminal. Its mesh is set on the placed actor. Blocks the interaction line, so looking at it is enough */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Red warning light on top, flashing while the lift is on its way */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPointLightComponent> Beacon;

public:

	/** Constructor */
	AReviveTerminalActor();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual FText GetInteractionText_Implementation() const override;

	/** Returns the prompt for a player looking at it. bOutActionable is true if pressing E does something */
	FText GetPromptFor(const ADimhallowCharacter* Character, bool& bOutActionable) const;

	/** Server: the player pressed E on it. Checks that they look at it from close enough, takes the money and calls the lift */
	bool HandleInteractionRequest(ADimhallowCharacter* Character);

	/** Returns the dead teammate a call would bring back now, or null */
	ADimhallowCharacter* FindDeadTeammate() const;

	/** Returns the money one call costs */
	UFUNCTION(BlueprintPure, Category="Revive")
	int32 GetPrice() const { return Price; }

protected:

	virtual void BeginPlay() override;

	/** Money taken from the room for one call. The same every time */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Revive", meta = (ClampMin = 0))
	int32 Price = 300;

	/** Brightness of the warning light at the top of each flash */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Revive|Look", meta = (ClampMin = 0))
	float BeaconIntensity = 2500.0f;

	/** Flashes of the warning light per second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Revive|Look", meta = (ClampMin = 0.1, Units = "Hz"))
	float BeaconRate = 1.5f;

	/** Button pressed and paid. Heard around the terminal */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Revive|Sound")
	TObjectPtr<USoundBase> CallSound;

	/** How far the terminal is heard */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Revive|Sound", meta = (ClampMin = 1, Units = "cm"))
	float SoundRadius = 2000.0f;

private:

	/** Finds the start lift in this level */
	void FindLift();

	/** Returns the server's clock on this machine */
	double ServerNow() const;

	/** Server: the lift stands at the bottom; brings the teammate back on it, or pays the room back */
	void ArriveOnServer();

	/** Plays the call sound here on every machine */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayCall();

	/** Start lift in this level */
	UPROPERTY(Transient)
	TObjectPtr<AStartLiftActor> Lift;

	/** Teammate on the way back, while the lift is called */
	UPROPERTY(Replicated)
	TObjectPtr<ADimhallowCharacter> Returning;

	/** Their name, for the prompt */
	UPROPERTY(Replicated)
	FString ReturningName;

	/** Server: money taken for the call under way, paid back if nobody comes */
	int32 Charged = 0;
};
