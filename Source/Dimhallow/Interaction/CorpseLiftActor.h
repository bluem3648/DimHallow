#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "CorpseLiftActor.generated.h"

class AMonsterBase;
class UStaticMeshComponent;
class USoundBase;
class ADimhallowCharacter;

/**
 *  Big cargo lift outside the shelter that buys monster bodies.
 *  Players drag a body onto the plate and press E: the plate sinks with the bodies, they are sold at the bottom for each monster's
 *  CorpseValue (filling the round's quota first, like the item lift), and the empty plate comes back up
 */
UCLASS()
class DIMHALLOW_API ACorpseLiftActor : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ACorpseLiftActor();

	/** What pressing E does for the local player: sell what is on the plate, or what to bring */
	virtual FText GetInteractionText_Implementation() const override;

	/** Server: starts the lift if bodies are on the plate. Returns false if nothing happened */
	bool HandleInteractionRequest(ADimhallowCharacter* Player);

	/** Returns the bodies lying on the plate now that can be sold */
	void FindCorpsesOnPlate(TArray<AMonsterBase*>& OutCorpses) const;

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Scene root */
	UPROPERTY(VisibleAnywhere, Category="Corpse Lift")
	TObjectPtr<USceneComponent> Root;

	/** Kerb and control post, the item lift's frame stretched wide */
	UPROPERTY(VisibleAnywhere, Category="Corpse Lift")
	TObjectPtr<UStaticMeshComponent> Frame;

	/** Plate the bodies lie on. It moves up and down */
	UPROPERTY(VisibleAnywhere, Category="Corpse Lift")
	TObjectPtr<UStaticMeshComponent> Plate;

	/** How many times wider than the item lift this one is. 2.8 makes a plate about 4 m across */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Corpse Lift", meta = (ClampMin = 1))
	float PlateScale = 2.8f;

	/** How far the plate sinks before the bodies are bought */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Corpse Lift", meta = (ClampMin = 10, Units = "cm"))
	float SinkDepth = 300.0f;

	/** How long the plate takes to go down, and again to come back up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Corpse Lift", meta = (ClampMin = 0.1, Units = "s"))
	float TravelTime = 3.5f;

	/** How long the empty plate waits at the bottom */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Corpse Lift", meta = (ClampMin = 0, Units = "s"))
	float BottomWait = 1.0f;

	/** How close the player has to stand to press the button */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Corpse Lift", meta = (ClampMin = 0, Units = "cm"))
	float UseDistance = 450.0f;

	/** Sound of the lift starting */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Corpse Lift|Sound")
	TObjectPtr<USoundBase> LiftSound;

	/** Sound of the bodies being bought */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Corpse Lift|Sound")
	TObjectPtr<USoundBase> SellSound;

private:
	/** Server time the current run started, or negative while idle. On every machine */
	UPROPERTY(ReplicatedUsing=OnRep_Run)
	float RunStartTime = -1.0f;

	/** Bodies riding the plate down this run. On every machine, so each lets its own limp bodies ride */
	UPROPERTY(Replicated)
	TArray<TObjectPtr<AMonsterBase>> Riders;

	/** Whether this run's bodies have been bought yet. Server only */
	bool bSold = false;

	/** Where each rider started, relative to the plate, for bodies without physics. Server only */
	TArray<float> RiderStartZ;

	/** Players who stood on the plate when it set off. They go down with it and die at the bottom. Server only */
	TArray<TObjectPtr<class ADimhallowCharacter>> PlayerRiders;

	/** Where each riding player started. Server only */
	TArray<float> PlayerRiderStartZ;

	UFUNCTION()
	void OnRep_Run();

	/** Lets the riders fall through the ground (the hole is only drawn) and rest on the plate alone */
	void LetRidersSink();

	/** Returns how far below the top the plate is at this server time */
	float GetDrop(float Now) const;

	/** Returns the server's time, the same on every machine */
	float GetServerTime() const;

	/** Half the plate's width, in world units */
	float GetHalf() const { return 70.0f * PlateScale; }

	/** Plays a sound at the lift on every machine */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlaySound(USoundBase* Sound);
};
