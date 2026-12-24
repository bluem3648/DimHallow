#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "SellMachineActor.generated.h"

class ADimhallowCharacter;
class AItemBase;
class AValuableItem;
class UStaticMeshComponent;

/**
 *  Sell lift set into the shelter floor that buys valuables, such as coins and totems, from players.
 *  Players lay the item in their hands on the plate with E, and take it back off the same way, until someone
 *  presses the red button on the control post. The plate then drops down the shaft, fast, carrying everything
 *  standing on it, and comes back up a moment later with whatever the machine would not buy: anything that is
 *  not a valuable, and anything listed in ImportantItemClasses. Nothing is ever thrown out of the opening.
 *  The top of the shaft is survivable: down to SafeDepth you can ride the plate, or fall in, and come back up
 *  on it. Past that nobody comes back, riders included. The machine never says what is down there.
 *  Selling runs on the server: the item is destroyed and its price goes straight into the room money (ARoomBank),
 *  and is counted in the round's takings (ARoundState::SoldValue) for the results. Like every change during a round
 *  it is saved when the round is settled, and lost if the round is left halfway. The button does nothing outside a round
 */
UCLASS(Blueprintable)
class DIMHALLOW_API ASellMachineActor : public AActor, public IInteractable
{
	GENERATED_BODY()

protected:

	/** Floor of the actor, at the centre of the opening. Its front, where players stand, faces +X */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<USceneComponent> Root;

	/** Kerb, shaft, guide rails and control post: everything that does not move */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UStaticMeshComponent> Frame;

	/** The plate that fills the opening and rides down the shaft */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shop")
	TObjectPtr<UStaticMeshComponent> Plate;

	/** How often the column over the opening is checked for people who must pass through the ground */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Lift", meta = (ClampMin = 0.02, Units = "s"))
	float ShaftCheckInterval = 0.1f;

	/**
	 *  The map's ground (terrain and the flat ground under it). The terrain runs right through the floor, so whoever is in the column
	 *  over the opening stops colliding with it and can ride the plate down (and die deep in the shaft) instead of standing on
	 *  invisible ground. Empty in the module preview levels
	 */
	TArray<TWeakObjectPtr<AActor>> Terrain;

	/** Bodies that currently pass through the ground */
	TSet<TWeakObjectPtr<UPrimitiveComponent>> ShaftRiders;

	/** Repeats UpdateShaftRiders */
	FTimerHandle ShaftTimer;

	/** Lets people in the column over the opening through the ground, and puts back those who left it */
	void UpdateShaftRiders();

	/** Digs the terrain away over the frame so the shaft shows, and sizes Shaft */
	virtual void BeginPlay() override;

	/** Puts back the terrain dug away for this lift */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Makes a pawn's capsule pass through the terrain, or collide with it again */
	void SetIgnoreTerrain(UPrimitiveComponent* Body, bool bIgnore) const;

public:

	/** Constructor */
	ASellMachineActor();

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Moves the plate everywhere, and on the server carries what rides it and settles up at the bottom */
	virtual void Tick(float DeltaSeconds) override;

	/** Returns what pressing E does from where the local player is looking: lay an item down, or press the button */
	virtual FText GetInteractionText_Implementation() const override;

	/** Server: runs the part of the machine the player is looking at. Returns false if nothing happened */
	bool HandleInteractionRequest(ADimhallowCharacter* Player);

	/** Server: lays the item in the player's hands on the plate. Returns false if it does not fit or there is nothing to lay down */
	bool TryPlace(ADimhallowCharacter* Player);

	/** Server: sends the plate down, which sells what rides it. Returns false outside a round or while it is away */
	bool TryPressButton(ADimhallowCharacter* Player);

	/** Returns the item in the character's hands that could be laid on the plate, or null */
	static AItemBase* GetPlaceableItem(const ADimhallowCharacter* Character);

	/** Returns the valuable in the character's hands, or null when they hold nothing that can be sold */
	static AValuableItem* GetSellableItem(const ADimhallowCharacter* Character);

	/** True while the plate is anywhere but flush with the floor */
	bool IsRunning() const { return bDown || PlateDrop > 0.0f; }

	/**
	 *  Server: the round's quota is filled. The plate goes down on its own as soon as it is up (or picks the card up at the bottom
	 *  if it is already on its way down) and brings the escape keycard back up
	 */
	void RequestKeycard();

	/** Quota monitor put beside the lift on this machine. Placed by QuotaMonitorOffset and QuotaMonitorYaw, in the machine's space */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Quota")
	TSubclassOf<class AQuotaMonitor> QuotaMonitorClass;

	/** Where the quota console stands, from the centre of the opening: on the floor against the back wall to the right of the lift */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Quota", meta = (Units = "cm"))
	FVector QuotaMonitorOffset = FVector(339.0f, -144.0f, 0.0f);

	/** Which way the quota monitor's screen faces, from the machine's front */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Quota", meta = (Units = "deg"))
	float QuotaMonitorYaw = 90.0f;

	/** Played at the machine as the plate sets off on its own to fetch the keycard */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Shop|Sound")
	TObjectPtr<class USoundBase> KeycardSound;

	/** Items the machine refuses to buy, such as the ones a round cannot be finished without. They ride back up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Sell")
	TArray<TSubclassOf<AItemBase>> ImportantItemClasses;

	/** How far the plate drops. Deep enough to swallow a standing player whole */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Lift", meta = (ClampMin = 40, Units = "cm"))
	float LiftDepth = 1200.0f;

	/** How fast the plate drops. Fast enough that stepping off in time takes a quick player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Lift", meta = (ClampMin = 10, Units = "cm/s"))
	float LowerSpeed = 440.0f;

	/** How fast the plate comes back up, carrying what was not bought */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Lift", meta = (ClampMin = 10, Units = "cm/s"))
	float RaiseSpeed = 600.0f;

	/** How long the plate waits at the bottom before coming back up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Lift", meta = (ClampMin = 0, Units = "s"))
	float BottomHoldTime = 0.9f;

	/**
	 *  How deep the shaft can be ridden and come back from. Down to here nobody is hurt, whether they
	 *  rode the plate or fell in; past it everyone dies, riders included. Nothing says what is down
	 *  there, which is the point: the machine only sells, and the bottom of its shaft is not for people
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shop|Lift", meta = (ClampMin = 0, Units = "cm"))
	float SafeDepth = 600.0f;

	/** Played where the item lands as it is laid on the plate */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Shop|Sound")
	TObjectPtr<class USoundBase> PlaceSound;

	/** Played at the machine as the plate starts moving, each way */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Shop|Sound")
	TObjectPtr<class USoundBase> LiftSound;

	/** Played at the machine as something is sold */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Shop|Sound")
	TObjectPtr<class USoundBase> SellSound;

	/** Played at the machine when the plate comes back up with something the machine would not buy */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Shop|Sound")
	TObjectPtr<class USoundBase> RejectSound;

protected:

	/** True once the button has been pressed, until the machine lets the plate come back up. Drives the plate everywhere */
	UPROPERTY(ReplicatedUsing = OnRep_Down)
	bool bDown = false;

	/** How far the plate is below the floor right now, on this machine */
	float PlateDrop = 0.0f;

	/** True once the bottom has been reached and everything down there has been bought or kept */
	bool bSettled = false;

	/** How long the plate has stood at the bottom since it settled up */
	float HoldTime = 0.0f;

	/** Server: the keycard is to be fetched on the next trip, or picked up at the bottom of this one */
	bool bKeycardPending = false;

	/** Server: the keycard rides the plate on its way up */
	UPROPERTY()
	TObjectPtr<AItemBase> KeycardRider;

	/** The quota monitor beside the lift on this machine */
	UPROPERTY(Transient)
	TObjectPtr<class AQuotaMonitor> QuotaMonitor;

	/** Server: sends the plate down with whatever stands on it */
	void StartRun();

	/** Items riding the plate, moved by the server. What is left after the bottom comes back up */
	UPROPERTY()
	TArray<TObjectPtr<AItemBase>> Riders;

	/** Starts the plate moving on a machine that just heard the button, or that the plate is coming back */
	UFUNCTION()
	void OnRep_Down();

	/** Moves the plate towards the floor or the bottom of the shaft. Returns how far it moved, downwards positive */
	float MovePlate(float DeltaSeconds);

	/** Server: takes everything standing on the plate along for the ride */
	void TakeRiders();

	/** Server: moves what rides the plate by the same amount the plate moved */
	void CarryRiders(float DeltaDrop);

	/**
	 *  Server: adds whatever has come to lie on the plate since it left, such as the things a player drops when they die on the way down,
	 *  so it rides with the plate instead of being left hanging in the shaft
	 */
	void GatherNewRiders();

	/** Server: at the bottom, kills whoever rode down and then buys what it buys. The rest stays on for the way up */
	void SettleBottom();

	/** Server: kills everyone whose feet are past SafeDepth, riding the plate or not. Depth alone decides */
	void KillDeepInShaft();

	/** Server: pays the valuable's price into the room money, counts it in the round's takings and destroys it. False for anything it will not buy */
	bool Buy(AItemBase* Item);

	/** Returns true if the machine pays for this item */
	bool CanBuy(const AItemBase* Item) const;

	/** Returns true if the character is looking at this machine, with the part they aim at in Hit */
	bool TraceAimedPart(const ADimhallowCharacter* Player, FHitResult& Hit) const;

	/** Returns the items standing on the plate, wherever it is */
	void FindItemsOnPlate(TArray<AItemBase*>& OutItems) const;

	/** Returns a free spot on the plate for an item of this size, in world space, or false if the plate is full */
	bool FindFreeSpot(const AItemBase* Item, const FVector& Extent, const FRotator& Rotation, FVector& OutCentre, float Drop = 0.0f) const;

	/** Plays one of the machine's sounds on every machine, at the opening */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlaySound(class USoundBase* Sound);
};
