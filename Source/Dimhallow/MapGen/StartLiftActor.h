// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "Interaction/LiftRideSound.h"
#include "StartLiftActor.generated.h"

class ADimhallowCharacter;
class AItemBase;
class AShoppingCartActor;
class AStaticMeshActor;
class UBoxComponent;
class UStaticMeshComponent;

/**
 *  The shelter's lift, which opens the round and sells as well. The shelter's smaller sell lift (ASellMachineActor) sells by the same rules.
 *  Opening: players begin on the lowered lift in the dark, the screen fades in once loading ends and the lift carries them up its
 *  shaft into the shelter room. After that it is a call lift: every call sends it down the shaft and back up. Players lay
 *  what they want to sell on the deck with E and press the red button on the post standing in front of the lift (2026-12-20: the
 *  button left the lift's railing, so it stays put while the lift travels); the revive terminal calls it for a teammate.
 *  Every trip sells what rides it at the bottom and brings back up whatever the shop would not buy, and once the quota is filled it
 *  goes down on its own to fetch the escape keycard. People riding it come back up unhurt.
 *  Drives the SM_Shelter_StartLift (or an older SM_Exit_LiftPlatform) placed in the same level; the lift and the start points are placed lowered.
 *  Selling runs on the server: the item is destroyed and its price fills the round's quota first, then goes into the room money
 */
UCLASS()
class DIMHALLOW_API AStartLiftActor : public AActor, public IInteractable
{
	GENERATED_BODY()

	friend class FStartLiftSellTest;
	friend class FShoppingCartTest;
	friend class FStartLiftRiseTest;
	friend class FStartLiftRailButtonTest;

public:

	/** Constructor */
	AStartLiftActor();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Height the lift has risen, from 0 (placed, lowered) to LiftTravel (top of the plinth). */
	float GetLiftHeight(double ServerNow) const;

	/** Whether the lift can be called: the opening ride is over and no call is under way */
	bool IsReadyForCall(double ServerNow) const;

	/** Server: sends the lift down its shaft and back up, selling what rides it. False if it is busy */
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

	/** Returns what pressing E does from where the local player is looking: lay an item on the deck, or press the button */
	virtual FText GetInteractionText_Implementation() const override;

	/** What the lift says to this player for the part they look at, and whether E does something there */
	FText GetPromptFor(const ADimhallowCharacter* Player, bool& bActionable) const;

	/** Server: runs the part of the lift the player is looking at. Returns false if nothing happened */
	bool HandleInteractionRequest(ADimhallowCharacter* Player);

	/** Server: lays the item in the player's hands on the deck. Returns false if it does not fit, the lift is away or there is nothing to lay down */
	bool TryPlace(ADimhallowCharacter* Player);

	/** Server: sends the lift down to sell what rides it. Returns false outside a round, with an empty deck or while it is away */
	bool TryPressButton(ADimhallowCharacter* Player);

	/**
	 *  Server: sends Count items of Class to the team, such as the batteries of the generator commission. The lift goes down on its own
	 *  as soon as it is free (or loads them at the bottom if it is already on its way down) and brings them up. False on a map whose level has no lift
	 */
	bool RequestDelivery(TSubclassOf<AItemBase> Class, int32 Count);

	/** True when Location is over the deck of a start lift, where people's feet don't kick items away */
	static bool IsOverDeck(const UWorld* World, const FVector& Location);

	/** Returns the item in the character's hands that could be laid on the deck, or null */
	static AItemBase* GetPlaceableItem(const ADimhallowCharacter* Character);

	/** Items the lift refuses to sell, such as the ones a round cannot be finished without. They ride back up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Start|Sell")
	TArray<TSubclassOf<AItemBase>> ImportantItemClasses;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** How often the deck is checked for items that slipped off it, which are put back if they fell under it */
	UPROPERTY(EditAnywhere, Category="Start|Sell", meta = (ClampMin = 0.05, Units = "s"))
	float DeckWatchInterval = 0.5f;

	/** How far under the deck an item has to be to count as fallen through */
	UPROPERTY(EditAnywhere, Category="Start|Sell", meta = (ClampMin = 1, Units = "cm"))
	float DeckFallDepth = 15.0f;

	/** Server: logs items that left the deck without being taken, and puts back the ones that fell under it */
	void WatchDeck();

	/** Server: items seen on the deck at the last check */
	TArray<TWeakObjectPtr<AItemBase>> WatchedItems;

	/** Runs WatchDeck */
	FTimerHandle DeckWatchTimer;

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

	/** Seconds a call (a sale, a teammate called back or the keycard) takes to bring the lift from the top to the bottom of its shaft */
	UPROPERTY(EditAnywhere, Category="Start|Call", meta = (ClampMin = 0.5, Units = "s"))
	float CallDownTime = 2.0f;

	/** Seconds the called lift waits at the bottom before coming back up */
	UPROPERTY(EditAnywhere, Category="Start|Call", meta = (ClampMin = 0, Units = "s"))
	float CallWaitTime = 0.5f;

	/** Seconds the called lift takes to come back up */
	UPROPERTY(EditAnywhere, Category="Start|Call", meta = (ClampMin = 0.5, Units = "s"))
	float CallRiseTime = 2.5f;

	/** Where the button post stands, from the lift raised to the top of its travel: on the floor in front of the front railing, past the pit round the shaft, beside the walk-on gap. Its height is found by looking down for the floor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Start|Button", meta = (Units = "cm"))
	FVector ButtonPostOffset = FVector(275.0f, -87.0f, 0.0f);

	/** Which way the button post's call box faces, from the lift's +X. 0 faces it away from the lift, at whoever walks up to it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Start|Button", meta = (Units = "deg"))
	float ButtonPostYaw = 0.0f;

	/** Shopping cart left beside the lift at the start of a round (server). None for no cart */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Start|Cart")
	TSubclassOf<AShoppingCartActor> CartClass;

	/** Where the cart stands, from this actor: in the shelter, on the blast door side of the lift with its nose to the deck */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Start|Cart", meta = (Units = "cm"))
	FVector CartOffset = FVector(330.0f, 150.0f, 2.0f);

	/** Which way the cart's nose points, from this actor's +X. 180 points it at the lift so it can be pushed straight on */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Start|Cart", meta = (Units = "deg"))
	float CartYaw = 180.0f;

	/** Quota monitor put up beside the lift. Placed by QuotaMonitorOffset and QuotaMonitorYaw, in this actor's space */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Start|Quota")
	TSubclassOf<class AQuotaMonitor> QuotaMonitorClass;

	/** Where the quota monitor stands, from this actor: on the floor against the shelter's -Y wall, facing the room */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Start|Quota", meta = (Units = "cm"))
	FVector QuotaMonitorOffset = FVector(390.0f, -699.0f, 0.0f);

	/** Which way the quota monitor's screen faces, from this actor's +X */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Start|Quota", meta = (Units = "deg"))
	float QuotaMonitorYaw = 90.0f;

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

	/** Played where the item lands as it is laid on the deck */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Start|Sound")
	TObjectPtr<class USoundBase> PlaceSound;

	/** Played at the lift as something is sold at the bottom */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Start|Sound")
	TObjectPtr<class USoundBase> SellSound;

	/** Played at the lift when it went down with something the shop would not buy */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Start|Sound")
	TObjectPtr<class USoundBase> RejectSound;

	/** Played at the lift as it sets off on its own to fetch a delivery */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Start|Sound")
	TObjectPtr<class USoundBase> DeliverySound;

private:

	/** Finds the lift in this level and makes it movable. */
	void FindLift();
	/** Moves the lift, its button and the deck's aim box for the current time. */
	void UpdateLift();
	/** Local player: keeps the screen black while loading and fades it in once loading ends. */
	void UpdateFade();

	/** Button on the post in front of the lift (or on the post inside an older SM_Exit_LiftPlatform), for looks. ButtonHit is what players aim at to press it */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> LiftButton;

	/** Post standing on the floor in front of SM_Shelter_StartLift that carries the button. Blocks bodies but not the aim, so looking at it never lays an item on the deck */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> ButtonPost;

	/** Whether the button stands on ButtonPost and stays put, rather than riding the lift on an SM_Exit_LiftPlatform's own post */
	bool bButtonOnPost = false;

	/** Puts the button post on the floor in front of the lift and the button with its aim box on it */
	void PlaceButtonPost();

	/** Box round the button that line traces hit, a little bigger than the button so it is easy to aim at */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UBoxComponent> ButtonHit;

	/** Thin box over the deck that line traces hit, so looking at the deck aims at this actor. Only blocks traces */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UBoxComponent> DeckHit;

	/** Lift platform in this level. */
	UPROPERTY(Transient)
	TObjectPtr<AStaticMeshActor> LiftActor;

	/** Placed (lowered) transform of the lift. */
	FTransform LiftStart;

	/** Where the button sits on the post inside an SM_Exit_LiftPlatform, from the lift's origin. Unused while bButtonOnPost */
	FVector ButtonLocal = FVector::ZeroVector;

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

	/** Server time on this machine, or world time without a game state */
	double ServerNow() const;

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

	/** The quota monitor beside the lift on this machine */
	UPROPERTY(Transient)
	TObjectPtr<class AQuotaMonitor> QuotaMonitor;

	/** Server: items riding the deck on this call, moved with it. What is left after the bottom comes back up */
	UPROPERTY()
	TArray<TObjectPtr<AItemBase>> Riders;

	/** Server: carts riding the deck on this call, moved with it and kept (only what's inside is sold) */
	UPROPERTY()
	TArray<TObjectPtr<AShoppingCartActor>> CartRiders;

	/** Server: items to be fetched on the next call, or loaded at the bottom of this one */
	UPROPERTY()
	TArray<TSubclassOf<AItemBase>> PendingDeliveries;

	/** Server: a call is under way and its riders have not been let go yet */
	bool bCallOpen = false;

	/** Server: this call's bottom has been reached and what rode it has been sold or kept */
	bool bSettled = false;

	/** Server: lift height the riders were last moved to */
	float CarryHeight = 0.0f;

	/** Server: carries the riders, sells at the bottom, lets go of the riders and fetches the keycard */
	void UpdateCallOnServer(double Now);

	/** Server: the opening rise is carrying what lands on the deck */
	bool bRiseCarrying = false;

	/** Server: the opening rise is over and what it carried has been let go */
	bool bRiseCarryDone = false;

	/** Server: during the opening rise, carries whatever is dropped on the deck (it would sink through the rising deck otherwise) and lets go at the top */
	void UpdateRiseOnServer(double Now);

	/** Server: moves what rides the deck by the same height the lift moved */
	void CarryRiders(float DeltaHeight);

	/** Server: adds whatever has come to lie on the deck since the call started, such as things dropped on the way */
	void GatherNewRiders();

	/** Server: at the bottom, sells what rides the deck and loads the keycard if it is due. The rest stays on for the way up */
	void SettleBottom();

	/** Server: pays the valuable's price towards the quota and the room money and destroys it. False for anything it will not buy */
	bool Sell(AItemBase* Item);

	/** Returns true if the lift sells this item */
	bool CanSell(const AItemBase* Item) const;

	/** Returns true if the player is looking at this lift (its button or its deck), with the part they aim at in Hit */
	bool TraceAimedPart(const ADimhallowCharacter* Player, FHitResult& Hit) const;

	/** Returns the items lying on the deck, wherever the lift is */
	void FindItemsOnDeck(TArray<AItemBase*>& OutItems) const;

	/** Server: carts standing on the deck (their centre over it) */
	void FindCartsOnDeck(TArray<AShoppingCartActor*>& OutCarts) const;

	/** Server: freezes the carts on the deck and adds them to CartRiders */
	void GatherCarts();

	/** Returns a free spot on the deck for an item of this size, in world space, or false if the deck is full */
	bool FindFreeSpot(const AItemBase* Item, const FVector& Extent, const FRotator& Rotation, FVector& OutCentre) const;

	/** Plays one of the lift's sounds on every machine, at the deck */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlaySound(class USoundBase* Sound);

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
