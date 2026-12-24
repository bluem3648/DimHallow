// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "Interaction/MovingSound.h"
#include "ShoppingCartActor.generated.h"

class AItemBase;
class ADimhallowCharacter;
class UPhysicalMaterial;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/**
 *  A wire shopping cart on wheels. Items thrown or dragged into the basket ride along by physics.
 *  A bare-handed player holds right click on it to push it: the cart stays in front of them, turns with them and slows them down.
 *  Only the server simulates it; clients follow its replicated movement. The start lift carries it down and up with what's inside.
 */
UCLASS()
class DIMHALLOW_API AShoppingCartActor : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AShoppingCartActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Nothing for the E key: the right click hint comes from GetPushPrompt */
	virtual FText GetInteractionText_Implementation() const override;

	/** True when nobody else pushes it and the lift isn't carrying it */
	bool CanBePushed() const;

	/** Server: Player starts pushing. False when someone else already does, it's out of reach or it's riding the lift */
	bool StartPush(ADimhallowCharacter* Player);

	/** Server: lets go of the cart */
	void StopPush();

	/** Server: drives the cart towards its spot in front of the pusher. Returns false when it can't follow and was let go */
	bool UpdatePush(float DeltaSeconds);

	/** The player pushing the cart, on every machine, or null */
	ADimhallowCharacter* GetPushedBy() const { return PushedBy; }

	/** Server: stops the physics while the lift carries the cart, and starts it again afterwards */
	void SetPhysicsFrozen(bool bFrozen);

	/** What the screen says to a player looking at the cart: how to push it, or why they can't right now */
	FText GetPushPrompt(const ADimhallowCharacter* Player) const;

	/** Server: someone walked into the cart. Rolls it slowly in Direction, never faster than BodyNudgeSpeed */
	void NudgeByBody(const FVector& Direction);

	/** How fast a player pushing the cart may walk */
	float GetPushMoveSpeed() const { return PushMoveSpeed; }

	/** The cart's body */
	UStaticMeshComponent* GetCartMesh() const { return CartMesh; }

	/** Where the cart wants to be for this pusher: in front of them, facing where they look */
	FVector GetPushTarget(const ADimhallowCharacter* Player) const;

protected:
	/** Basket, frame and wheels, with a hollow collision so items sit inside */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Cart")
	TObjectPtr<UStaticMeshComponent> CartMesh;

	/** Mesh loaded at play when the component has none yet (an editor that started before the mesh was imported) */
	UPROPERTY(EditAnywhere, Category="Cart")
	TSoftObjectPtr<UStaticMesh> CartMeshAsset;

	/** Weight of the empty cart */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart|Physics", meta = (ClampMin = 1, Units = "kg"))
	float CartMassKg = 18.0f;

	/** How grippy the wheels and frame are on the floor when nobody pushes it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart|Physics", meta = (ClampMin = 0, ClampMax = 2))
	float FloorFriction = 0.6f;

	/** How fast a rolling cart slows down on its own */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart|Physics", meta = (ClampMin = 0))
	float RollDamping = 0.8f;

	/** How fast a spinning cart stops turning on its own */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart|Physics", meta = (ClampMin = 0))
	float SpinDamping = 3.0f;

	/** Distance from the pusher's centre to the cart's centre while pushing (the handle is about half a cart behind that) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart|Push", meta = (ClampMin = 40, Units = "cm"))
	float PushHoldDistance = 105.0f;

	/** Farthest the pusher's eyes may be from the handle to take hold of it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart|Push", meta = (ClampMin = 50, Units = "cm"))
	float PushReach = 260.0f;

	/** How hard the cart is pulled back to its spot in front of the pusher, per second of lag */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart|Push", meta = (ClampMin = 0.5))
	float PushFollowGain = 10.0f;

	/** How fast the cart turns to face where the pusher looks, per second of angle left */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart|Push", meta = (ClampMin = 0.5))
	float PushTurnGain = 8.0f;

	/** Fastest the cart may roll while pushed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart|Push", meta = (ClampMin = 50, Units = "cm/s"))
	float MaxPushSpeed = 500.0f;

	/** When the pusher turns quickly, the cart swings around them aiming at most this far ahead at a time, so it doesn't cut through them */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart|Push", meta = (ClampMin = 5, ClampMax = 90, Units = "deg"))
	float PushSwingStep = 30.0f;

	/** Fastest the cart may turn while pushed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart|Push", meta = (ClampMin = 30, Units = "deg/s"))
	float MaxPushTurnRate = 220.0f;

	/** How much farther than PushHoldDistance the cart may end up from the pusher, such as when it's stuck on a wall, before they let go.
	 *  Measured from the pusher rather than the cart's spot, so turning around quickly never pulls it out of the hand */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart|Push", meta = (ClampMin = 10, Units = "cm"))
	float PushBreakDistance = 110.0f;

	/** How fast a player pushing the cart walks (sprinting is capped to this too) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart|Push", meta = (ClampMin = 50, Units = "cm/s"))
	float PushMoveSpeed = 300.0f;

	/** Fastest a player walking into the cart, without holding it, makes it roll */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart|Physics", meta = (ClampMin = 0, Units = "cm/s"))
	float BodyNudgeSpeed = 30.0f;

	/** Share of an item's own sliding in the basket that is left each frame while the cart moves. 0 makes items ride as if glued, 1 lets them slide freely */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart|Contents", meta = (ClampMin = 0, ClampMax = 1))
	float ContentsSlip = 0.5f;

	/** Fastest an item in the basket may hop up while the cart moves, so it stays in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cart|Contents", meta = (ClampMin = 0, Units = "cm/s"))
	float ContentsMaxHop = 20.0f;

	/** Loops while the cart rolls */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cart|Sound")
	TObjectPtr<USoundBase> RollSound;

	/** Played when the cart knocks into something */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cart|Sound")
	TObjectPtr<USoundBase> BumpSound;

	/** How far players hear the cart */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cart|Sound", meta = (ClampMin = 1, Units = "cm"))
	float SoundRadius = 2500.0f;

	/** Knocks softer than this make no sound */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cart|Sound", meta = (ClampMin = 1, Units = "cm/s"))
	float BumpMinSpeed = 100.0f;

private:
	/** Rolling sound on this machine */
	FMovingSound RollingSound;

	/** Server time of the last knock, so leaning on a wall rattles only once */
	double LastBumpTime = -10.0;

	/** Server: the cart hit something */
	UFUNCTION()
	void OnCartHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	/** Every machine: plays the knock */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayBump(float Volume);

	/** Player pushing the cart, on every machine so the prompt and movement prediction agree */
	UPROPERTY(Replicated)
	TObjectPtr<ADimhallowCharacter> PushedBy;

	/** True while the lift carries the cart */
	UPROPERTY(Replicated)
	bool bFrozen = false;

	/** Floor surface made at play from FloorFriction */
	UPROPERTY(Transient)
	TObjectPtr<UPhysicalMaterial> FloorSurface;

	/** Server: loose items whose middle is inside the basket */
	TArray<AItemBase*> GetLooseContents() const;

	/** Server: items fixed to the basket while someone pushes the cart */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AItemBase>> RidingItems;

	/** Server: makes the items in the basket move along with the cart, so starts, stops and turns don't throw them out */
	void CarryContents();

	/** Server: turns the physics on, awake or asleep */
	void StartPhysics(bool bAwake);

	friend class FShoppingCartTest;
};
